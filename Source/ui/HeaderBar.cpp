#include "HeaderBar.h"

namespace bf50
{

using namespace juce;

//==============================================================================
void IconButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    Colour c = getToggleState() ? Colours_::accent : (highlighted ? Colours::white : Colour (0xffcfcfcf));
    if (! isEnabled()) c = Colours_::dimText.withAlpha (0.5f);
    if (down) r = r.reduced (1.0f);
    painter (g, r, c);
    if (getToggleState())
    {
        g.setColour (Colours_::accent);
        g.fillRect (r.getX() + r.getWidth() * 0.2f, r.getBottom() + 0.5f, r.getWidth() * 0.6f, 2.0f);
    }
}

namespace Icons
{
    void ampHead (Graphics& g, Rectangle<float> r, Colour c)
    {
        auto b = r.withSizeKeepingCentre (r.getWidth() * 0.9f, r.getHeight() * 0.62f);
        g.setColour (c);
        g.drawRoundedRectangle (b, 2.0f, 1.8f);
        auto panel = b.removeFromBottom (b.getHeight() * 0.32f).reduced (2.5f, 1.5f);
        g.fillRect (panel);
        g.drawLine (b.getCentreX() - 5, r.getY() + r.getHeight() * 0.13f, b.getCentreX() + 5, r.getY() + r.getHeight() * 0.13f, 1.8f);
    }
    void cabinet (Graphics& g, Rectangle<float> r, Colour c)
    {
        auto b = r.withSizeKeepingCentre (r.getHeight() * 0.8f, r.getHeight() * 0.85f);
        g.setColour (c);
        g.drawRoundedRectangle (b, 2.0f, 1.8f);
        const float d = b.getWidth() * 0.32f;
        for (int i = 0; i < 4; ++i)
        {
            const float cx = b.getX() + b.getWidth() * (i % 2 == 0 ? 0.29f : 0.71f);
            const float cy = b.getY() + b.getHeight() * (i < 2 ? 0.29f : 0.71f);
            g.drawEllipse (Rectangle<float> (d, d).withCentre ({ cx, cy }), 1.4f);
        }
    }
    void tuningFork (Graphics& g, Rectangle<float> r, Colour c)
    {
        auto b = r.withSizeKeepingCentre (r.getHeight() * 0.6f, r.getHeight() * 0.9f);
        Path p;
        p.startNewSubPath (b.getX(), b.getY());
        p.lineTo (b.getX(), b.getY() + b.getHeight() * 0.42f);
        p.quadraticTo (b.getX(), b.getY() + b.getHeight() * 0.62f, b.getCentreX(), b.getY() + b.getHeight() * 0.62f);
        p.quadraticTo (b.getRight(), b.getY() + b.getHeight() * 0.62f, b.getRight(), b.getY() + b.getHeight() * 0.42f);
        p.lineTo (b.getRight(), b.getY());
        p.startNewSubPath (b.getCentreX(), b.getY() + b.getHeight() * 0.62f);
        p.lineTo (b.getCentreX(), b.getBottom());
        g.setColour (c);
        g.strokePath (p, PathStrokeType (1.9f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    void save (Graphics& g, Rectangle<float> r, Colour c)
    {
        auto b = r.withSizeKeepingCentre (r.getHeight() * 0.72f, r.getHeight() * 0.72f);
        g.setColour (c);
        g.drawRoundedRectangle (b, 2.0f, 1.5f);
        g.drawRect (b.withTrimmedLeft (b.getWidth() * 0.25f).withTrimmedRight (b.getWidth() * 0.25f).withHeight (b.getHeight() * 0.3f), 1.3f);
        g.drawRect (b.reduced (b.getWidth() * 0.2f, 0).withTrimmedTop (b.getHeight() * 0.55f).withTrimmedBottom (b.getHeight() * 0.12f), 1.3f);
    }
    void trash (Graphics& g, Rectangle<float> r, Colour c)
    {
        auto b = r.withSizeKeepingCentre (r.getHeight() * 0.6f, r.getHeight() * 0.72f);
        g.setColour (c);
        g.drawLine (b.getX() - 2, b.getY() + 2, b.getRight() + 2, b.getY() + 2, 1.5f);
        g.drawRect (b.withTrimmedTop (4.0f), 1.5f);
        for (int i = 1; i < 3; ++i)
        {
            const float x = b.getX() + b.getWidth() * (float) i / 3.0f;
            g.drawLine (x, b.getY() + 7, x, b.getBottom() - 3, 1.2f);
        }
    }
    void folder (Graphics& g, Rectangle<float> r, Colour c)
    {
        auto b = r.withSizeKeepingCentre (r.getHeight() * 0.8f, r.getHeight() * 0.6f);
        Path p;
        p.startNewSubPath (b.getX(), b.getBottom());
        p.lineTo (b.getX(), b.getY());
        p.lineTo (b.getX() + b.getWidth() * 0.38f, b.getY());
        p.lineTo (b.getX() + b.getWidth() * 0.5f, b.getY() + b.getHeight() * 0.18f);
        p.lineTo (b.getRight(), b.getY() + b.getHeight() * 0.18f);
        p.lineTo (b.getRight(), b.getBottom());
        p.closeSubPath();
        g.setColour (c);
        g.strokePath (p, PathStrokeType (1.5f));
    }
    void arrowLeft (Graphics& g, Rectangle<float> r, Colour c)
    {
        Path p;
        const auto ce = r.getCentre();
        const float s = r.getHeight() * 0.28f;
        p.startNewSubPath (ce.x + s * 0.5f, ce.y - s);
        p.lineTo (ce.x - s * 0.5f, ce.y);
        p.lineTo (ce.x + s * 0.5f, ce.y + s);
        g.setColour (c);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::mitered, PathStrokeType::rounded));
    }
    void arrowRight (Graphics& g, Rectangle<float> r, Colour c)
    {
        Path p;
        const auto ce = r.getCentre();
        const float s = r.getHeight() * 0.28f;
        p.startNewSubPath (ce.x - s * 0.5f, ce.y - s);
        p.lineTo (ce.x + s * 0.5f, ce.y);
        p.lineTo (ce.x - s * 0.5f, ce.y + s);
        g.setColour (c);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::mitered, PathStrokeType::rounded));
    }
}

//==============================================================================
HeaderBar::HeaderBar (AudioProcessorValueTreeState& state, PresetManager& pm) : apvts (state), presets (pm)
{
    for (auto* b : { &ampPage, &cabPage })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (false);
    }
    ampPage.setTooltip ("Amplifier");
    cabPage.setTooltip ("Cabinet / IR loader");
    ampPage.onClick = [this] { setPage (0); if (onPageChange) onPageChange (0); };
    cabPage.onClick = [this] { setPage (1); if (onPageChange) onPageChange (1); };

    for (auto* s : { &input, &gate, &spread, &output })
        setupKnob (*s);
    for (auto* l : { &inputValue, &gateValue, &spreadValue, &outputValue })
        addAndMakeVisible (l);

    inputAtt  = std::make_unique<SliderAttachment> (apvts, "input", input);
    gateAtt   = std::make_unique<SliderAttachment> (apvts, "gate", gate);
    spreadAtt = std::make_unique<SliderAttachment> (apvts, "spread", spread);
    outputAtt = std::make_unique<SliderAttachment> (apvts, "output", output);
    for (auto* l : { &inputValue, &gateValue, &spreadValue, &outputValue })
        l->sliderValueChanged (nullptr);

    addAndMakeVisible (inputMode);
    addAndMakeVisible (doubler);
    modeAtt    = std::make_unique<ButtonAttachment> (apvts, "inputMode", inputMode);
    doublerAtt = std::make_unique<ButtonAttachment> (apvts, "doubler", doubler);
    inputMode.setTooltip ("Stereo: sums both inputs. Mono: uses the left input only.");
    doubler.setTooltip ("Stereo doubler");

    // Oversampling: hidden combo carries the attachment, the buttons drive it.
    osBox.addItemList ({ "1x", "2x", "4x", "8x" }, 1);
    addChildComponent (osBox);
    osAtt = std::make_unique<ComboAttachment> (apvts, "oversampling", osBox);
    const char* osNames[4] = { "1x", "2x", "4x", "8x" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = osButtons[i];
        b.setButtonText (osNames[i]);
        b.setTooltip ("Run the circuit model at " + String (osNames[i]) + " the host rate (higher = less aliasing, more CPU)");
        b.onClick = [this, i] { osBox.setSelectedItemIndex (i, sendNotificationSync); };
        addAndMakeVisible (b);
    }
    auto syncOS = [this] { for (int i = 0; i < 4; ++i) osButtons[i].setToggleState (osBox.getSelectedItemIndex() == i, dontSendNotification); };
    osBox.onChange = syncOS;
    syncOS();

    // presets
    for (auto* b : { &saveBtn, &deleteBtn, &folderBtn, &prevBtn, &nextBtn })
        addAndMakeVisible (b);
    saveBtn.setTooltip ("Save as user preset");
    deleteBtn.setTooltip ("Delete user preset");
    folderBtn.setTooltip ("Show preset folder");
    saveBtn.onClick = [this] { savePresetDialog(); };
    deleteBtn.onClick = [this]
    {
        if (presets.deleteUserPreset (presets.getCurrentIndex()))
        {
            presets.loadPreset (0);
            refreshPresetList();
        }
    };
    folderBtn.onClick = [] { PresetManager::getUserPresetFolder().startAsProcess(); };
    prevBtn.onClick = [this] { presets.previous(); refreshPresetList(); };
    nextBtn.onClick = [this] { presets.next(); refreshPresetList(); };

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0 && idx != presets.getCurrentIndex())
            presets.loadPreset (idx);
        deleteBtn.setEnabled (idx >= presets.getNumFactoryPresets());
    };
    refreshPresetList();
}

HeaderBar::~HeaderBar() = default;

void HeaderBar::setupKnob (Slider& s)
{
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    s.setMouseDragSensitivity (220);
    s.setDoubleClickReturnValue (false, 0.0);
    addAndMakeVisible (s);
}

void HeaderBar::refreshPresetList()
{
    presets.refreshUserPresets();
    presetBox.clear (dontSendNotification);
    const auto names = presets.getPresetNames();
    const int nf = presets.getNumFactoryPresets();
    for (int i = 0; i < names.size(); ++i)
    {
        if (i == nf)
            presetBox.addSeparator();
        presetBox.addItem (names[i], i + 1);
    }
    presetBox.setSelectedItemIndex (presets.getCurrentIndex(), dontSendNotification);
    deleteBtn.setEnabled (presets.getCurrentIndex() >= nf);
}

void HeaderBar::savePresetDialog()
{
    saveWindow = std::make_unique<AlertWindow> ("Save preset", "Name for the new user preset:", MessageBoxIconType::NoIcon);
    saveWindow->addTextEditor ("name", presets.getCurrentIndex() >= presets.getNumFactoryPresets() ? presets.getCurrentName() : String ("My Plexi"));
    saveWindow->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    saveWindow->enterModalState (true, ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && saveWindow != nullptr)
        {
            if (presets.saveUserPreset (saveWindow->getTextEditorContents ("name")))
                refreshPresetList();
        }
        saveWindow.reset();
    }), false);
}

void HeaderBar::setPage (int p)
{
    page = p;
    ampPage.setToggleState (p == 0, dontSendNotification);
    cabPage.setToggleState (p == 1, dontSendNotification);
}

//==============================================================================
namespace
{
    void caption (Graphics& g, const String& text, Rectangle<int> r)
    {
        g.setColour (Colours_::text);
        g.setFont (uiFont (13.0f, true));
        g.drawText (text, r, Justification::centred);
    }
}

void HeaderBar::paint (Graphics& g)
{
    g.fillAll (Colours_::background);

    // brand
    g.setColour (Colours_::text);
    g.setFont (uiFont (15.0f, true));
    g.drawText ("BF-50 PLEXI", getWidth() - 300, 14, 280, 20, Justification::centredRight);
    g.setColour (Colours_::dimText);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("CIRCUIT-MODELED 1966 BLACK FLAG 50W", getWidth() - 300, 32, 280, 14, Justification::centredRight);

    // vertical end bars like hardware rack ears
    g.setColour (Colour (0xff1f1f1f));
    g.fillRect (12, 62, 5, 100);
    g.fillRect (getWidth() - 17, 62, 5, 100);

    caption (g, "INPUT", { 30, 60, 90, 16 });
    caption (g, "GATE", { 132, 60, 70, 16 });
    caption (g, "OVERSAMPLING", { 210, 60, 132, 16 });
    caption (g, "INPUT MODE", { 352, 60, 110, 16 });
    caption (g, "PRESETS", { 640, 60, 290, 16 });
    caption (g, "OUTPUT", { 980, 60, 90, 16 });

    // DOUBLER with rules either side
    g.setColour (Colours_::text);
    g.setFont (uiFont (13.0f, true));
    g.drawText ("DOUBLER", 480, 60, 140, 16, Justification::centred);
    g.drawLine (474.0f, 68.0f, 500.0f, 68.0f, 1.0f);
    g.drawLine (600.0f, 68.0f, 626.0f, 68.0f, 1.0f);

    g.setFont (uiFont (11.5f, true));
    g.setColour (Colours_::text);
    g.drawText ("STEREO", 404, 90, 60, 14, Justification::centredLeft);
    g.drawText ("MONO", 404, 118, 60, 14, Justification::centredLeft);
    g.drawText ("ON", 518, 90, 30, 14, Justification::centredLeft);
    g.drawText ("OFF", 518, 118, 30, 14, Justification::centredLeft);
    g.setFont (uiFont (10.0f, true));
    g.drawText ("SPREAD", 556, 74, 60, 12, Justification::centred);

    g.setColour (Colours_::dimText);
    g.setFont (uiFont (10.5f, false));
    g.drawText ("ANTI-ALIASING", 210, 136, 132, 14, Justification::centred);

    // thin separator under the header
    g.setColour (Colour (0xff1c1c1c));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
}

void HeaderBar::resized()
{
    const int cx = getWidth() / 2;
    ampPage.setBounds (cx - 50, 8, 40, 40);
    cabPage.setBounds (cx + 10, 8, 40, 40);

    input.setBounds (36, 78, 78, 78);
    inputValue.setBounds (30, 154, 90, 18);

    gate.setBounds (142, 86, 50, 50);
    gateValue.setBounds (122, 140, 90, 18);

    for (int i = 0; i < 4; ++i)
        osButtons[i].setBounds (214 + i * 32, 98, 28, 26);

    inputMode.setBounds (370, 84, 26, 52);
    doubler.setBounds (486, 84, 26, 52);
    spread.setBounds (560, 88, 52, 52);
    spreadValue.setBounds (546, 140, 80, 18);

    saveBtn.setBounds (716, 80, 28, 28);
    deleteBtn.setBounds (756, 80, 28, 28);
    folderBtn.setBounds (796, 80, 28, 28);
    prevBtn.setBounds (642, 116, 26, 28);
    presetBox.setBounds (672, 116, 216, 28);
    nextBtn.setBounds (892, 116, 26, 28);

    output.setBounds (986, 78, 78, 78);
    outputValue.setBounds (980, 154, 90, 18);
}

} // namespace bf50
