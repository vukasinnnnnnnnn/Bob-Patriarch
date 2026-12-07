#pragma once
#include "PluginProcessor.h"

class PatriarchLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PatriarchLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class PatriarchEditor : public juce::AudioProcessorEditor
{
public:
    explicit PatriarchEditor (PatriarchProcessor&);
    ~PatriarchEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Section
    {
        juce::String title;
        int x = 0, y = 0, cols = 1;
        std::vector<juce::Component*> items;
        juce::Rectangle<int> bounds;
    };

    PatriarchLookAndFeel laf;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Section> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatriarchEditor)
};
