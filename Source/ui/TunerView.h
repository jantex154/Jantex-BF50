#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AmpLookAndFeel.h"

namespace bf50
{

/** Chromatic guitar tuner overlay (YIN pitch detection on the input). */
class TunerView : public juce::Component, private juce::Timer
{
public:
    TunerView (juce::AudioProcessorValueTreeState& state, std::function<float()> analyse);
    ~TunerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onClose;

private:
    void timerCallback() override;

    std::function<float()> analyseFn;
    juce::ToggleButton mute;
    juce::TextButton close { "CLOSE" };
    juce::TextButton refDown { "-" }, refUp { "+" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAtt;

    float freq = 0.0f, shownCents = 0.0f;
    int note = -1, holdFrames = 0;
    float reference = 440.0f;
};

} // namespace bf50
