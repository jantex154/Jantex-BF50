#include "AmpLookAndFeel.h"

namespace bf50
{

using namespace juce;

Font uiFont (float height, bool bold)
{
   #if JUCE_MAC
    return Font (FontOptions ("Helvetica Neue", height, bold ? Font::bold : Font::plain));
   #else
    return Font (FontOptions ("Segoe UI", height, bold ? Font::bold : Font::plain));
   #endif
}

Font panelFont (float height)
{
   #if JUCE_MAC
    return Font (FontOptions ("Futura", height, Font::bold));
   #else
    return Font (FontOptions ("Arial", height, Font::bold));
   #endif
}

Font scriptFont (float height)
{
   #if JUCE_MAC
    return Font (FontOptions ("Snell Roundhand", height, Font::bold));
   #else
    return Font (FontOptions ("Segoe Script", height, Font::bold));
   #endif
}

//==============================================================================
AmpLookAndFeel::AmpLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, Colours_::background);
    setColour (Label::textColourId, Colours_::text);
    setColour (ComboBox::backgroundColourId, Colour (0xff1b1b1b));
    setColour (ComboBox::textColourId, Colours_::text);
    setColour (ComboBox::outlineColourId, Colour (0xff3a3a3a));
    setColour (ComboBox::arrowColourId, Colours_::text);
    setColour (PopupMenu::backgroundColourId, Colour (0xff161616));
    setColour (PopupMenu::textColourId, Colours_::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3d3320));
    setColour (PopupMenu::highlightedTextColourId, Colours_::accent);
    setColour (TextButton::buttonColourId, Colour (0xff1b1b1b));
    setColour (TextButton::textColourOffId, Colours_::text);
    setColour (TextButton::textColourOnId, Colours_::accent);
    setColour (Slider::textBoxTextColourId, Colours_::text);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff202020));
    setColour (TooltipWindow::textColourId, Colours_::text);
    setColour (AlertWindow::backgroundColourId, Colour (0xff161616));
    setColour (AlertWindow::textColourId, Colours_::text);
    setColour (TextEditor::backgroundColourId, Colour (0xff0e0e0e));
    setColour (TextEditor::textColourId, Colours_::text);
    setColour (TextEditor::outlineColourId, Colour (0xff3a3a3a));
}

void AmpLookAndFeel::drawHeaderKnob (Graphics& g, Rectangle<float> r, float pos, float start, float end, bool enabled)
{
    const float size = jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (size, size).reduced (size * 0.06f);
    const float thick = jmax (3.0f, size * 0.075f);
    const float radius = c.getWidth() * 0.5f - thick * 0.5f;
    const auto centre = c.getCentre();

    Path bg;
    bg.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, start, end, true);
    g.setColour (Colours_::ring);
    g.strokePath (bg, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    const float angle = start + pos * (end - start);
    Path val;
    val.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, start, angle, true);
    g.setColour (enabled ? Colours_::text : Colours_::dimText);
    g.strokePath (val, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    // inner cap
    const float inner = radius - thick * 1.1f;
    g.setColour (Colour (0xff050505));
    g.fillEllipse (Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (centre));
    g.setColour (Colour (0xff2b2b2b));
    g.drawEllipse (Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (centre), 1.0f);

    const auto dot = centre.getPointOnCircumference (inner * 0.72f, angle);
    g.setColour (Colours_::text);
    g.fillEllipse (Rectangle<float> (thick * 0.9f, thick * 0.9f).withCentre (dot));
}

void AmpLookAndFeel::drawBellKnob (Graphics& g, Rectangle<float> r, float angle)
{
    const float size = jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (size, size);
    const auto centre = c.getCentre();
    const float R = size * 0.5f;

    // drop shadow on the panel
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.translated (R * 0.10f, R * 0.16f).reduced (R * 0.02f));

    // black skirt
    ColourGradient skirt (Colour (0xff3a3a3a), centre.x - R * 0.5f, centre.y - R * 0.6f,
                          Colour (0xff050505), centre.x + R * 0.6f, centre.y + R * 0.8f, true);
    g.setGradientFill (skirt);
    g.fillEllipse (c);

    // knurling on the skirt edge
    g.setColour (Colour (0xff000000).withAlpha (0.55f));
    for (int i = 0; i < 48; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 48.0f;
        const auto p1 = centre.getPointOnCircumference (R * 0.86f, a);
        const auto p2 = centre.getPointOnCircumference (R * 0.99f, a);
        g.drawLine (Line<float> (p1, p2), 1.0f);
    }

    // pointer line on the skirt
    const auto pa = centre.getPointOnCircumference (R * 0.62f, angle);
    const auto pb = centre.getPointOnCircumference (R * 0.97f, angle);
    g.setColour (Colour (0xfff2f2f2));
    g.drawLine (Line<float> (pa, pb), jmax (1.5f, R * 0.08f));

    // raised bell
    const float rb = R * 0.62f;
    ColourGradient bell (Colour (0xff2c2c2c), centre.x - rb * 0.6f, centre.y - rb * 0.7f,
                         Colour (0xff020202), centre.x + rb * 0.5f, centre.y + rb * 0.7f, true);
    g.setGradientFill (bell);
    g.fillEllipse (Rectangle<float> (rb * 2, rb * 2).withCentre (centre));

    // gold cap
    const float rc = R * 0.42f;
    ColourGradient cap (Colour (0xfff7e3a4), centre.x - rc * 0.45f, centre.y - rc * 0.55f,
                        Colour (0xff8a6423), centre.x + rc * 0.7f, centre.y + rc * 0.8f, true);
    cap.addColour (0.45, Colour (0xffd8b25a));
    g.setGradientFill (cap);
    g.fillEllipse (Rectangle<float> (rc * 2, rc * 2).withCentre (centre));
    g.setColour (Colour (0xff5a4216));
    g.drawEllipse (Rectangle<float> (rc * 2, rc * 2).withCentre (centre), 0.8f);

    // spun-metal rings on the cap
    g.setColour (Colours::white.withAlpha (0.10f));
    for (float k = 0.35f; k < 1.0f; k += 0.22f)
        g.drawEllipse (Rectangle<float> (rc * 2 * k, rc * 2 * k).withCentre (centre), 0.6f);
}

void AmpLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, Slider& s)
{
    auto r = Rectangle<int> (x, y, w, h).toFloat();
    if ((bool) s.getProperties().getWithDefault ("ampKnob", false))
        drawBellKnob (g, r, startAngle + pos * (endAngle - startAngle));
    else
        drawHeaderKnob (g, r, pos, startAngle, endAngle, s.isEnabled());
}

void AmpLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    // Vertical pill switch: knob at the top = on.
    auto r = b.getLocalBounds().toFloat();
    auto pill = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight() * 0.5f), r.getHeight()).reduced (1.0f);
    const float rad = pill.getWidth() * 0.5f;

    g.setColour (Colour (0xff0b0b0b));
    g.fillRoundedRectangle (pill, rad);
    g.setColour (highlighted ? Colours_::text : Colour (0xffbdbdbd));
    g.drawRoundedRectangle (pill, rad, 1.6f);

    const float d = pill.getWidth() - 6.0f;
    const auto knob = b.getToggleState()
                          ? Rectangle<float> (d, d).withCentre ({ pill.getCentreX(), pill.getY() + 3.0f + d * 0.5f })
                          : Rectangle<float> (d, d).withCentre ({ pill.getCentreX(), pill.getBottom() - 3.0f - d * 0.5f });
    g.setColour (Colours_::text);
    g.fillEllipse (knob);
}

void AmpLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (down ? Colour (0xff2c2516) : (on ? Colour (0xff2a2416) : Colour (0xff171717)));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? Colours_::accent : (highlighted ? Colour (0xff6a6a6a) : Colour (0xff353535)));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void AmpLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (uiFont (jmin (14.0f, (float) b.getHeight() * 0.55f), true));
    g.setColour (b.getToggleState() ? Colours_::accent : (b.isEnabled() ? Colours_::text : Colours_::dimText));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), Justification::centred, 1);
}

void AmpLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.findColour (ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void AmpLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centred);
}

//==============================================================================
void RockerSwitch::paintButton (Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();

    // chrome bezel
    ColourGradient bezel (Colour (0xffcfcfcf), r.getX(), r.getY(), Colour (0xff3d3d3d), r.getRight(), r.getBottom(), false);
    g.setGradientFill (bezel);
    g.fillRoundedRectangle (r, 3.0f);
    auto well = r.reduced (3.0f);
    g.setColour (Colour (0xff0a0a0a));
    g.fillRoundedRectangle (well, 2.0f);

    // rocker body: the pressed half is lower/darker
    const Colour base = red ? Colour (on ? 0xffff2a1e : 0xff8e1a14) : Colour (on ? 0xff2e2e2e : 0xff1a1a1a);
    auto top = well.removeFromTop (well.getHeight() * 0.5f).reduced (1.5f, 1.0f);
    auto bot = well.reduced (1.5f, 1.0f);
    g.setColour (on ? base.brighter (0.25f) : base.darker (0.4f));
    g.fillRoundedRectangle (top, 1.5f);
    g.setColour (on ? base.darker (0.35f) : base.brighter (0.15f));
    g.fillRoundedRectangle (bot, 1.5f);
    if (red && on)
    {
        g.setColour (Colour (0x55ff5a3a));
        g.fillRoundedRectangle (r.expanded (2.0f), 5.0f);
    }
    g.setColour (Colours::white.withAlpha (highlighted ? 0.25f : 0.12f));
    g.drawLine (top.getX() + 2, top.getY() + 1.5f, top.getRight() - 2, top.getY() + 1.5f, 1.0f);
}

//==============================================================================
ValueLabel::ValueLabel (Slider& s) : slider (s)
{
    setJustificationType (Justification::centred);
    setFont (uiFont (14.0f, true));
    setColour (Label::textColourId, Colours_::text);
    setInterceptsMouseClicks (false, false);
    slider.addListener (this);
    sliderValueChanged (&slider);
}

ValueLabel::~ValueLabel() { slider.removeListener (this); }

void ValueLabel::sliderValueChanged (Slider*)
{
    setText (slider.getTextFromValue (slider.getValue()), dontSendNotification);
}

} // namespace bf50
