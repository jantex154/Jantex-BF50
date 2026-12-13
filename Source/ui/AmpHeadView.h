#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AmpLookAndFeel.h"

namespace bf50
{

/** Chrome bat-handle toggle switch, as fitted to mid-60s heads. */
class BatToggle : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
/** The amplifier page: a 1966 black-flag 50 W or 1967 Super Bass 100 W head
    sitting on a 4x12, with the gold plexi control panel. All controls are live.
    The amp model and (for the 100 W) the 27k / 47k negative-feedback mod are
    chosen with the selectors above the head.                                  */
class AmpHeadView : public juce::Component, private juce::AudioProcessorValueTreeState::Listener,
                    private juce::AsyncUpdater
{
public:
    explicit AmpHeadView (juce::AudioProcessorValueTreeState& state);
    ~AmpHeadView() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { updateSelectors(); repaint(); }
    void updateSelectors();
    int model() const;
    void setChoice (const char* paramId, int index);

    void buildTextures();
    void drawHead (juce::Graphics&);
    void drawCabinet (juce::Graphics&);
    void drawPanel (juce::Graphics&);
    void drawCables (juce::Graphics&);
    juce::Point<float> jackCentre (int index) const;   // 0 HT-I, 1 HT-II, 2 N-I, 3 N-II
    int jackAt (juce::Point<float>) const;
    int channel() const;
    void setChannel (int c);

    juce::AudioProcessorValueTreeState& apvts;

    juce::Slider knobs[6];   // presence, bass, middle, treble, loudness I, loudness II
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt[6];
    BatToggle mains, standby;
    juce::TextButton modelButtons[2], nfbButtons[2];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mainsAtt, standbyAtt;

    juce::Image tolex, grille, cabCloth;
    juce::Rectangle<float> headR, grilleR, panelR, cabR;
    int hoverJack = -1;
};

} // namespace bf50
