#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Visualizer.h"

// Glowing rotary knobs
class NeroLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeroLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class NeroEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NeroEditor (NeroProcessor&);
    ~NeroEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const juce::String& id, const juce::String& text);
    void setupCombo (juce::ComboBox&, juce::Label&, const juce::String& text, const juce::String& id,
                     const juce::StringArray& items, std::unique_ptr<ComboAtt>&);

    NeroProcessor& proc;
    NeroLookAndFeel lnf;
    Visualizer viz;

    juce::ComboBox themeBox, shapeBox, colourBox;
    juce::Label themeLbl, shapeLbl, colourLbl;
    juce::ToggleButton particlesBtn { "Particles" };
    std::array<Knob, 9> knobs;   // hue1 hue2 hue3 saturation sensitivity speed glow smoothing background

    std::unique_ptr<ComboAtt> themeAtt, shapeAtt, colourAtt;
    std::unique_ptr<ButtonAtt> particlesAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeroEditor)
};
