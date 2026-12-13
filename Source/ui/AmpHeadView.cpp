#include "AmpHeadView.h"

namespace bf50
{

using namespace juce;

namespace
{
    const char* const knobIds[6]    = { "presence", "bass", "middle", "treble", "volume1", "volume2" };
    const char* const knobLabels[6] = { "PRESENCE", "BASS", "MIDDLE", "TREBLE", "LOUDNESS I", "LOUDNESS II" };
    const float knobX[6] = { 335.0f, 420.0f, 505.0f, 590.0f, 685.0f, 770.0f };
    constexpr float knobSize = 54.0f;

    void drawScrew (Graphics& g, Point<float> c, float r)
    {
        ColourGradient cg (Colour (0xfff0f0f0), c.x - r, c.y - r, Colour (0xff5a5a5a), c.x + r, c.y + r, false);
        g.setGradientFill (cg);
        g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
        g.setColour (Colour (0xff2a2a2a));
        g.drawLine (c.x - r * 0.7f, c.y - r * 0.2f, c.x + r * 0.7f, c.y + r * 0.2f, 1.2f);
    }
}

//==============================================================================
void BatToggle::paintButton (Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat();
    const auto c = r.getCentre();
    const bool on = getToggleState();

    // hex nut + washer
    g.setColour (Colour (0xff1a1a1a));
    g.fillEllipse (Rectangle<float> (22, 22).withCentre (c).translated (1.5f, 2.0f));
    ColourGradient nut (Colour (0xfff5f5f5), c.x - 10, c.y - 10, Colour (0xff6d6d6d), c.x + 10, c.y + 10, false);
    g.setGradientFill (nut);
    Path hex;
    hex.addPolygon (c, 6, 10.0f, 0.0f);
    g.fillPath (hex);
    g.setColour (Colour (0xff3a3a3a));
    g.strokePath (hex, PathStrokeType (0.8f));

    // bat lever
    const float len = r.getHeight() * 0.42f;
    const float dir = on ? -1.0f : 1.0f;
    const Point<float> tip (c.x, c.y + dir * len);
    Path lever;
    lever.startNewSubPath (c.x - 2.2f, c.y);
    lever.lineTo (tip.x - 3.6f, tip.y);
    lever.lineTo (tip.x + 3.6f, tip.y);
    lever.lineTo (c.x + 2.2f, c.y);
    lever.closeSubPath();
    ColourGradient lg (Colour (0xffffffff), c.x - 4, c.y, Colour (0xff7a7a7a), c.x + 4, c.y, false);
    g.setGradientFill (lg);
    g.fillPath (lever);
    g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (tip));
    g.setColour (Colour (0xff444444));
    g.drawEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (tip), 0.7f);

    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillEllipse (r.reduced (2.0f));
    }
}

//==============================================================================
AmpHeadView::AmpHeadView (AudioProcessorValueTreeState& state) : apvts (state)
{
    for (int i = 0; i < 6; ++i)
    {
        auto& k = knobs[i];
        k.getProperties().set ("ampKnob", true);
        k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
        k.setMouseDragSensitivity (240);
        k.setPopupDisplayEnabled (true, true, this);
        k.setTooltip (knobLabels[i]);
        addAndMakeVisible (k);
        knobAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, knobIds[i], k);
    }

    mains.setTooltip ("Mains");
    standby.setTooltip ("Standby (up = play)");
    addAndMakeVisible (mains);
    addAndMakeVisible (standby);
    mainsAtt   = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, "power", mains);
    standbyAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, "operate", standby);

    const char* modelNames[2] = { "BF-50  |  1966 BLACK FLAG 50W", "SB-100  |  1967 SUPER BASS 100W" };
    const char* nfbNames[2]   = { "27k STOCK", "47k" };
    for (int i = 0; i < 2; ++i)
    {
        modelButtons[i].setButtonText (modelNames[i]);
        modelButtons[i].setTooltip (i == 0 ? "50 W black flag circuit: 2 x EL34, bright cap, 33k / 470p tone stack"
                                           : "100 W Super Bass circuit: 4 x EL34, shared V1 cathode, 56k / 250p tone stack");
        modelButtons[i].onClick = [this, i] { setChoice ("ampModel", i); };
        addAndMakeVisible (modelButtons[i]);

        nfbButtons[i].setButtonText (nfbNames[i]);
        nfbButtons[i].setTooltip (i == 0 ? "Stock 27k global negative feedback resistor"
                                         : "47k feedback resistor mod: less feedback, more gain and grit, looser lows");
        nfbButtons[i].onClick = [this, i] { setChoice ("nfb", i); };
        addChildComponent (nfbButtons[i]);
    }

    apvts.addParameterListener ("channel", this);
    apvts.addParameterListener ("power", this);
    apvts.addParameterListener ("operate", this);
    apvts.addParameterListener ("ampModel", this);
    apvts.addParameterListener ("nfb", this);
    updateSelectors();
}

AmpHeadView::~AmpHeadView()
{
    apvts.removeParameterListener ("channel", this);
    apvts.removeParameterListener ("power", this);
    apvts.removeParameterListener ("operate", this);
    apvts.removeParameterListener ("ampModel", this);
    apvts.removeParameterListener ("nfb", this);
}

int AmpHeadView::model() const
{
    return (int) apvts.getRawParameterValue ("ampModel")->load();
}

void AmpHeadView::setChoice (const char* paramId, int index)
{
    if (auto* p = apvts.getParameter (paramId))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        p->endChangeGesture();
    }
    updateSelectors();
}

void AmpHeadView::updateSelectors()
{
    const int m = model();
    const int nfb = (int) apvts.getRawParameterValue ("nfb")->load();
    for (int i = 0; i < 2; ++i)
    {
        modelButtons[i].setToggleState (m == i, dontSendNotification);
        nfbButtons[i].setToggleState (nfb == i, dontSendNotification);
        nfbButtons[i].setVisible (m == 1);
    }
}

int AmpHeadView::channel() const
{
    return (int) apvts.getRawParameterValue ("channel")->load();
}

void AmpHeadView::setChannel (int c)
{
    if (auto* p = apvts.getParameter ("channel"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) c));
        p->endChangeGesture();
    }
}

void AmpHeadView::resized()
{
    headR  = { 95.0f, 42.0f, 910.0f, 296.0f };
    grilleR = { 116.0f, 60.0f, 868.0f, 160.0f };
    panelR = { 112.0f, 230.0f, 876.0f, 96.0f };
    cabR   = { 68.0f, 352.0f, 964.0f, 220.0f };

    const float ky = panelR.getY() + 56.0f;
    for (int i = 0; i < 6; ++i)
        knobs[i].setBounds (Rectangle<float> (knobSize, knobSize).withCentre ({ knobX[i], ky }).toNearestInt());

    modelButtons[0].setBounds (16, 8, 200, 24);
    modelButtons[1].setBounds (220, 8, 214, 24);
    nfbButtons[0].setBounds (912, 8, 94, 24);
    nfbButtons[1].setBounds (1010, 8, 74, 24);

    mains.setBounds (Rectangle<int> (30, 46).withCentre ({ 152, (int) ky }));
    standby.setBounds (Rectangle<int> (30, 46).withCentre ({ 207, (int) ky }));

    buildTextures();
}

void AmpHeadView::buildTextures()
{
    const int w = jmax (1, getWidth()), h = jmax (1, getHeight());
    Random rng (1966);

    // black levant tolex
    tolex = Image (Image::RGB, w, h, true);
    {
        Graphics g (tolex);
        g.fillAll (Colour (0xff111111));
        for (int i = 0; i < w * h / 18; ++i)
        {
            const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h;
            const float s = 1.0f + rng.nextFloat() * 3.0f;
            const bool light = rng.nextBool();
            g.setColour (light ? Colour (0xff262626).withAlpha (0.55f) : Colour (0xff000000).withAlpha (0.6f));
            g.fillEllipse (x, y, s * (0.8f + rng.nextFloat()), s);
        }
    }

    // salt & pepper weave grille cloth
    grille = Image (Image::RGB, (int) grilleR.getWidth() + 2, (int) grilleR.getHeight() + 2, true);
    {
        Graphics g (grille);
        g.fillAll (Colour (0xff2b2723));
        const int gw = grille.getWidth(), gh = grille.getHeight();
        for (int y = 0; y < gh; y += 2)
            for (int x = 0; x < gw; x += 2)
            {
                const bool weave = ((x / 2 + y / 2) % 2) == 0;
                const float n = rng.nextFloat();
                Colour c = weave ? Colour (0xff7d756a) : Colour (0xff1c1916);
                if (n > 0.86f) c = Colour (0xffb9b1a4);
                else if (n < 0.12f) c = Colour (0xff0d0c0b);
                g.setColour (c.withAlpha (0.55f + 0.45f * rng.nextFloat()));
                g.fillRect (x, y, 2, 2);
            }
        // gentle vertical shading
        ColourGradient sh (Colours::black.withAlpha (0.0f), 0, 0, Colours::black.withAlpha (0.45f), 0, (float) gh, false);
        g.setGradientFill (sh);
        g.fillAll();
    }

    // basketweave cabinet cloth
    cabCloth = Image (Image::RGB, (int) cabR.getWidth(), (int) cabR.getHeight(), true);
    {
        Graphics g (cabCloth);
        g.fillAll (Colour (0xff15110c));
        const int cell = 8;
        for (int y = 0; y < cabCloth.getHeight(); y += cell)
            for (int x = 0; x < cabCloth.getWidth(); x += cell)
            {
                const bool horiz = ((x / cell + y / cell) % 2) == 0;
                for (int k = 0; k < 3; ++k)
                {
                    const float jitter = rng.nextFloat() * 0.2f;
                    g.setColour (Colour (0xff8c7a58).withMultipliedBrightness (0.75f + jitter + (k == 1 ? 0.12f : 0.0f)));
                    if (horiz) g.fillRect ((float) x + 0.5f, (float) y + 0.6f + (float) k * 2.5f, (float) cell - 1.0f, 1.6f);
                    else       g.fillRect ((float) x + 0.6f + (float) k * 2.5f, (float) y + 0.5f, 1.6f, (float) cell - 1.0f);
                }
            }
    }
}

//==============================================================================
void AmpHeadView::paint (Graphics& g)
{
    // stage backdrop
    ColourGradient bg (Colour (0xff1a1a1a), (float) getWidth() * 0.5f, 120.0f, Colour (0xff050505), (float) getWidth() * 0.5f, (float) getHeight() + 200.0f, true);
    g.setGradientFill (bg);
    g.fillAll();

    drawCabinet (g);
    drawHead (g);
    drawPanel (g);

    if (model() == 1)
    {
        g.setColour (Colours_::dimText);
        g.setFont (uiFont (11.0f, true));
        g.drawText ("NEG. FEEDBACK", Rectangle<float> (790, 8, 116, 24), Justification::centredRight);
    }
}

void AmpHeadView::paintOverChildren (Graphics& g)
{
    drawCables (g);
}

void AmpHeadView::drawCabinet (Graphics& g)
{
    // the top of a 4x12 under the head
    auto box = cabR;
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (box.translated (0, 6).expanded (4.0f, 0.0f), 14.0f);

    g.saveState();
    Path clip; clip.addRoundedRectangle (box, 14.0f);
    g.reduceClipRegion (clip);
    g.drawImageAt (tolex, 0, 0);
    // basketweave baffle
    auto baffle = box.reduced (20.0f, 18.0f).withHeight (box.getHeight());
    g.drawImage (cabCloth, baffle, RectanglePlacement::fillDestination);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (baffle.withHeight (14.0f));
    // white piping
    g.setColour (Colour (0xffe9e4d8));
    g.drawRoundedRectangle (baffle.expanded (3.0f), 6.0f, 2.6f);
    g.restoreState();

    // corner protectors
    g.setColour (Colour (0xff0c0c0c));
    for (float x : { box.getX(), box.getRight() - 42.0f })
    {
        g.fillRoundedRectangle (x, box.getY(), 42.0f, 34.0f, 9.0f);
        g.setColour (Colour (0xff262626));
        g.drawRoundedRectangle (x + 1, box.getY() + 1, 40.0f, 32.0f, 9.0f, 1.0f);
        g.setColour (Colour (0xff0c0c0c));
    }

    // shadow cast by the head
    ColourGradient sh (Colours::black.withAlpha (0.75f), 0, cabR.getY(), Colours::black.withAlpha (0.0f), 0, cabR.getY() + 36.0f, false);
    g.setGradientFill (sh);
    g.fillRect (cabR.withHeight (36.0f));
}

void AmpHeadView::drawHead (Graphics& g)
{
    // carry handle
    {
        const float cx = headR.getCentreX(), y = headR.getY();
        g.setColour (Colour (0xff0b0b0b));
        g.fillRoundedRectangle (cx - 92, y - 22, 184, 16, 7.0f);
        g.setColour (Colour (0xff2a2a2a));
        g.drawRoundedRectangle (cx - 92, y - 22, 184, 16, 7.0f, 1.0f);
        for (float ex : { cx - 104.0f, cx + 82.0f })
        {
            ColourGradient m (Colour (0xffd0d0d0), ex, y - 12, Colour (0xff4a4a4a), ex + 22, y, false);
            g.setGradientFill (m);
            g.fillRoundedRectangle (ex, y - 14, 22, 15, 3.0f);
        }
    }

    // shell
    g.setColour (Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (headR.translated (0, 8).expanded (4, 2), 16.0f);

    g.saveState();
    Path shell; shell.addRoundedRectangle (headR, 14.0f);
    g.reduceClipRegion (shell);
    g.drawImageAt (tolex, 0, 0);
    ColourGradient hl (Colours::white.withAlpha (0.07f), 0, headR.getY(), Colours::transparentWhite, 0, headR.getY() + 90, false);
    g.setGradientFill (hl);
    g.fillRect (headR);
    g.restoreState();

    // grille cloth panel with white piping
    g.drawImage (grille, grilleR, RectanglePlacement::fillDestination);
    g.setColour (Colour (0xffece7da));
    g.drawRoundedRectangle (grilleR.expanded (3.5f), 5.0f, 2.8f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (grilleR.expanded (5.5f), 6.0f, 1.0f);

    // logo: script name in cream, with a model plate below it
    const bool hundred = model() == 1;
    const String logo = hundred ? "Plexi Hundred" : "Plexi Fifty";
    const float lx = grilleR.getCentreX(), ly = grilleR.getY() + 62.0f;
    g.setFont (scriptFont (52.0f));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawText (logo, Rectangle<float> (lx - 240, ly - 38, 480, 70).translated (2, 3), Justification::centred);
    g.setColour (Colour (0xfff4eedf));
    g.drawText (logo, Rectangle<float> (lx - 240, ly - 38, 480, 70), Justification::centred);

    if (hundred)
    {
        // later '67 heads: plain rectangular gold-on-black model plate
        const Rectangle<float> plate (lx - 66.0f, ly + 40.0f, 132.0f, 28.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (plate.translated (1.5f, 2.0f), 3.0f);
        g.setColour (Colour (0xff050505));
        g.fillRoundedRectangle (plate, 3.0f);
        g.setColour (Colour (0xffd9c48a));
        g.drawRoundedRectangle (plate.reduced (2.0f), 2.0f, 1.0f);
        g.setFont (panelFont (13.0f));
        g.setColour (Colour (0xffe8d49a));
        g.drawText ("S B  -  1 0 0", plate, Justification::centred);

        g.setColour (Colour (0xff050505));
        g.fillRoundedRectangle (panelR.expanded (5.0f), 4.0f);
        return;
    }

    Path flag;
    const float fy = ly + 40.0f, fw = 120.0f, fh = 30.0f;
    flag.startNewSubPath (lx - fw * 0.5f, fy);
    flag.lineTo (lx + fw * 0.5f, fy);
    flag.quadraticTo (lx + fw * 0.42f, fy + fh * 0.5f, lx + fw * 0.5f, fy + fh);
    flag.lineTo (lx - fw * 0.5f, fy + fh);
    flag.quadraticTo (lx - fw * 0.42f, fy + fh * 0.5f, lx - fw * 0.5f, fy);
    flag.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillPath (flag, AffineTransform::translation (1.5f, 2.0f));
    g.setColour (Colour (0xff050505));
    g.fillPath (flag);
    g.setColour (Colour (0xffd9c48a));
    g.strokePath (flag, PathStrokeType (1.2f));
    g.setFont (panelFont (13.0f));
    g.setColour (Colour (0xfff2ead2));
    g.drawText ("B F  -  5 0", Rectangle<float> (lx - fw * 0.5f, fy, fw, fh), Justification::centred);

    // piping around the panel recess
    g.setColour (Colour (0xff050505));
    g.fillRoundedRectangle (panelR.expanded (5.0f), 4.0f);
}

void AmpHeadView::drawPanel (Graphics& g)
{
    auto p = panelR;

    // gold perspex
    ColourGradient gold (Colour (0xffeacb79), p.getX(), p.getY(), Colour (0xffa47b30), p.getX(), p.getBottom(), false);
    gold.addColour (0.18, Colour (0xfff4dc94));
    gold.addColour (0.55, Colour (0xffcda253));
    g.setGradientFill (gold);
    g.fillRoundedRectangle (p, 3.0f);

    // brushed texture
    Random rng (50);
    for (float y = p.getY() + 1; y < p.getBottom(); y += 1.5f)
    {
        g.setColour ((rng.nextBool() ? Colours::white : Colour (0xff5a3e10)).withAlpha (0.05f + 0.05f * rng.nextFloat()));
        g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
    }
    // perspex reflection
    ColourGradient refl (Colours::white.withAlpha (0.28f), p.getX(), p.getY(), Colours::transparentWhite, p.getX(), p.getY() + 20, false);
    g.setGradientFill (refl);
    g.fillRect (p.withHeight (20.0f));
    g.setColour (Colour (0xff3a2a0c));
    g.drawRoundedRectangle (p, 3.0f, 1.0f);

    drawScrew (g, { p.getX() + 10, p.getY() + 10 }, 4.0f);
    drawScrew (g, { p.getX() + 10, p.getBottom() - 10 }, 4.0f);
    drawScrew (g, { p.getRight() - 10, p.getY() + 10 }, 4.0f);
    drawScrew (g, { p.getRight() - 10, p.getBottom() - 10 }, 4.0f);

    const Colour ink (0xff17110a);
    g.setColour (ink);
    const float ky = p.getY() + 56.0f;

    // switches + pilot
    g.setFont (panelFont (10.5f));
    g.drawText ("MAINS", Rectangle<float> (122, p.getY() + 10, 60, 12), Justification::centred);
    g.drawText ("STANDBY", Rectangle<float> (172, p.getY() + 10, 70, 12), Justification::centred);
    g.setFont (panelFont (9.0f));
    g.drawText ("ON", Rectangle<float> (122, p.getY() + 22, 60, 10), Justification::centred);
    g.drawText ("ON", Rectangle<float> (177, p.getY() + 22, 60, 10), Justification::centred);

    const bool lit = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const Point<float> jewel (258.0f, ky);
    g.setColour (Colour (0xff2a2a2a));
    g.fillEllipse (Rectangle<float> (26, 26).withCentre (jewel));
    ColourGradient jg (lit ? Colour (0xffff8a70) : Colour (0xff5a1410), jewel.x - 5, jewel.y - 6,
                       lit ? Colour (0xffb0100a) : Colour (0xff200605), jewel.x + 6, jewel.y + 7, true);
    g.setGradientFill (jg);
    g.fillEllipse (Rectangle<float> (18, 18).withCentre (jewel));
    if (lit)
    {
        g.setColour (Colour (0x40ff3020));
        g.fillEllipse (Rectangle<float> (34, 34).withCentre (jewel));
    }
    g.setColour (Colours::white.withAlpha (0.55f));
    g.fillEllipse (Rectangle<float> (5, 4).withCentre (jewel.translated (-3, -4)));

    // knob legends and 0..10 scales
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (ink);
        g.setFont (panelFont (10.5f));
        g.drawText (knobLabels[i], Rectangle<float> (knobX[i] - 45, p.getY() + 8, 90, 12), Justification::centred);

        const float start = MathConstants<float>::pi * 1.22f, end = MathConstants<float>::pi * 2.78f;
        g.setFont (panelFont (8.0f));
        for (int v = 0; v <= 10; ++v)
        {
            const float a = start + (end - start) * (float) v / 10.0f;
            const auto pt = Point<float> (knobX[i], ky).getPointOnCircumference (knobSize * 0.5f + 8.0f, a);
            g.drawText (String (v), Rectangle<float> (14, 10).withCentre (pt), Justification::centred);
        }
    }

    g.setFont (panelFont (8.5f));
    g.drawText ("HIGH TREBLE", Rectangle<float> (knobX[4] - 40, p.getBottom() - 13, 80, 10), Justification::centred);
    g.drawText ("NORMAL", Rectangle<float> (knobX[5] - 40, p.getBottom() - 13, 80, 10), Justification::centred);

    // inputs
    g.setFont (panelFont (9.5f));
    g.drawText ("HIGH TREBLE", Rectangle<float> (jackCentre (0).x - 40, p.getY() + 8, 80, 11), Justification::centred);
    g.drawText ("NORMAL", Rectangle<float> (jackCentre (2).x - 40, p.getY() + 8, 80, 11), Justification::centred);
    g.setFont (panelFont (9.0f));
    g.drawText ("I", Rectangle<float> (jackCentre (0).x - 40, jackCentre (0).y - 6, 14, 12), Justification::centred);
    g.drawText ("II", Rectangle<float> (jackCentre (1).x - 40, jackCentre (1).y - 6, 14, 12), Justification::centred);
    g.drawText ("INPUTS", Rectangle<float> (jackCentre (2).x + 26, ky - 6, 46, 12), Justification::centredLeft);

    for (int j = 0; j < 4; ++j)
    {
        const auto c = jackCentre (j);
        ColourGradient ring (Colour (0xfff8f8f8), c.x - 9, c.y - 9, Colour (0xff6f6f6f), c.x + 9, c.y + 9, false);
        g.setGradientFill (ring);
        g.fillEllipse (Rectangle<float> (20, 20).withCentre (c));
        g.setColour (Colour (0xff050505));
        g.fillEllipse (Rectangle<float> (10, 10).withCentre (c));
        if (j == hoverJack)
        {
            g.setColour (Colours::white.withAlpha (0.6f));
            g.drawEllipse (Rectangle<float> (24, 24).withCentre (c), 1.2f);
        }
    }

    // channel legend
    g.setColour (ink.withAlpha (0.8f));
    g.setFont (panelFont (8.0f));
    const char* chNames[3] = { "HIGH TREBLE INPUT", "NORMAL INPUT", "JUMPERED  I + II" };
    g.drawText (chNames[jlimit (0, 2, channel())], Rectangle<float> (jackCentre (0).x - 30, p.getBottom() - 13, 130, 10), Justification::centred);
}

Point<float> AmpHeadView::jackCentre (int index) const
{
    const float col0 = 868.0f, col1 = 940.0f;
    const float row0 = panelR.getY() + 38.0f, row1 = panelR.getY() + 68.0f;
    switch (index)
    {
        case 0:  return { col0, row0 };
        case 1:  return { col0, row1 };
        case 2:  return { col1, row0 };
        default: return { col1, row1 };
    }
}

int AmpHeadView::jackAt (Point<float> pt) const
{
    for (int j = 0; j < 4; ++j)
        if (pt.getDistanceFrom (jackCentre (j)) < 14.0f)
            return j;
    return -1;
}

void AmpHeadView::drawCables (Graphics& g)
{
    const int ch = jlimit (0, 2, channel());
    auto plug = [&g] (Point<float> c)
    {
        // jack plug barrel seen from the front
        ColourGradient pg (Colour (0xffcfcfcf), c.x - 7, c.y - 7, Colour (0xff3d3d3d), c.x + 7, c.y + 7, false);
        g.setGradientFill (pg);
        g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
        g.setColour (Colour (0xff0a0a0a));
        g.fillEllipse (Rectangle<float> (11, 11).withCentre (c));
    };
    auto cable = [&g] (Point<float> a, Point<float> b, Point<float> c1, Point<float> c2, float w)
    {
        Path p;
        p.startNewSubPath (a);
        p.cubicTo (c1, c2, b);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.strokePath (p, PathStrokeType (w + 2.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (2, 3));
        g.setColour (Colour (0xff0d0d0d));
        g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.12f));
        g.strokePath (p, PathStrokeType (1.2f), AffineTransform::translation (-w * 0.25f, -w * 0.15f));
    };

    // guitar lead into input I of the active channel
    const auto in = jackCentre (ch == 1 ? 2 : 0);
    cable (in, { in.x + 40.0f, (float) getHeight() + 10.0f }, { in.x + 4, in.y + 70 }, { in.x + 40, (float) getHeight() - 90 }, 7.0f);
    plug (in);

    if (ch == 2)
    {
        // jumper: High Treble II -> Normal I
        const auto a = jackCentre (1), b = jackCentre (2);
        cable (a, b, { a.x - 10, a.y + 60 }, { b.x + 36, b.y + 70 }, 5.0f);
        plug (a);
        plug (b);
    }
}

void AmpHeadView::mouseMove (const MouseEvent& e)
{
    const int j = jackAt (e.position);
    if (j != hoverJack)
    {
        hoverJack = j;
        setMouseCursor (j >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void AmpHeadView::mouseUp (const MouseEvent& e)
{
    const int j = jackAt (e.position);
    if (j < 0)
        return;

    const int ch = channel();
    if (j == 0)       setChannel (0);
    else if (j == 2)  setChannel (1);
    else              setChannel (ch == 2 ? 0 : 2);   // HT II / Normal II toggles the jumper
}

} // namespace bf50
