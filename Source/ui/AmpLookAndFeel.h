#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace bf50
{

namespace Colours_
{
    const juce::Colour background   { 0xff070707 };
    const juce::Colour panel        { 0xff121212 };
    const juce::Colour text         { 0xffededed };
    const juce::Colour dimText      { 0xff8a8a8a };
    const juce::Colour ring         { 0xff3a3a3a };
    const juce::Colour gold         { 0xffd9b35c };
    const juce::Colour goldDark     { 0xff8c6a26 };
    const juce::Colour accent       { 0xffe8c56a };
}

/** Fonts with sensible fallbacks across macOS / Windows. */
juce::Font uiFont (float height, bool bold = false);
juce::Font panelFont (float height);       // condensed caps for the plexi panel
juce::Font scriptFont (float height);      // script logo

/** Header-style controls (white ring knobs, pill switches) and the amp's
    black/gold bell knobs. A slider uses the amp style when its "ampKnob"
    property is set.                                                          */
class AmpLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AmpLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (14.0f, true); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return uiFont (15.0f); }
    juce::Font getLabelFont (juce::Label&) override { return uiFont (13.0f, true); }

    static void drawHeaderKnob (juce::Graphics&, juce::Rectangle<float> r, float pos, float start, float end, bool enabled);
    static void drawBellKnob (juce::Graphics&, juce::Rectangle<float> r, float angle);
};

//==============================================================================
/** Mains / standby rocker switch drawn like the amp's toggles. */
class RockerSwitch : public juce::ToggleButton
{
public:
    explicit RockerSwitch (bool redMains) : red (redMains) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    bool red;
};

//==============================================================================
/** Value read-out under a header knob (shows the parameter text). */
class ValueLabel : public juce::Label, private juce::Slider::Listener
{
public:
    explicit ValueLabel (juce::Slider& s);
    ~ValueLabel() override;
    void sliderValueChanged (juce::Slider*) override;

private:
    juce::Slider& slider;
};

} // namespace bf50
