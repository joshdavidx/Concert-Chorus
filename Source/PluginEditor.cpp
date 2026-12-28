#include "PluginEditor.h"

static const juce::Colour kBg      (0xff1b1c20);
static const juce::Colour kPanel   (0xff25262b);
static const juce::Colour kPink    (0xffff6f7e);
static const juce::Colour kOrange  (0xffff9a5c);
static const juce::Colour kBlue    (0xff4aa8ff);
static const juce::Colour kTeal    (0xff2fd6c4);
static const juce::Colour kText    (0xffc9ccd3);

void RackLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                       float pos, float a0, float a1, juce::Slider&)
{
    auto r = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(4.0f);
    const float d = juce::jmin(r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre(d, d);
    const float ang = a0 + pos * (a1 - a0);

    // anillo de fondo y anillo activo
    juce::Path track;
    track.addCentredArc(r.getCentreX(), r.getCentreY(), d * 0.5f, d * 0.5f, 0.0f, a0, a1, true);
    g.setColour(juce::Colour(0xff34353b));
    g.strokePath(track, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    juce::Path val;
    val.addCentredArc(r.getCentreX(), r.getCentreY(), d * 0.5f, d * 0.5f, 0.0f, a0, ang, true);
    g.setColour(ring);
    g.strokePath(val, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));

    // cuerpo oscuro con degradado
    auto body = r.reduced(d * 0.16f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3b42), body.getX(), body.getY(),
                                           juce::Colour(0xff17181b), body.getRight(), body.getBottom(), false));
    g.fillEllipse(body);
    g.setColour(juce::Colour(0xff0c0d0f));
    g.drawEllipse(body, 1.5f);

    // marca de posicion
    juce::Path tick;
    tick.addRoundedRectangle(-1.5f, -body.getHeight() * 0.5f + 3.0f, 3.0f, body.getHeight() * 0.22f, 1.5f);
    g.setColour(kText);
    g.fillPath(tick, juce::AffineTransform::rotation(ang).translated(body.getCentreX(), body.getCentreY()));
}

static void setupKnob(juce::Slider& s, juce::Label& l, const juce::String& text,
                      juce::Component& parent, juce::LookAndFeel& lf)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 16);
    s.setLookAndFeel(&lf);
    s.setColour(juce::Slider::textBoxTextColourId, kText);
    s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    parent.addAndMakeVisible(s);
    l.setText(text, juce::dontSendNotification);
    l.setJustificationType(juce::Justification::centred);
    l.setColour(juce::Label::textColourId, kText);
    l.setFont(juce::FontOptions(13.0f));
    parent.addAndMakeVisible(l);
}

ConcertChorusEditor::ConcertChorusEditor(ConcertChorusProcessor& p)
    : AudioProcessorEditor(&p), proc(p)
{
    setSize(760, 520);

    setupKnob(sizeKnob,    sizeLabel,    "SIZE",    *this, look);
    setupKnob(mixKnob,     mixLabel,     "MIX",     *this, look);
    setupKnob(genderKnob,  genderLabel,  "MEN / WOMEN", *this, look);
    setupKnob(spreadKnob,  spreadLabel,  "SPREAD",  *this, look);
    setupKnob(formantKnob, formantLabel, "FORMANT", *this, look);
    setupKnob(vibratoKnob, vibratoLabel, "VIBRATO", *this, look);
    setupKnob(roomKnob,    roomLabel,    "ROOM",    *this, look);
    setupKnob(outKnob,     outLabel,     "OUTPUT",  *this, look);

    sizeKnob.setRange(0.0, 4.0, 1.0);   // 5, 10, 50, 80, Crowd
    sizeKnob.textFromValueFunction = [](double v) {
        static const char* n[] = {"5", "10", "50", "80", "CROWD"};
        return juce::String(n[juce::jlimit(0, 4, (int) v)]);
    };

    auto& a = proc.apvts;
    sizeAtt    = std::make_unique<Att>(a, "size",    sizeKnob);
    mixAtt     = std::make_unique<Att>(a, "mix",     mixKnob);
    genderAtt  = std::make_unique<Att>(a, "gender",  genderKnob);
    spreadAtt  = std::make_unique<Att>(a, "spread",  spreadKnob);
    formantAtt = std::make_unique<Att>(a, "formant", formantKnob);
    vibratoAtt = std::make_unique<Att>(a, "vibrato", vibratoKnob);
    roomAtt    = std::make_unique<Att>(a, "room",    roomKnob);
    outAtt     = std::make_unique<Att>(a, "outgain", outKnob);

    startTimerHz(30);
}

ConcertChorusEditor::~ConcertChorusEditor()
{
    for (auto* s : {&sizeKnob, &mixKnob, &genderKnob, &spreadKnob,
                    &formantKnob, &vibratoKnob, &roomKnob, &outKnob})
        s->setLookAndFeel(nullptr);
}

void ConcertChorusEditor::timerCallback()
{
    meterIn  = juce::jmax(meterIn * 0.9f,  proc.inLevel.load());
    meterOut = juce::jmax(meterOut * 0.9f, proc.outLevel.load());
    const int n = proc.activeVoices.load();
    for (int i = 0; i < n; ++i)
        shown[(size_t) i] = juce::jmax(shown[(size_t) i] * 0.85f, proc.voiceLevel[(size_t) i].load());
    repaint();
}

void ConcertChorusEditor::drawMeter(juce::Graphics& g, juce::Rectangle<int> r,
                                    float level, juce::Colour c)
{
    g.setColour(juce::Colour(0xff111215));
    g.fillRoundedRectangle(r.toFloat(), 3.0f);
    const float h = (float) r.getHeight() * juce::jlimit(0.0f, 1.0f, level);
    g.setColour(c);
    g.fillRoundedRectangle(r.toFloat().withTop(r.getBottom() - h).reduced(3.0f, 0.0f), 2.0f);
}

void ConcertChorusEditor::drawVoiceBars(juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setColour(kPanel);
    g.fillRoundedRectangle(r.toFloat(), 8.0f);
    const int n = proc.activeVoices.load();
    if (n <= 0) return;
    auto inner = r.reduced(12, 10);
    const float bw = (float) inner.getWidth() / (float) n;

    for (int i = 0; i < n; ++i)
    {
        const bool female = proc.voiceIsFemale[(size_t) i];
        const float t = (float) i / (float) juce::jmax(1, n - 1);
        juce::Colour c = female ? kPink.interpolatedWith(kOrange, t) : kBlue;
        const float lvl = juce::jlimit(0.08f, 1.0f, shown[(size_t) i]);
        const float h = lvl * (float) inner.getHeight();
        g.setColour(c.withAlpha(0.9f));
        g.fillRoundedRectangle((float) inner.getX() + bw * (float) i + 1.0f,
                               (float) inner.getBottom() - h,
                               juce::jmax(2.0f, bw - 2.0f), h, 2.0f);
    }
}

void ConcertChorusEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBg);

    g.setColour(kText);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("CONCERT CHORUS", 24, 12, 400, 24, juce::Justification::left);
    g.setFont(juce::FontOptions(12.0f));
    g.setColour(kText.withAlpha(0.6f));
    g.drawText("by Josh David", 24, 34, 300, 16, juce::Justification::left);

    drawVoiceBars(g, {24, 64, getWidth() - 48, 150});

    // medidores de entrada y salida a los lados
    drawMeter(g, {24, 236, 26, 250}, meterIn,  kTeal);
    drawMeter(g, {getWidth() - 50, 236, 26, 250}, meterOut, kPink);
    g.setColour(kText.withAlpha(0.6f));
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("IN",  24, 488, 26, 14, juce::Justification::centred);
    g.drawText("OUT", getWidth() - 50, 488, 26, 14, juce::Justification::centred);
}

void ConcertChorusEditor::resized()
{
    // perilla grande de tamano al centro, el resto alrededor
    const int cx = getWidth() / 2;
    sizeKnob.setBounds(cx - 90, 232, 180, 190);
    sizeLabel.setBounds(cx - 60, 424, 120, 18);

    auto place = [](juce::Slider& s, juce::Label& l, int x, int y) {
        s.setBounds(x, y, 96, 100);
        l.setBounds(x - 4, y + 100, 104, 16);
    };
    place(mixKnob,     80,  240);
    place(genderKnob,  80,  370);
    place(spreadKnob,  190, 305);
    place(formantKnob, getWidth() - 286, 305);
    place(vibratoKnob, getWidth() - 176, 240);
    place(roomKnob,    getWidth() - 176, 370);
    place(outKnob,     cx - 48, 450);
}
