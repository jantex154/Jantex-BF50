#include "CabPanel.h"
#include <juce_dsp/juce_dsp.h>

namespace bf50
{

using namespace juce;

namespace
{
    const Rectangle<float> cabArea { 50.0f, 34.0f, 380.0f, 420.0f };
    const Rectangle<int> plotArea { 480, 250, 580, 200 };

    bool isAudioFile (const String& path)
    {
        return path.endsWithIgnoreCase (".wav") || path.endsWithIgnoreCase (".aif") || path.endsWithIgnoreCase (".aiff")
            || path.endsWithIgnoreCase (".flac");
    }
}

CabPanel::CabPanel (AudioProcessorValueTreeState& state, CabinetIR& cab) : apvts (state), cabinet (cab)
{
    for (auto* b : { &loadBtn, &builtInBtn, &prevBtn, &nextBtn })
        addAndMakeVisible (b);

    loadBtn.setTooltip ("Load a cabinet impulse response (WAV / AIFF / FLAC). You can also drag files onto this page.");
    builtInBtn.setTooltip ("Use the built-in 4x12 impulse response");
    prevBtn.setTooltip ("Previous IR in the same folder");
    nextBtn.setTooltip ("Next IR in the same folder");

    loadBtn.onClick = [this]
    {
        auto start = cabinet.getIRFile();
        chooser = std::make_unique<FileChooser> ("Load cabinet IR", start.existsAsFile() ? start.getParentDirectory() : File::getSpecialLocation (File::userDocumentsDirectory),
                                                 "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile())
                loadFile (f);
        });
    };
    builtInBtn.onClick = [this] { cabinet.loadBuiltInIR(); errorText.clear(); analyseIR(); repaint(); };
    prevBtn.onClick = [this] { stepFolder (-1); };
    nextBtn.onClick = [this] { stepFolder (1); };

    addAndMakeVisible (cabOn);
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, "cabOn", cabOn);

    for (auto* s : { &lowCut, &highCut, &level })
    {
        s->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (s);
    }
    lowAtt   = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, "cabLowCut", lowCut);
    highAtt  = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, "cabHighCut", highCut);
    levelAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, "cabLevel", level);
    for (auto* l : { &lowVal, &highVal, &levelVal })
    {
        addAndMakeVisible (l);
        l->sliderValueChanged (nullptr);
    }

    analyseIR();
    startTimerHz (5);
}

CabPanel::~CabPanel() { stopTimer(); }

void CabPanel::timerCallback()
{
    if (cabinet.getIRName() != shownName)
    {
        analyseIR();
        repaint();
    }
}

void CabPanel::loadFile (const File& f)
{
    String err;
    if (cabinet.loadIRFile (f, err))
        errorText.clear();
    else
        errorText = err;
    analyseIR();
    repaint();
}

void CabPanel::stepFolder (int delta)
{
    const auto current = cabinet.getIRFile();
    if (! current.existsAsFile())
        return;

    Array<File> files;
    for (const auto& f : current.getParentDirectory().findChildFiles (File::findFiles, false))
        if (isAudioFile (f.getFullPathName()))
            files.add (f);
    files.sort();
    if (files.isEmpty())
        return;

    const int idx = files.indexOf (current);
    const int next = ((idx < 0 ? 0 : idx) + delta + files.size()) % files.size();
    loadFile (files[next]);
}

bool CabPanel::isInterestedInFileDrag (const StringArray& files)
{
    for (const auto& f : files)
        if (isAudioFile (f))
            return true;
    return false;
}

void CabPanel::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    for (const auto& f : files)
        if (isAudioFile (f))
        {
            loadFile (File (f));
            break;
        }
    repaint();
}

void CabPanel::analyseIR()
{
    shownName = cabinet.getIRName();
    const auto ir = cabinet.getIRCopy();
    const double sr = cabinet.getIRSampleRate();
    wave.clear();
    responseDb.clear();
    if (ir.getNumSamples() == 0)
        return;

    const int n = ir.getNumSamples();
    irLengthMs = (float) (1000.0 * n / sr);
    const float* d = ir.getReadPointer (0);

    // envelope of the first 60 ms (or the whole IR)
    const int shown = jmin (n, (int) (0.06 * sr));
    const int bins = 280;
    float peak = 1.0e-9f;
    for (int i = 0; i < n; ++i) peak = jmax (peak, std::abs (d[i]));
    for (int b = 0; b < bins; ++b)
    {
        const int s0 = b * shown / bins, s1 = jmax (s0 + 1, (b + 1) * shown / bins);
        float mx = 0.0f, mn = 0.0f;
        for (int i = s0; i < s1; ++i) { mx = jmax (mx, d[i]); mn = jmin (mn, d[i]); }
        wave.push_back (mx / peak);
        wave.push_back (mn / peak);
    }

    // magnitude response
    constexpr int order = 14, size = 1 << order;
    std::vector<float> fftData (2 * size, 0.0f);
    std::copy (d, d + jmin (n, size), fftData.begin());
    dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const int points = 200;
    float maxDb = -200.0f;
    for (int p = 0; p < points; ++p)
    {
        const double f = 20.0 * std::pow (1000.0, (double) p / (points - 1));
        const double bin = f / sr * size;
        // smooth over a 1/6-octave window
        const int b0 = jmax (1, (int) (bin / 1.06)), b1 = jmin (size / 2 - 1, jmax (b0 + 1, (int) (bin * 1.06)));
        double acc = 0.0;
        for (int b = b0; b <= b1; ++b) acc += fftData[(size_t) b] * fftData[(size_t) b];
        const float db = (float) (10.0 * std::log10 (acc / (b1 - b0 + 1) + 1.0e-20));
        responseDb.push_back (db);
        maxDb = jmax (maxDb, db);
    }
    for (auto& v : responseDb) v -= maxDb;
}

void CabPanel::resized()
{
    loadBtn.setBounds (480, 112, 130, 32);
    builtInBtn.setBounds (618, 112, 140, 32);
    prevBtn.setBounds (766, 112, 32, 32);
    nextBtn.setBounds (802, 112, 32, 32);
    cabOn.setBounds (1010, 30, 26, 52);

    lowCut.setBounds (870, 104, 54, 54);
    highCut.setBounds (936, 104, 54, 54);
    level.setBounds (1002, 104, 54, 54);
    lowVal.setBounds (852, 182, 90, 16);
    highVal.setBounds (918, 182, 90, 16);
    levelVal.setBounds (984, 182, 90, 16);

    // basketweave cloth for the cab drawing
    cloth = Image (Image::RGB, (int) cabArea.getWidth(), (int) cabArea.getHeight(), true);
    Graphics g (cloth);
    g.fillAll (Colour (0xff15110c));
    Random rng (412);
    const int cell = 9;
    for (int y = 0; y < cloth.getHeight(); y += cell)
        for (int x = 0; x < cloth.getWidth(); x += cell)
        {
            const bool horiz = ((x / cell + y / cell) % 2) == 0;
            for (int k = 0; k < 3; ++k)
            {
                g.setColour (Colour (0xff8c7a58).withMultipliedBrightness (0.72f + rng.nextFloat() * 0.22f + (k == 1 ? 0.12f : 0.0f)));
                if (horiz) g.fillRect ((float) x + 0.5f, (float) y + 0.7f + (float) k * 2.8f, (float) cell - 1.0f, 1.8f);
                else       g.fillRect ((float) x + 0.7f + (float) k * 2.8f, (float) y + 0.5f, 1.8f, (float) cell - 1.0f);
            }
        }
}

void CabPanel::drawCabinet (Graphics& g, Rectangle<float> r)
{
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (r.translated (5, 8), 16.0f);
    g.setColour (Colour (0xff101010));
    g.fillRoundedRectangle (r, 16.0f);

    auto baffle = r.reduced (24.0f, 24.0f);
    // the speakers are hidden behind the cloth; hint at them with shading
    g.drawImage (cloth, baffle, RectanglePlacement::fillDestination);
    for (int i = 0; i < 4; ++i)
    {
        const float cx = baffle.getX() + baffle.getWidth() * (i % 2 == 0 ? 0.27f : 0.73f);
        const float cy = baffle.getY() + baffle.getHeight() * (i < 2 ? 0.30f : 0.70f);
        ColourGradient cone (Colours::black.withAlpha (0.0f), cx, cy, Colours::black.withAlpha (0.28f), cx + 70, cy, true);
        g.setGradientFill (cone);
        g.fillEllipse (Rectangle<float> (150, 150).withCentre ({ cx, cy }));
    }
    g.setColour (Colour (0xffe9e4d8));
    g.drawRoundedRectangle (baffle.expanded (3.0f), 6.0f, 2.8f);

    // script badge
    g.setFont (scriptFont (30.0f));
    g.setColour (Colour (0xfff4eedf));
    g.drawText ("Plexi Fifty", Rectangle<float> (baffle.getX(), baffle.getY() + 12, baffle.getWidth(), 40), Justification::centred);

    // corners
    g.setColour (Colour (0xff050505));
    for (auto c : { r.getTopLeft(), r.getTopRight().translated (-40, 0), r.getBottomLeft().translated (0, -40), r.getBottomRight().translated (-40, -40) })
        g.fillRoundedRectangle (c.x, c.y, 40, 40, 10.0f);

    g.setColour (Colours_::dimText);
    g.setFont (uiFont (12.0f, true));
    g.drawText ("4 x 12  CLOSED BACK", r.withTop (r.getBottom() + 10).withHeight (16), Justification::centred);
}

void CabPanel::paint (Graphics& g)
{
    ColourGradient bg (Colour (0xff181818), (float) getWidth() * 0.5f, 100.0f, Colour (0xff050505), (float) getWidth() * 0.5f, (float) getHeight() + 200.0f, true);
    g.setGradientFill (bg);
    g.fillAll();

    drawCabinet (g, cabArea);

    const bool enabled = apvts.getRawParameterValue ("cabOn")->load() > 0.5f;

    g.setColour (Colours_::text);
    g.setFont (uiFont (18.0f, true));
    g.drawText ("CABINET  /  IR LOADER", 480, 30, 400, 24, Justification::centredLeft);
    g.setFont (uiFont (12.0f, true));
    g.drawText ("CAB", 966, 30, 40, 14, Justification::centredRight);
    g.setColour (enabled ? Colours_::accent : Colours_::dimText);
    g.drawText (enabled ? "ON" : "BYPASSED", 900, 66, 106, 14, Justification::centredRight);

    // current IR
    auto nameBox = Rectangle<int> (480, 64, 360, 34);
    g.setColour (Colour (0xff111111));
    g.fillRoundedRectangle (nameBox.toFloat(), 4.0f);
    g.setColour (dragOver ? Colours_::accent : Colour (0xff353535));
    g.drawRoundedRectangle (nameBox.toFloat(), 4.0f, dragOver ? 2.0f : 1.0f);
    g.setColour (Colours_::text);
    g.setFont (uiFont (14.0f, true));
    g.drawFittedText (shownName.isEmpty() ? String ("No IR loaded") : shownName, nameBox.reduced (10, 0), Justification::centredLeft, 1);
    g.setColour (Colours_::dimText);
    g.setFont (uiFont (11.0f));
    g.drawText (String (irLengthMs, 1) + " ms", nameBox.reduced (10, 0), Justification::centredRight);

    g.setFont (uiFont (11.5f));
    if (errorText.isNotEmpty())
    {
        g.setColour (Colour (0xffff6b5a));
        g.drawFittedText (errorText, 480, 152, 380, 30, Justification::topLeft, 2);
    }
    else
    {
        g.setColour (Colours_::dimText);
        g.drawFittedText ("Drop WAV / AIFF / FLAC impulse responses here. Mono or stereo (summed), any sample rate.",
                          480, 152, 380, 30, Justification::topLeft, 2);
    }

    g.setColour (Colours_::text);
    g.setFont (uiFont (12.0f, true));
    g.drawText ("LOW CUT", 852, 90, 90, 14, Justification::centred);
    g.drawText ("HIGH CUT", 918, 90, 90, 14, Justification::centred);
    g.drawText ("LEVEL", 984, 90, 90, 14, Justification::centred);

    // ---- response plot
    auto pa = plotArea.toFloat();
    g.setColour (Colour (0xff0c0c0c));
    g.fillRoundedRectangle (pa, 6.0f);
    g.setColour (Colour (0xff2a2a2a));
    g.drawRoundedRectangle (pa, 6.0f, 1.0f);

    auto resp = pa.reduced (12.0f, 10.0f);
    auto waveR = resp.removeFromRight (150.0f);
    resp.removeFromRight (12.0f);

    g.setFont (uiFont (10.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = resp.getX() + resp.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
        g.setColour (Colour (0xff1d1d1d));
        g.drawVerticalLine ((int) x, resp.getY(), resp.getBottom() - 12);
        g.setColour (Colours_::dimText);
        g.drawText (f >= 1000.0f ? String ((int) (f / 1000.0f)) + "k" : String ((int) f), (int) x - 15, (int) resp.getBottom() - 11, 30, 11, Justification::centred);
    }
    for (int db = 0; db >= -40; db -= 10)
    {
        const float y = resp.getY() + (resp.getHeight() - 14) * (float) -db / 45.0f;
        g.setColour (Colour (0xff1d1d1d));
        g.drawHorizontalLine ((int) y, resp.getX(), resp.getRight());
    }

    if (! responseDb.empty())
    {
        Path p;
        for (size_t i = 0; i < responseDb.size(); ++i)
        {
            const float x = resp.getX() + resp.getWidth() * (float) i / (float) (responseDb.size() - 1);
            const float y = resp.getY() + (resp.getHeight() - 14) * jlimit (0.0f, 1.0f, -responseDb[i] / 45.0f);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (enabled ? Colours_::accent : Colours_::dimText);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved));
    }

    // IR envelope
    g.setColour (Colour (0xff1d1d1d));
    g.drawHorizontalLine ((int) waveR.getCentreY(), waveR.getX(), waveR.getRight());
    if (! wave.empty())
    {
        const int bins = (int) wave.size() / 2;
        g.setColour ((enabled ? Colours_::text : Colours_::dimText).withAlpha (0.85f));
        for (int b = 0; b < bins; ++b)
        {
            const float x = waveR.getX() + waveR.getWidth() * (float) b / (float) bins;
            const float y0 = waveR.getCentreY() - wave[(size_t) (2 * b)] * waveR.getHeight() * 0.45f;
            const float y1 = waveR.getCentreY() - wave[(size_t) (2 * b + 1)] * waveR.getHeight() * 0.45f;
            g.drawVerticalLine ((int) x, jmin (y0, y1), jmax (y0, y1) + 1.0f);
        }
    }
    g.setColour (Colours_::dimText);
    g.setFont (uiFont (10.0f));
    g.drawText ("IR (first 60 ms)", waveR.toNearestInt().removeFromBottom (12), Justification::centred);
    g.drawText ("Frequency response", resp.toNearestInt().removeFromTop (12), Justification::topLeft);
}

} // namespace bf50
