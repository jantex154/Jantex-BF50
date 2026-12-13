#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AmpLookAndFeel.h"
#include "../dsp/CabinetIR.h"

namespace bf50
{

/** Cabinet page: user IR loader (button, drag & drop, folder browsing),
    built-in 4x12, low/high cut, level and an IR / response display.          */
class CabPanel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    CabPanel (juce::AudioProcessorValueTreeState& state, CabinetIR& cab);
    ~CabPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

private:
    void timerCallback() override;
    void loadFile (const juce::File&);
    void stepFolder (int delta);
    void analyseIR();
    void drawCabinet (juce::Graphics&, juce::Rectangle<float>);

    juce::AudioProcessorValueTreeState& apvts;
    CabinetIR& cabinet;

    juce::TextButton loadBtn { "LOAD IR..." }, builtInBtn { "BUILT-IN 4x12" }, prevBtn { "<" }, nextBtn { ">" };
    juce::ToggleButton cabOn;
    juce::Slider lowCut, highCut, level;
    ValueLabel lowVal { lowCut }, highVal { highCut }, levelVal { level };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lowAtt, highAtt, levelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::String shownName, errorText;
    std::vector<float> wave;           // IR envelope for display
    std::vector<float> responseDb;     // magnitude response, log-spaced 20 Hz..20 kHz
    float irLengthMs = 0.0f;
    bool dragOver = false;
    juce::Image cloth;
};

} // namespace bf50
