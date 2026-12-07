#include "PluginEditor.h"

using namespace juce;

namespace
{
const Colour cream  (0xffe8e0c8);
const Colour accent (0xffd9a441);
constexpr int cellW = 74, cellH = 70;

using APVTS = AudioProcessorValueTreeState;

class KnobBox : public Component
{
public:
    KnobBox (APVTS& s, const String& id, const String& name)
    {
        slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        slider.setPopupDisplayEnabled (true, true, nullptr);
        addAndMakeVisible (slider);
        label.setText (name, dontSendNotification);
        label.setJustificationType (Justification::centred);
        label.setFont (Font (FontOptions (11.f)));
        label.setColour (Label::textColourId, cream);
        addAndMakeVisible (label);
        att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    }
    void resized() override
    {
        label.setBounds (0, getHeight() - 14, getWidth(), 14);
        slider.setBounds (8, 2, getWidth() - 16, getHeight() - 18);
    }
private:
    Slider slider;
    Label label;
    std::unique_ptr<APVTS::SliderAttachment> att;
};

class ChoiceBox : public Component
{
public:
    ChoiceBox (APVTS& s, const String& id, const String& name)
    {
        if (auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id)))
            combo.addItemList (p->choices, 1);
        addAndMakeVisible (combo);
        label.setText (name, dontSendNotification);
        label.setJustificationType (Justification::centred);
        label.setFont (Font (FontOptions (11.f)));
        label.setColour (Label::textColourId, cream);
        addAndMakeVisible (label);
        att = std::make_unique<APVTS::ComboBoxAttachment> (s, id, combo);
    }
    void resized() override
    {
        label.setBounds (0, getHeight() - 14, getWidth(), 14);
        combo.setBounds (3, (getHeight() - 14) / 2 - 12, getWidth() - 6, 24);
    }
private:
    ComboBox combo;
    Label label;
    std::unique_ptr<APVTS::ComboBoxAttachment> att;
};

class ToggleBox : public Component
{
public:
    ToggleBox (APVTS& s, const String& id, const String& name)
    {
        button.setButtonText (name);
        addAndMakeVisible (button);
        att = std::make_unique<APVTS::ButtonAttachment> (s, id, button);
    }
    void resized() override { button.setBounds (2, (getHeight() - 28) / 2, getWidth() - 4, 28); }
private:
    ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> att;
};
} // namespace

PatriarchLookAndFeel::PatriarchLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, Colour (0xff111113));
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::outlineColourId, Colour (0xff4a4a50));
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1b1b1e));
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accent.darker (0.4f));
    setColour (ToggleButton::textColourId, cream);
    setColour (ToggleButton::tickColourId, accent);
    setColour (ToggleButton::tickDisabledColourId, Colours::grey);
    setColour (Slider::rotarySliderFillColourId, accent);
}

void PatriarchLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                             float startAngle, float endAngle, Slider&)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float d = jmin (r.getWidth(), r.getHeight());
    const auto c = r.getCentre();
    const float rad = d * 0.5f;

    g.setColour (Colour (0xff0d0d0f));
    g.fillEllipse (c.x - rad, c.y - rad, d, d);
    g.setColour (Colour (0xff55555c));
    g.drawEllipse (c.x - rad, c.y - rad, d, d, 1.5f);

    // value arc
    Path arc;
    const float a = startAngle + pos * (endAngle - startAngle);
    arc.addCentredArc (c.x, c.y, rad + 1.5f, rad + 1.5f, 0.f, startAngle, a, true);
    g.setColour (accent);
    g.strokePath (arc, PathStrokeType (2.f));

    Path p;
    p.addRoundedRectangle (-1.6f, -rad + 2.f, 3.2f, rad * 0.55f, 1.f);
    p.applyTransform (AffineTransform::rotation (a).translated (c.x, c.y));
    g.setColour (Colours::white);
    g.fillPath (p);
}

PatriarchEditor::PatriarchEditor (PatriarchProcessor& proc) : AudioProcessorEditor (proc)
{
    setLookAndFeel (&laf);
    auto& s = proc.apvts;

    auto addItem = [this] (Section& sec, std::unique_ptr<Component> c)
    {
        addAndMakeVisible (*c);
        sec.items.push_back (c.get());
        owned.push_back (std::move (c));
    };
    auto knob   = [&] (Section& sec, const String& id, const String& n) { addItem (sec, std::make_unique<KnobBox>   (s, id, n)); };
    auto choice = [&] (Section& sec, const String& id, const String& n) { addItem (sec, std::make_unique<ChoiceBox> (s, id, n)); };
    auto toggle = [&] (Section& sec, const String& id, const String& n) { addItem (sec, std::make_unique<ToggleBox> (s, id, n)); };

    Section arp { "ARP / GLIDE", 34, 60, 2 };
    toggle (arp, "arp_on", "ARP");  choice (arp, "arp_mode", "MODE");
    choice (arp, "arp_rate", "RATE");  knob (arp, "arp_gate", "GATE");
    knob (arp, "glide", "GLIDE");
    sections.push_back (std::move (arp));

    Section mix { "MIX / OUT", 34, 310, 2 };
    knob (mix, "noise", "NOISE");  knob (mix, "master", "VOLUME");
    sections.push_back (std::move (mix));

    Section lfo { "LFO", 206, 60, 2 };
    knob (lfo, "lfo_rate", "RATE");  choice (lfo, "lfo_shape", "SHAPE");
    knob (lfo, "lfo_pitch", "TO PITCH");  knob (lfo, "lfo_cut", "TO CUTOFF");
    sections.push_back (std::move (lfo));

    Section dly { "DELAY", 206, 240, 2 };
    knob (dly, "dly_time", "TIME");  knob (dly, "dly_fb", "FEEDBACK");
    knob (dly, "dly_mix", "MIX");    toggle (dly, "dly_ping", "PING");
    sections.push_back (std::move (dly));

    Section osc { "OSCILLATORS", 378, 60, 5 };
    for (int i = 1; i <= 4; ++i)
    {
        const String o = "o" + String (i) + "_";
        choice (osc, o + "oct",  "OSC " + String (i) + " OCT");
        choice (osc, o + "wave", "WAVE");
        knob   (osc, o + "tune", "TUNE");
        knob   (osc, o + "pw",   "PW");
        knob   (osc, o + "lvl",  "LEVEL");
    }
    sections.push_back (std::move (osc));

    Section flt { "LADDER FILTERS", 772, 60, 4 };
    knob (flt, "cutoff", "CUTOFF");   knob (flt, "reso", "RESO");
    knob (flt, "spacing", "SPACING"); knob (flt, "drive", "DRIVE");
    knob (flt, "env_amt", "ENV AMT"); knob (flt, "key_trk", "KEY TRK");
    choice (flt, "fmode", "MODE");    choice (flt, "routing", "ROUTING");
    sections.push_back (std::move (flt));

    Section fenv { "FILTER ENVELOPE", 772, 240, 4 };
    knob (fenv, "f_a", "ATTACK"); knob (fenv, "f_d", "DECAY");
    knob (fenv, "f_s", "SUSTAIN"); knob (fenv, "f_r", "RELEASE");
    sections.push_back (std::move (fenv));

    Section aenv { "AMP ENVELOPE", 772, 350, 4 };
    knob (aenv, "a_a", "ATTACK"); knob (aenv, "a_d", "DECAY");
    knob (aenv, "a_s", "SUSTAIN"); knob (aenv, "a_r", "RELEASE");
    sections.push_back (std::move (aenv));

    for (auto& sec : sections)
    {
        const int rows = ((int) sec.items.size() + sec.cols - 1) / sec.cols;
        sec.bounds = { sec.x, sec.y, sec.cols * cellW + 16, rows * cellH + 32 };
    }
    setSize (1140, 490);
}

PatriarchEditor::~PatriarchEditor() { setLookAndFeel (nullptr); }

void PatriarchEditor::resized()
{
    for (auto& sec : sections)
        for (size_t i = 0; i < sec.items.size(); ++i)
        {
            const int r = (int) i / sec.cols, c = (int) i % sec.cols;
            sec.items[i]->setBounds (sec.x + 8 + c * cellW, sec.y + 28 + r * cellH, cellW, cellH);
        }
}

void PatriarchEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff161618));

    auto wood = [&] (Rectangle<int> r)
    {
        g.setGradientFill (ColourGradient (Colour (0xff5a3a22), (float) r.getX(), 0.f,
                                           Colour (0xff3b2314), (float) r.getRight(), 0.f, false));
        g.fillRect (r);
    };
    wood ({ 0, 0, 22, getHeight() });
    wood ({ getWidth() - 22, 0, 22, getHeight() });

    g.setColour (cream);
    g.setFont (Font (FontOptions (26.f, Font::bold)));
    g.drawText ("BOB PATRIARCH", 34, 8, 400, 36, Justification::centredLeft);
    g.setColour (accent);
    g.setFont (Font (FontOptions (11.f)));
    g.drawText ("PARAPHONIC ANALOG-STYLE SYNTHESIZER  |  4 VCO  |  DUAL LADDER FILTER  |  STEREO DELAY",
                getWidth() - 640, 14, 606, 24, Justification::centredRight);

    for (auto& sec : sections)
    {
        g.setColour (Colour (0xff232327));
        g.fillRoundedRectangle (sec.bounds.toFloat(), 6.f);
        g.setColour (Colour (0xff3a3a40));
        g.drawRoundedRectangle (sec.bounds.toFloat().reduced (0.5f), 6.f, 1.f);
        g.setColour (accent);
        g.setFont (Font (FontOptions (12.f, Font::bold)));
        g.drawText (sec.title, sec.bounds.getX() + 10, sec.bounds.getY() + 6, sec.bounds.getWidth() - 20, 16,
                    Justification::centredLeft);
    }
}
