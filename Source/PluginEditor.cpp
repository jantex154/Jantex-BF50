#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr int headerH = 176, pageY = 176, pageH = 500, footerY = 676;
}

BF50AudioProcessorEditor::BF50AudioProcessorEditor (BF50AudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      header (p.apvts, p.presets),
      ampView (p.apvts),
      cabView (p.apvts, p.cabinet),
      tunerView (p.apvts, [&p] { return p.analyseTuner(); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (canvas);

    canvas.addAndMakeVisible (header);
    canvas.addAndMakeVisible (ampView);
    canvas.addChildComponent (cabView);
    canvas.addChildComponent (tunerView);
    canvas.addAndMakeVisible (tunerBtn);

    header.onPageChange = [this] (int page) { showPage (page); };
    header.setPage (0);

    tunerBtn.setTooltip ("Tuner");
    tunerBtn.onClick = [this] { showTuner (! tunerView.isVisible()); };
    tunerView.onClose = [this] { showTuner (false); };

    header.setBounds (0, 0, designWidth, headerH);
    ampView.setBounds (0, pageY, designWidth, pageH);
    cabView.setBounds (0, pageY, designWidth, pageH);
    tunerView.setBounds (0, pageY, designWidth, pageH);
    tunerBtn.setBounds (22, footerY + 8, 30, 30);

    setResizable (true, true);
    setResizeLimits (designWidth / 2, designHeight / 2, designWidth * 2, designHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) designWidth / designHeight);
    setSize (designWidth, designHeight);

    startTimerHz (24);
}

BF50AudioProcessorEditor::~BF50AudioProcessorEditor()
{
    processor.tunerOpen.store (false);
    setLookAndFeel (nullptr);
}

void BF50AudioProcessorEditor::showPage (int page)
{
    ampView.setVisible (page == 0);
    cabView.setVisible (page == 1);
    header.setPage (page);
}

void BF50AudioProcessorEditor::showTuner (bool show)
{
    tunerView.setVisible (show);
    tunerView.toFront (false);
    tunerBtn.setToggleState (show, dontSendNotification);
    processor.tunerOpen.store (show);
}

void BF50AudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (bf50::Colours_::background);
}

void BF50AudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    canvas.setBounds (0, 0, designWidth, designHeight);
    canvas.setTransform (AffineTransform::scale (scale));
}

void BF50AudioProcessorEditor::timerCallback()
{
    const float in = processor.inputPeak.load(), out = processor.outputPeak.load();
    shownIn = jmax (in, shownIn * 0.85f);
    shownOut = jmax (out, shownOut * 0.85f);
    canvas.repaint (0, footerY, designWidth, designHeight - footerY);
}

void BF50AudioProcessorEditor::paintCanvas (Graphics& g)
{
    g.fillAll (bf50::Colours_::background);

    // footer
    auto footer = Rectangle<int> (0, footerY, designWidth, designHeight - footerY);
    g.setColour (Colour (0xff0a0a0a));
    g.fillRect (footer);
    g.setColour (Colour (0xff1c1c1c));
    g.drawHorizontalLine (footerY, 0.0f, (float) designWidth);

    auto meter = [&g] (Rectangle<float> r, float level, const String& label)
    {
        const float db = Decibels::gainToDecibels (level, -60.0f);
        const float frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (Colour (0xff1a1a1a));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (db > -1.0f ? Colour (0xffff5a4a) : (db > -12.0f ? bf50::Colours_::accent : Colour (0xff7fd18b)));
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * frac), 2.0f);
        g.setColour (bf50::Colours_::dimText);
        g.setFont (bf50::uiFont (10.5f, true));
        g.drawText (label, r.translated (-40.0f, 0.0f).withWidth (36.0f), Justification::centredRight);
    };
    meter ({ 760.0f, (float) footerY + 13.0f, 120.0f, 7.0f }, shownIn, "IN");
    meter ({ 760.0f, (float) footerY + 26.0f, 120.0f, 7.0f }, shownOut, "OUT");

    g.setColour (bf50::Colours_::dimText);
    g.setFont (bf50::uiFont (11.0f, true));
    const int os = (int) processor.apvts.getRawParameterValue ("oversampling")->load();
    const char* osText[4] = { "1x", "2x", "4x", "8x" };
    g.drawText (String ("CIRCUIT MODEL @ ") + osText[jlimit (0, 3, os)] + "   |   LATENCY " + String (processor.getLatencySamples()) + " SMP",
                70, footerY + 8, 400, 30, Justification::centredLeft);

    const bool cabOn = processor.apvts.getRawParameterValue ("cabOn")->load() > 0.5f;
    g.drawText (cabOn ? "IR: " + processor.cabinet.getIRName() : String ("IR: BYPASSED"), 900, footerY + 8, 180, 30, Justification::centredRight);
}
