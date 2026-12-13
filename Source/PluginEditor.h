#pragma once

#include "PluginProcessor.h"
#include "ui/AmpLookAndFeel.h"
#include "ui/HeaderBar.h"
#include "ui/AmpHeadView.h"
#include "ui/CabPanel.h"
#include "ui/TunerView.h"

/** Fixed 1100 x 720 design canvas, scaled to the window size. */
class BF50AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BF50AudioProcessorEditor (BF50AudioProcessor&);
    ~BF50AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1100, designHeight = 720;

private:
    class Canvas : public juce::Component
    {
    public:
        explicit Canvas (BF50AudioProcessorEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintCanvas (g); }
    private:
        BF50AudioProcessorEditor& owner;
    };

    void paintCanvas (juce::Graphics&);
    void timerCallback() override;
    void showPage (int page);
    void showTuner (bool show);

    BF50AudioProcessor& processor;
    bf50::AmpLookAndFeel lnf;
    Canvas canvas { *this };

    bf50::HeaderBar header;
    bf50::AmpHeadView ampView;
    bf50::CabPanel cabView;
    bf50::TunerView tunerView;
    bf50::IconButton tunerBtn { "Tuner", bf50::Icons::tuningFork };
    juce::TooltipWindow tooltips { this, 600 };

    float shownIn = 0.0f, shownOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BF50AudioProcessorEditor)
};
