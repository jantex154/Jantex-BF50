#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
    const char* const knobIDs[6] = { "presence", "bass", "middle", "treble", "volume1", "volume2" };
}

//==============================================================================
APVTS::ParameterLayout BF50AudioProcessor::createParameterLayout()
{
    using namespace juce;
    APVTS::ParameterLayout layout;

    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB")
                     .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });
    auto knobAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); });

    // ---- header / global
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate", NormalisableRange<float> (-96.0f, -20.0f, 0.1f), -96.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= -95.0f ? String ("Off") : String (v, 1) + " dB"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "inputMode", 1 }, "Input Mode", StringArray { "Mono", "Stereo" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "oversampling", 1 }, "Oversampling", StringArray { "1x", "2x", "4x", "8x" }, 2));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "doubler", 1 }, "Doubler", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "spread", 1 }, "Doubler Spread", NormalisableRange<float> (1.0f, 25.0f, 0.01f), 6.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-36.0f, 12.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "tunerMute", 1 }, "Tuner Mute", true));

    // ---- amplifier model
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "ampModel", 1 }, "Amp Model",
                    StringArray { "BF-50 (1966 Black Flag 50W)", "SB-100 (1967 Super Bass 100W)" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "nfb", 1 }, "Negative Feedback (SB-100)",
                    StringArray { "27k (Stock)", "47k" }, 0));

    // ---- amplifier front panel
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "power", 1 }, "Mains", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "operate", 1 }, "Standby", true));
    const float knobDefaults[6] = { 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 3.0f };
    const char* const knobNames[6] = { "Presence", "Bass", "Middle", "Treble", "Volume I (High Treble)", "Volume II (Normal)" };
    for (int i = 0; i < 6; ++i)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { knobIDs[i], 1 }, knobNames[i], NormalisableRange<float> (0.0f, 10.0f, 0.01f), knobDefaults[i], knobAttr));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "channel", 1 }, "Input Jack", StringArray { "High Treble", "Normal", "Jumpered" }, 2));

    // ---- cabinet
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "cabOn", 1 }, "Cabinet IR", true));
    NormalisableRange<float> lowRange (20.0f, 400.0f, 0.1f); lowRange.setSkewForCentre (90.0f);
    NormalisableRange<float> highRange (2000.0f, 20000.0f, 1.0f); highRange.setSkewForCentre (7000.0f);
    auto hzAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String ((int) v) + " Hz"; });
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "cabLowCut", 1 }, "Cab Low Cut", lowRange, 40.0f, hzAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "cabHighCut", 1 }, "Cab High Cut", highRange, 12000.0f, hzAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "cabLevel", 1 }, "Cab Level", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, dbAttr));

    return layout;
}

//==============================================================================
BF50AudioProcessor::BF50AudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BF50", createParameterLayout())
{
    // Build the tube tables up front (not on the audio thread).
    bf50::TriodeTable::get12AX7();
    bf50::PentodeTable::getEL34();

    pInput = apvts.getRawParameterValue ("input");
    pGate = apvts.getRawParameterValue ("gate");
    pInputMode = apvts.getRawParameterValue ("inputMode");
    pOS = apvts.getRawParameterValue ("oversampling");
    pDoubler = apvts.getRawParameterValue ("doubler");
    pSpread = apvts.getRawParameterValue ("spread");
    pOutput = apvts.getRawParameterValue ("output");
    pPower = apvts.getRawParameterValue ("power");
    pOperate = apvts.getRawParameterValue ("operate");
    pChannel = apvts.getRawParameterValue ("channel");
    pCabOn = apvts.getRawParameterValue ("cabOn");
    pLowCut = apvts.getRawParameterValue ("cabLowCut");
    pHighCut = apvts.getRawParameterValue ("cabHighCut");
    pCabLevel = apvts.getRawParameterValue ("cabLevel");
    pTunerMute = apvts.getRawParameterValue ("tunerMute");
    pModel = apvts.getRawParameterValue ("ampModel");
    pNfb = apvts.getRawParameterValue ("nfb");
    for (int i = 0; i < 6; ++i)
        pKnobs[(size_t) i] = apvts.getRawParameterValue (knobIDs[i]);

    for (int i = 1; i < 4; ++i)
        oversamplers[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (
            1, (size_t) i, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
}

bool BF50AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

//==============================================================================
void BF50AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = juce::jmax (samplesPerBlock, 32);

    for (int i = 1; i < 4; ++i)
    {
        oversamplers[(size_t) i]->initProcessing ((size_t) maxBlock);
        oversamplers[(size_t) i]->reset();
    }

    mono.setSize (1, maxBlock);
    stereo.setSize (2, maxBlock);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    cabinet.prepare (spec);
    gate.prepare (sampleRate);
    doubler.prepare (sampleRate, maxBlock);
    pitch.prepare (sampleRate);

    inGain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pInput->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    for (size_t i = 0; i < knobSmooth.size(); ++i)
    {
        knobSmooth[i].reset (sampleRate, 0.06);
        knobSmooth[i].setCurrentAndTargetValue (pKnobs[i]->load());
    }

    currentOS = -1;
    configureAmp ((int) pOS->load());
}

void BF50AudioProcessor::configureAmp (int osIndex)
{
    osIndex = juce::jlimit (0, 3, osIndex);
    currentOS = osIndex;

    bf50::AmpControls c;
    c.presence = knobSmooth[0].getCurrentValue(); c.bass = knobSmooth[1].getCurrentValue();
    c.middle = knobSmooth[2].getCurrentValue();   c.treble = knobSmooth[3].getCurrentValue();
    c.volumeHighTreble = knobSmooth[4].getCurrentValue(); c.volumeNormal = knobSmooth[5].getCurrentValue();
    c.inputSelect = (int) pChannel->load();
    currentModel = (int) pModel->load();
    amp.setModel (currentModel == 1 ? bf50::AmpModel::SuperBass100 : bf50::AmpModel::BlackFlag50);
    amp.setFeedbackResistor (feedbackResistor());
    amp.prepare (baseRate * oversamplingFactors[osIndex]);
    amp.setControls (c, true);

    if (osIndex > 0)
    {
        oversamplers[(size_t) osIndex]->reset();
        setLatencySamples (juce::roundToInt (oversamplers[(size_t) osIndex]->getLatencyInSamples()));
    }
    else
    {
        setLatencySamples (0);
    }
}

double BF50AudioProcessor::feedbackResistor() const
{
    // The 47k option is the Super Bass mod; the 50 W black flag keeps its stock 27k.
    return ((int) pModel->load() == 1 && pNfb->load() > 0.5f) ? 47e3 : 27e3;
}

void BF50AudioProcessor::updateAmpControls (int numBaseSamples)
{
    bf50::AmpControls c;
    double* v[6] = { &c.presence, &c.bass, &c.middle, &c.treble, &c.volumeHighTreble, &c.volumeNormal };
    for (size_t i = 0; i < knobSmooth.size(); ++i)
    {
        knobSmooth[i].setTargetValue (pKnobs[i]->load());
        knobSmooth[i].skip (numBaseSamples);
        *v[i] = (double) knobSmooth[i].getCurrentValue();
    }
    c.inputSelect = (int) pChannel->load();
    amp.setControls (c);
    amp.setFeedbackResistor (feedbackResistor());
}

void BF50AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (n == 0)
        return;

    if (n > maxBlock)   // defensive: some hosts exceed the announced size
    {
        for (int start = 0; start < n; start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - start);
            juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);
            juce::MidiBuffer dummy;
            processBlock (sub, dummy);
        }
        return;
    }

    // ---- input -> mono
    auto* m = mono.getWritePointer (0);
    const bool stereoIn = pInputMode->load() > 0.5f && numIn > 1;
    if (numIn == 0)
        juce::FloatVectorOperations::clear (m, n);
    else if (stereoIn)
    {
        juce::FloatVectorOperations::copy (m, buffer.getReadPointer (0), n);
        juce::FloatVectorOperations::add (m, buffer.getReadPointer (1), n);
        juce::FloatVectorOperations::multiply (m, 0.5f, n);
    }
    else
        juce::FloatVectorOperations::copy (m, buffer.getReadPointer (0), n);

    inGain.setTargetValue (juce::Decibels::decibelsToGain (pInput->load()));
    inGain.applyGain (m, n);

    {
        const auto r = juce::FloatVectorOperations::findMinAndMax (m, n);
        inputPeak.store (juce::jmax (inputPeak.load() * 0.9f, std::abs (r.getStart()), std::abs (r.getEnd())));
    }

    const bool tuning = tunerOpen.load();
    if (tuning)
        pitch.push (m, n);

    const float gateDb = pGate->load();
    for (int i = 0; i < n; ++i)
        m[i] = gate.process (m[i], gateDb);

    // ---- amp
    const int osIndex = (int) pOS->load();
    if (osIndex != currentOS || (int) pModel->load() != currentModel)
    {
        configureAmp (osIndex);
        modelFade = 0;   // ramp in after a circuit change to avoid a click
    }

    const bool ampOn = pPower->load() > 0.5f && pOperate->load() > 0.5f;

    if (ampOn)
    {
        constexpr int chunk = 32;
        for (int start = 0; start < n; start += chunk)
        {
            const int len = juce::jmin (chunk, n - start);
            updateAmpControls (len);

            float* base = m + start;
            if (currentOS == 0)
            {
                for (int i = 0; i < len; ++i)
                    base[i] = (float) (amp.processSample ((double) base[i] * voltsPerFullScale) * fullScalePerVolt);
            }
            else
            {
                float* chans[1] = { base };
                juce::dsp::AudioBlock<float> block (chans, 1, (size_t) len);
                auto& os = *oversamplers[(size_t) currentOS];
                auto up = os.processSamplesUp (block);
                auto* u = up.getChannelPointer (0);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    u[i] = (float) (amp.processSample ((double) u[i] * voltsPerFullScale) * fullScalePerVolt);
                os.processSamplesDown (block);
            }
        }

        if (modelFade < fadeLength)
        {
            for (int i = 0; i < n && modelFade < fadeLength; ++i)
                m[i] *= (float) modelFade++ / (float) fadeLength;
        }
    }
    else
    {
        juce::FloatVectorOperations::clear (m, n);
    }

    // ---- cabinet
    {
        float* chans[1] = { m };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        cabinet.process (block, pCabOn->load() > 0.5f, pLowCut->load(), pHighCut->load(), pCabLevel->load());
    }

    // ---- doubler / stereo out
    auto* l = stereo.getWritePointer (0);
    auto* r = stereo.getWritePointer (1);
    doubler.process (m, l, r, n, pDoubler->load() > 0.5f && numOut > 1, pSpread->load());

    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue();
        l[i] *= g; r[i] *= g;
    }

    if (tuning && pTunerMute->load() > 0.5f)
    {
        juce::FloatVectorOperations::clear (l, n);
        juce::FloatVectorOperations::clear (r, n);
    }

    if (numOut >= 2)
    {
        buffer.copyFrom (0, 0, l, n);
        buffer.copyFrom (1, 0, r, n);
        for (int ch = 2; ch < numOut; ++ch)
            buffer.clear (ch, 0, n);
    }
    else if (numOut == 1)
    {
        buffer.copyFrom (0, 0, l, n);
        buffer.addFrom (0, 0, r, n);
        buffer.applyGain (0, 0, n, 0.5f);
    }

    const auto mag = buffer.getMagnitude (0, n);
    outputPeak.store (juce::jmax (outputPeak.load() * 0.9f, mag));
}

//==============================================================================
juce::AudioProcessorEditor* BF50AudioProcessor::createEditor()
{
    return new BF50AudioProcessorEditor (*this);
}

int BF50AudioProcessor::getNumPrograms()                       { return juce::jmax (1, presets.getPresetNames().size()); }
int BF50AudioProcessor::getCurrentProgram()                    { return presets.getCurrentIndex(); }
void BF50AudioProcessor::setCurrentProgram (int index)         { presets.loadPreset (index); }
const juce::String BF50AudioProcessor::getProgramName (int i)  { return presets.getPresetNames()[i]; }

void BF50AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    const auto irFile = cabinet.getIRFile();
    state.setProperty ("irPath", irFile.existsAsFile() ? irFile.getFullPathName() : juce::String(), nullptr);
    state.setProperty ("preset", presets.getCurrentIndex(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BF50AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    const juce::String irPath = state.getProperty ("irPath", {});
    apvts.replaceState (state);

    if (irPath.isNotEmpty())
    {
        juce::String err;
        const juce::File f (irPath);
        if (! (f.existsAsFile() && cabinet.loadIRFile (f, err)))
            cabinet.loadBuiltInIR();
    }
    else
    {
        cabinet.loadBuiltInIR();
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BF50AudioProcessor();
}
