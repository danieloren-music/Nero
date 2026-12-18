#include "PluginEditor.h"

using namespace juce;

NeroLookAndFeel::NeroLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, Colour (0xff171726));
    setColour (ComboBox::outlineColourId,    Colour (0xff3a3a55));
    setColour (ComboBox::textColourId,       Colours::white);
    setColour (ComboBox::arrowColourId,      Colours::white);
    setColour (PopupMenu::backgroundColourId, Colour (0xff12121e));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff6a3df0));
    setColour (Label::textColourId, Colour (0xffb8b8d0));
    setColour (ToggleButton::textColourId, Colours::white);
    setColour (ToggleButton::tickColourId, Colour (0xffb06cff));
    setColour (Slider::rotarySliderFillColourId, Colour (0xffb06cff));
}

void NeroLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider& s)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f - 3.0f;
    const auto c = b.getCentre();
    const bool en = s.isEnabled();
    const auto fill = s.findColour (Slider::rotarySliderFillColourId);
    const float ang = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (Colour (0xff2a2a3c));
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    Path val;
    val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, ang, true);
    g.setColour (fill.withAlpha (en ? 0.25f : 0.05f));
    g.strokePath (val, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (fill.withAlpha (en ? 1.0f : 0.3f));
    g.strokePath (val, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (Colours::white.withAlpha (en ? 0.9f : 0.25f));
    g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.35f, ang), c.getPointOnCircumference (r * 0.8f, ang)), 2.0f);
}

NeroEditor::NeroEditor (NeroProcessor& p)
    : AudioProcessorEditor (&p), proc (p), viz (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (viz);

    setupCombo (themeBox,  themeLbl,  "Theme",  "theme",     { "Nebula", "Inferno", "Ocean", "Matrix", "Neon City", "Aurora" }, themeAtt);
    setupCombo (shapeBox,  shapeLbl,  "Shape",  "shape",     { "Wave Line", "Spectrum Bars", "Radial Burst", "Ribbons", "Spiral Galaxy", "Lissajous", "Tunnel", "Fusion" }, shapeAtt);
    setupCombo (colourBox, colourLbl, "Colours", "colorMode", { "Theme", "Single", "Dual", "Triple", "Rainbow" }, colourAtt);

    addAndMakeVisible (particlesBtn);
    particlesAtt = std::make_unique<ButtonAtt> (proc.apvts, "particles", particlesBtn);

    const char* ids[]   = { "hue1", "hue2", "hue3", "saturation", "sensitivity", "speed", "glow", "smoothing", "background" };
    const char* names[] = { "Colour 1", "Colour 2", "Colour 3", "Saturation", "Reactivity", "Speed", "Glow", "Smooth", "Backdrop" };
    for (size_t i = 0; i < knobs.size(); ++i)
        setupKnob (knobs[i], ids[i], names[i]);

    setResizeLimits (720, 480, 2600, 1500);
    setResizable (true, true);
    setSize (1100, 680);
    startTimerHz (15);
}

NeroEditor::~NeroEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void NeroEditor::setupKnob (Knob& k, const String& id, const String& text)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    k.slider.setPopupDisplayEnabled (true, true, this);
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (Font (FontOptions (12.0f)));
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<SliderAtt> (proc.apvts, id, k.slider);
}

void NeroEditor::setupCombo (ComboBox& box, Label& lbl, const String& text, const String& id,
                             const StringArray& items, std::unique_ptr<ComboAtt>& att)
{
    box.addItemList (items, 1);
    lbl.setText (text, dontSendNotification);
    addAndMakeVisible (box);
    addAndMakeVisible (lbl);
    att = std::make_unique<ComboAtt> (proc.apvts, id, box);
}

void NeroEditor::timerCallback()
{
    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const int mode = (int) P ("colorMode");
    const int active = mode == 1 ? 1 : mode == 2 ? 2 : mode == 3 ? 3 : 0;
    const float sat = P ("saturation");
    const char* hueIds[] = { "hue1", "hue2", "hue3" };

    for (int i = 0; i < 3; ++i)
    {
        knobs[(size_t) i].slider.setColour (Slider::rotarySliderFillColourId, Colour::fromHSV (P (hueIds[i]), sat, 1.0f, 1.0f));
        knobs[(size_t) i].slider.setEnabled (i < active);
        knobs[(size_t) i].label.setAlpha (i < active ? 1.0f : 0.4f);
    }
}

void NeroEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0b0b14));
    g.setColour (Colour (0xff2a2a40));
    g.drawHorizontalLine (getHeight() - 150, 0.0f, (float) getWidth());
}

void NeroEditor::resized()
{
    auto r = getLocalBounds();
    auto bottom = r.removeFromBottom (150);
    viz.setBounds (r);

    bottom.reduce (14, 10);
    auto left = bottom.removeFromLeft (230);
    const int rowH = left.getHeight() / 4;

    auto row = left.removeFromTop (rowH); themeLbl.setBounds (row.removeFromLeft (64)); themeBox.setBounds (row.reduced (0, 3));
    row = left.removeFromTop (rowH);      shapeLbl.setBounds (row.removeFromLeft (64)); shapeBox.setBounds (row.reduced (0, 3));
    row = left.removeFromTop (rowH);      colourLbl.setBounds (row.removeFromLeft (64)); colourBox.setBounds (row.reduced (0, 3));
    particlesBtn.setBounds (left.removeFromTop (rowH));

    bottom.removeFromLeft (14);
    const int kw = bottom.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto kb = bottom.removeFromLeft (kw);
        k.label.setBounds (kb.removeFromBottom (18));
        k.slider.setBounds (kb);
    }
}
