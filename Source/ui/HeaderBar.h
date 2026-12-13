#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AmpLookAndFeel.h"
#include "../Presets.h"

namespace bf50
{

/** Small icon button whose glyph is drawn by a lambda. */
class IconButton : public juce::Button
{
public:
    using Painter = std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)>;
    IconButton (const juce::String& name, Painter p) : juce::Button (name), painter (std::move (p)) {}
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

private:
    Painter painter;
};

namespace Icons
{
    void ampHead (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void cabinet (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void tuningFork (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void save (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void trash (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void folder (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void arrowLeft (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void arrowRight (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
}

//==============================================================================
class HeaderBar : public juce::Component
{
public:
    HeaderBar (juce::AudioProcessorValueTreeState& state, PresetManager& presetManager);
    ~HeaderBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setPage (int page);
    std::function<void (int)> onPageChange;

    void refreshPresetList();

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void setupKnob (juce::Slider&);
    void savePresetDialog();

    juce::AudioProcessorValueTreeState& apvts;
    PresetManager& presets;

    IconButton ampPage { "Amp", Icons::ampHead }, cabPage { "Cabinet", Icons::cabinet };

    juce::Slider input, gate, spread, output;
    ValueLabel inputValue { input }, gateValue { gate }, spreadValue { spread }, outputValue { output };
    juce::ToggleButton inputMode, doubler;
    juce::ComboBox osBox;
    juce::TextButton osButtons[4];

    IconButton saveBtn { "Save preset", Icons::save }, deleteBtn { "Delete preset", Icons::trash },
               folderBtn { "Open preset folder", Icons::folder },
               prevBtn { "Previous preset", Icons::arrowLeft }, nextBtn { "Next preset", Icons::arrowRight };
    juce::ComboBox presetBox;

    std::unique_ptr<SliderAttachment> inputAtt, gateAtt, spreadAtt, outputAtt;
    std::unique_ptr<ButtonAttachment> modeAtt, doublerAtt;
    std::unique_ptr<ComboAttachment> osAtt;

    int page = 0;
    std::unique_ptr<juce::AlertWindow> saveWindow;
};

} // namespace bf50
