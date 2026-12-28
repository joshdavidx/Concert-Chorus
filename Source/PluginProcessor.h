#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <random>

struct ChoirVoice
{
    float delayMs = 20.0f;
    float pitchCents = 0.0f;
    float formant = 0.0f;   // -1 voz grave/masculina, +1 voz aguda/femenina
    float pan = 0.0f;
    float gain = 1.0f;
    float vibRate = 5.0f;
    float vibDepth = 0.0f;
    float vibPhase = 0.0f;
    float driftRate = 0.3f;
    float driftPhase = 0.0f;
    bool female = false;
};

class ConcertChorusProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kMaxVoices = 96;

    ConcertChorusProcessor();
    ~ConcertChorusProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Concert Chorus by Josh David"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // para que la interfaz dibuje las voces y los medidores
    std::atomic<float> inLevel{0.0f}, outLevel{0.0f};
    std::atomic<int> activeVoices{10};
    std::array<std::atomic<float>, kMaxVoices> voiceLevel;
    std::array<bool, kMaxVoices> voiceIsFemale{};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void buildVoices(int count, float femaleMix, float spread);
    int sizeToCount(int sizeIndex) const;

    double sr = 44100.0;
    std::array<ChoirVoice, kMaxVoices> voices;
    int builtCount = -1;
    float builtMix = -1.0f, builtSpread = -1.0f;

    // linea de retardo con lectura fraccional por voz
    juce::AudioBuffer<float> delayBuf;
    int writePos = 0;
    int delaySize = 0;

    // filtros de formante por voz (dos picos que se desplazan)
    struct FormantState { juce::dsp::IIR::Filter<float> f1, f2; };
    std::array<FormantState, kMaxVoices> formantL, formantR;

    // reverb de sala / multitud
    juce::dsp::Reverb reverb;
    juce::Random rng;
    juce::dsp::ProcessSpec spec{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ConcertChorusProcessor)
};
