#include "TunerView.h"

namespace bf50
{

using namespace juce;

namespace
{
    const char* const noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const Rectangle<float> panelBounds (250.0f, 50.0f, 600.0f, 380.0f);
}

TunerView::TunerView (AudioProcessorValueTreeState& state, std::function<float()> analyse)
    : analyseFn (std::move (analyse))
{
    addAndMakeVisible (mute);
    addAndMakeVisible (close);
    addAndMakeVisible (refDown);
    addAndMakeVisible (refUp);
    muteAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (state, "tunerMute", mute);
    close.onClick = [this] { if (onClose) onClose(); };
    refDown.onClick = [this] { reference = jmax (430.0f, reference - 1.0f); repaint(); };
    refUp.onClick   = [this] { reference = jmin (450.0f, reference + 1.0f); repaint(); };
}

TunerView::~TunerView() { stopTimer(); }

void TunerView::visibilityChanged()
{
    if (isVisible()) startTimerHz (30);
    else             stopTimer();
}

void TunerView::mouseUp (const MouseEvent& e)
{
    if (! panelBounds.contains (e.position) && onClose)
        onClose();
}

void TunerView::resized()
{
    const auto p = panelBounds.toNearestInt();
    mute.setBounds (p.getX() + 30, p.getBottom() - 70, 24, 48);
    refDown.setBounds (p.getCentreX() - 70, p.getBottom() - 52, 28, 26);
    refUp.setBounds (p.getCentreX() + 42, p.getBottom() - 52, 28, 26);
    close.setBounds (p.getRight() - 120, p.getBottom() - 54, 90, 30);
}

void TunerView::timerCallback()
{
    const float f = analyseFn ? analyseFn() : 0.0f;
    if (f > 25.0f && f < 1500.0f)
    {
        freq = freq > 0.0f && std::abs (std::log2 (f / freq)) < 0.05f ? freq + 0.35f * (f - freq) : f;
        const float midi = 69.0f + 12.0f * std::log2 (freq / reference);
        note = (int) std::round (midi);
        const float cents = (midi - (float) note) * 100.0f;
        shownCents += 0.4f * (cents - shownCents);
        holdFrames = 20;
    }
    else if (holdFrames > 0 && --holdFrames == 0)
    {
        note = -1;
        freq = 0.0f;
    }
    repaint();
}

void TunerView::paint (Graphics& g)
{
    g.fillAll (Colours::black.withAlpha (0.72f));

    auto p = panelBounds;
    g.setColour (Colour (0xff0e0e0e));
    g.fillRoundedRectangle (p, 12.0f);
    g.setColour (Colour (0xff3a3a3a));
    g.drawRoundedRectangle (p, 12.0f, 1.2f);

    g.setColour (Colours_::text);
    g.setFont (uiFont (14.0f, true));
    g.drawText ("TUNER", p.withHeight (40.0f).reduced (24.0f, 0.0f), Justification::centredLeft);

    const bool active = note >= 0;
    const bool inTune = active && std::abs (shownCents) < 3.0f;

    // scale
    const auto centre = Point<float> (p.getCentreX(), p.getY() + 250.0f);
    const float radius = 190.0f;
    const float span = MathConstants<float>::pi * 0.30f;
    for (int c = -50; c <= 50; c += 5)
    {
        const float a = (float) c / 50.0f * span;
        const bool major = c % 25 == 0;
        const auto p1 = centre.getPointOnCircumference (radius - (major ? 20.0f : 11.0f), a);
        const auto p2 = centre.getPointOnCircumference (radius, a);
        g.setColour (c == 0 ? Colours_::accent : Colour (0xff6a6a6a));
        g.drawLine (Line<float> (p1, p2), major ? 2.0f : 1.0f);
        if (major)
        {
            g.setFont (uiFont (11.0f));
            g.setColour (Colours_::dimText);
            g.drawText (c > 0 ? "+" + String (c) : String (c), Rectangle<float> (40, 14).withCentre (centre.getPointOnCircumference (radius + 14.0f, a)), Justification::centred);
        }
    }

    // needle
    if (active)
    {
        const float a = jlimit (-1.0f, 1.0f, shownCents / 50.0f) * span;
        g.setColour (inTune ? Colour (0xff59e07a) : Colours_::text);
        g.drawLine (Line<float> (centre.getPointOnCircumference (60.0f, a), centre.getPointOnCircumference (radius - 4.0f, a)), 3.0f);
    }

    // note name
    g.setFont (uiFont (86.0f, true));
    g.setColour (inTune ? Colour (0xff59e07a) : (active ? Colours_::text : Colour (0xff3a3a3a)));
    const String name = active ? String (noteNames[((note % 12) + 12) % 12]) : String ("-");
    g.drawText (name, Rectangle<float> (220, 100).withCentre ({ centre.x, p.getY() + 140.0f }), Justification::centred);

    g.setFont (uiFont (14.0f, true));
    g.setColour (Colours_::dimText);
    const String info = active ? String (freq, 1) + " Hz   " + (shownCents >= 0 ? "+" : "") + String (shownCents, 1) + " cents   octave " + String (note / 12 - 1)
                               : String ("Play a single string");
    g.drawText (info, Rectangle<float> (p.getX(), p.getY() + 196.0f, p.getWidth(), 20), Justification::centred);

    // footer
    g.setColour (Colours_::text);
    g.setFont (uiFont (12.0f, true));
    g.drawText ("MUTE", (int) p.getX() + 60, (int) p.getBottom() - 66, 60, 14, Justification::centredLeft);
    g.drawText ("OUTPUT", (int) p.getX() + 60, (int) p.getBottom() - 42, 60, 14, Justification::centredLeft);
    g.drawText ("A4 = " + String ((int) reference) + " Hz", Rectangle<int> (100, 26).withCentre ({ (int) p.getCentreX(), (int) p.getBottom() - 39 }), Justification::centred);
}

} // namespace bf50
