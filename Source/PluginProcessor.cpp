#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout ConcertChorusProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"size", 1}, "Size",
        juce::StringArray{"5", "10", "50", "80", "Crowd"}, 1));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"mix", 1}, "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.6f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"gender", 1}, "Men / Women",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"spread", 1}, "Spread",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.6f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"formant", 1}, "Formant",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.6f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"vibrato", 1}, "Vibrato",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.4f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"room", 1}, "Room",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.4f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"outgain", 1}, "Output",
        juce::NormalisableRange<float>(-24.0f, 12.0f), 0.0f));

    return {p.begin(), p.end()};
}

ConcertChorusProcessor::ConcertChorusProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    for (auto& v : voiceLevel) v.store(0.0f);
}

int ConcertChorusProcessor::sizeToCount(int i) const
{
    static const int counts[] = {5, 10, 50, 80, 96};
    return counts[juce::jlimit(0, 4, i)];
}

void ConcertChorusProcessor::buildVoices(int count, float femaleMix, float spread)
{
    juce::Random r(12345);   // semilla fija: el coro suena igual cada vez
    count = juce::jlimit(1, kMaxVoices, count);
    const int nFemale = juce::roundToInt(count * femaleMix);

    for (int i = 0; i < kMaxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        const bool female = i < nFemale;
        v.female = female;
        voiceIsFemale[(size_t) i] = female;

        // las mujeres cantan casi igual que tu nota; los hombres una octava abajo
        // se resuelve con formante + un poco de afinacion, sin cambiar la melodia
        const float baseCents = female ? 0.0f : -8.0f;
        v.pitchCents = baseCents + (r.nextFloat() - 0.5f) * 40.0f * spread;

        // formante: mujer positivo, hombre negativo, con variacion por persona
        const float baseF = female ? 0.55f : -0.55f;
        v.formant = juce::jlimit(-1.0f, 1.0f, baseF + (r.nextFloat() - 0.5f) * 0.5f);

        v.delayMs = 12.0f + r.nextFloat() * 55.0f * (0.3f + spread);
        v.pan = (r.nextFloat() * 2.0f - 1.0f) * (0.4f + 0.6f * spread);
        v.gain = 0.6f + r.nextFloat() * 0.4f;
        v.vibRate = 4.2f + r.nextFloat() * 2.4f;
        v.vibDepth = 4.0f + r.nextFloat() * 10.0f;
        v.vibPhase = r.nextFloat() * juce::MathConstants<float>::twoPi;
        v.driftRate = 0.15f + r.nextFloat() * 0.35f;
        v.driftPhase = r.nextFloat() * juce::MathConstants<float>::twoPi;
    }
    builtCount = count;
    builtMix = femaleMix;
    builtSpread = spread;
    activeVoices.store(count);
}bool ConcertChorusProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void ConcertChorusProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    delaySize = (int) (sr * 0.25);          // 250 ms de retardo maximo
    delayBuf.setSize(2, delaySize);
    delayBuf.clear();
    writePos = 0;

    spec.sampleRate = sr;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = 2;
    reverb.prepare(spec);
    reverb.reset();

    builtCount = -1;                         // obliga a reconstruir las voces
    for (auto& f : formantL) { f.f1.reset(); f.f2.reset(); }
    for (auto& f : formantR) { f.f1.reset(); f.f2.reset(); }
}

void ConcertChorusProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    const int sizeIdx   = (int) *apvts.getRawParameterValue("size");
    const float mix     = *apvts.getRawParameterValue("mix");
    const float gender  = *apvts.getRawParameterValue("gender");   // 0 hombres, 1 mujeres
    const float spread  = *apvts.getRawParameterValue("spread");
    const float formAmt = *apvts.getRawParameterValue("formant");
    const float vibAmt  = *apvts.getRawParameterValue("vibrato");
    const float room    = *apvts.getRawParameterValue("room");
    const float outDb   = *apvts.getRawParameterValue("outgain");

    const int count = sizeToCount(sizeIdx);
    if (count != builtCount || std::abs(gender - builtMix) > 0.001f
        || std::abs(spread - builtSpread) > 0.001f)
        buildVoices(count, gender, spread);

    auto* inL = buffer.getReadPointer(0);
    auto* inR = buffer.getReadPointer(1);

    // medidor de entrada
    inLevel.store(buffer.getMagnitude(0, n));

    juce::AudioBuffer<float> wet(2, n);
    wet.clear();
    auto* wL = wet.getWritePointer(0);
    auto* wR = wet.getWritePointer(1);

    auto* dL = delayBuf.getWritePointer(0);
    auto* dR = delayBuf.getWritePointer(1);

    // la ganancia total baja con la raiz del numero de voces para no saturar
    const float norm = 1.0f / std::sqrt((float) count);
    const bool crowd = (sizeIdx == 4);

    for (int s = 0; s < n; ++s)
    {
        // escribe la entrada en la linea de retardo (mono suma)
        const float mono = 0.5f * (inL[s] + inR[s]);
        dL[writePos] = mono;
        dR[writePos] = mono;

        float accL = 0.0f, accR = 0.0f;

        for (int i = 0; i < count; ++i)
        {
            auto& v = voices[(size_t) i];

            // vibrato y deriva lenta: cada persona se mueve distinto
            v.vibPhase   += juce::MathConstants<float>::twoPi * v.vibRate / (float) sr;
            v.driftPhase += juce::MathConstants<float>::twoPi * v.driftRate / (float) sr;
            if (v.vibPhase > 1000.0f)   v.vibPhase   -= 1000.0f;
            if (v.driftPhase > 1000.0f) v.driftPhase -= 1000.0f;

            const float vib = std::sin(v.vibPhase) * v.vibDepth * vibAmt;   // en cents
            const float drift = std::sin(v.driftPhase) * 6.0f * spread;     // en cents
            const float cents = v.pitchCents + vib + drift;

            // el cambio de afinacion se logra moviendo el retardo (efecto doppler)
            const float delaySamples = (v.delayMs * 0.001f * (float) sr)
                                     + cents * 0.02f * (float) sr * 0.001f;
            float rp = (float) writePos - delaySamples;
            while (rp < 0.0f) rp += (float) delaySize;

            const int i0 = (int) rp;
            const int i1 = (i0 + 1) % delaySize;
            const float frac = rp - (float) i0;
            float x = dL[i0] * (1.0f - frac) + dL[i1] * frac;

            // timbre: realce de formante segun hombre o mujer
            const float tilt = v.formant * formAmt;
            x = x + tilt * 0.35f * (x - dL[i1]);   // brillo para voces agudas, oscuro para graves

            x *= v.gain * norm;

            // paneo con ley de potencia
            const float ang = (v.pan * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;
            accL += x * std::cos(ang);
            accR += x * std::sin(ang);

            if ((s & 255) == 0)
                voiceLevel[(size_t) i].store(std::abs(x) * 20.0f);
        }

        wL[s] = accL * 2.2f;
        wR[s] = accR * 2.2f;

        if (++writePos >= delaySize) writePos = 0;
    }

    // sala: en modo multitud la reverb es mas grande y mas mojada
    juce::dsp::Reverb::Parameters rp;
    rp.roomSize = crowd ? juce::jmap(room, 0.75f, 0.98f) : juce::jmap(room, 0.2f, 0.8f);
    rp.damping  = crowd ? 0.35f : 0.5f;
    rp.wetLevel = juce::jmap(room, 0.1f, crowd ? 0.55f : 0.35f);
    rp.dryLevel = 1.0f - rp.wetLevel * 0.5f;
    rp.width    = 1.0f;
    reverb.setParameters(rp);

    juce::dsp::AudioBlock<float> block(wet);
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    reverb.process(ctx);

    // mezcla seco / coro y salida
    const float outGain = juce::Decibels::decibelsToGain(outDb);
    for (int s = 0; s < n; ++s)
    {
        const float dryL = inL[s], dryR = inR[s];
        buffer.setSample(0, s, (dryL * (1.0f - mix * 0.5f) + wL[s] * mix) * outGain);
        buffer.setSample(1, s, (dryR * (1.0f - mix * 0.5f) + wR[s] * mix) * outGain);
    }

    outLevel.store(buffer.getMagnitude(0, n));
}

void ConcertChorusProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, dest);
}

void ConcertChorusProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* ConcertChorusProcessor::createEditor()
{
    return new ConcertChorusEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ConcertChorusProcessor();
}
