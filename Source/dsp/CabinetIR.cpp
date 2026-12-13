#include "CabinetIR.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace bf50
{

namespace
{
    void normaliseEnergy (juce::AudioBuffer<float>& b)
    {
        double e = 0.0;
        const float* p = b.getReadPointer (0);
        for (int i = 0; i < b.getNumSamples(); ++i)
            e += (double) p[i] * p[i];
        if (e > 1.0e-12)
            b.applyGain ((float) (1.0 / std::sqrt (e)));
    }
}

CabinetIR::CabinetIR()
{
    level.setCurrentAndTargetValue (1.0f);
}

void CabinetIR::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    juce::dsp::ProcessSpec mono { spec.sampleRate, spec.maximumBlockSize, 1 };
    convolution.prepare (mono);
    lowCut.prepare (mono);
    highCut.prepare (mono);
    lowCut.coefficients  = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 20.0f, 0.707f);
    highCut.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 20000.0f, 0.707f);
    lastLow = lastHigh = -1.0f;
    level.reset (sampleRate, 0.05);

    bool hasIR;
    {
        const juce::ScopedLock sl (irLock);
        hasIR = irForDisplay.getNumSamples() > 0;
    }
    if (! hasIR)
        loadBuiltInIR();
}

void CabinetIR::reset()
{
    convolution.reset();
    lowCut.reset();
    highCut.reset();
}

void CabinetIR::process (juce::dsp::AudioBlock<float>& block, bool enabled, float lowCutHz, float highCutHz, float levelDb)
{
    if (! enabled)
        return;

    if (std::abs (lowCutHz - lastLow) > 0.01f)
    {
        *lowCut.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (sampleRate, lowCutHz, 0.707f);
        lastLow = lowCutHz;
    }
    if (std::abs (highCutHz - lastHigh) > 0.01f)
    {
        const float f = juce::jmin (highCutHz, (float) (sampleRate * 0.45));
        *highCut.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (sampleRate, f, 0.707f);
        lastHigh = highCutHz;
    }

    juce::dsp::ProcessContextReplacing<float> ctx (block);
    convolution.process (ctx);
    lowCut.process (ctx);
    highCut.process (ctx);

    level.setTargetValue (juce::Decibels::decibelsToGain (levelDb));
    auto* d = block.getChannelPointer (0);
    for (size_t i = 0; i < block.getNumSamples(); ++i)
        d[i] *= level.getNextValue();
}

bool CabinetIR::loadIRFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Could not read \"" + file.getFileName() + "\" (supported: WAV, AIFF, FLAC).";
        return false;
    }

    const auto maxLen = (juce::int64) (reader->sampleRate * 2.0);   // 2 s is plenty for a cabinet
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len < 8)
    {
        error = "The impulse response is empty.";
        return false;
    }

    juce::AudioBuffer<float> raw ((int) reader->numChannels, len);
    reader->read (&raw, 0, len, 0, true, true);

    juce::AudioBuffer<float> mono (1, len);
    mono.clear();
    for (int ch = 0; ch < raw.getNumChannels(); ++ch)
        mono.addFrom (0, 0, raw, ch, 0, len, 1.0f / (float) raw.getNumChannels());

    normaliseEnergy (mono);
    setIR (std::move (mono), reader->sampleRate, file.getFileNameWithoutExtension(), file);
    return true;
}

void CabinetIR::loadBuiltInIR()
{
    constexpr double sr = 48000.0;
    setIR (makeBuiltIn412 (sr), sr, "Built-in 4x12 (25W greenbacks style)", {});
}

void CabinetIR::setIR (juce::AudioBuffer<float>&& ir, double sr, const juce::String& name, const juce::File& file)
{
    {
        const juce::ScopedLock sl (irLock);
        irForDisplay.makeCopyOf (ir);
        irRate = sr;
        irName = name;
        irFile = file;
    }
    convolution.loadImpulseResponse (std::move (ir), sr,
                                     juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::yes,
                                     juce::dsp::Convolution::Normalise::no);
}

juce::String CabinetIR::getIRName() const              { const juce::ScopedLock sl (irLock); return irName; }
juce::File CabinetIR::getIRFile() const                { const juce::ScopedLock sl (irLock); return irFile; }
double CabinetIR::getIRSampleRate() const              { const juce::ScopedLock sl (irLock); return irRate; }
juce::AudioBuffer<float> CabinetIR::getIRCopy() const  { const juce::ScopedLock sl (irLock); juce::AudioBuffer<float> b; b.makeCopyOf (irForDisplay); return b; }

juce::AudioBuffer<float> CabinetIR::makeBuiltIn412 (double sr)
{
    // A synthetic closed-back 4x12 response: cabinet thump, low-mid scoop,
    // the classic 2-4 kHz cone-breakup peaks and steep paper-cone roll-off,
    // plus short baffle/mic reflections.
    const int len = (int) (sr * 0.085);
    juce::AudioBuffer<float> ir (1, len);
    ir.clear();
    auto* d = ir.getWritePointer (0);
    d[0] = 1.0f;
    d[(int) (0.00055 * sr)] = -0.22f;
    d[(int) (0.00130 * sr)] = 0.12f;
    d[(int) (0.00270 * sr)] = -0.06f;

    using C = juce::dsp::IIR::Coefficients<float>;
    const std::vector<C::Ptr> chain {
        C::makeHighPass (sr, 72.0f, 0.85f),
        C::makePeakFilter (sr, 115.0f, 1.3f, juce::Decibels::decibelsToGain (5.0f)),
        C::makePeakFilter (sr, 420.0f, 0.9f, juce::Decibels::decibelsToGain (-3.5f)),
        C::makePeakFilter (sr, 1500.0f, 1.4f, juce::Decibels::decibelsToGain (2.0f)),
        C::makePeakFilter (sr, 2600.0f, 2.2f, juce::Decibels::decibelsToGain (6.0f)),
        C::makePeakFilter (sr, 4100.0f, 3.0f, juce::Decibels::decibelsToGain (3.0f)),
        C::makeLowPass (sr, 5400.0f, 0.75f),
        C::makeLowPass (sr, 6200.0f, 0.6f),
    };

    for (const auto& c : chain)
    {
        juce::dsp::IIR::Filter<float> f (c);
        f.reset();
        for (int i = 0; i < len; ++i)
            d[i] = f.processSample (d[i]);
    }

    // fade the tail
    const int fade = len / 4;
    for (int i = 0; i < fade; ++i)
        d[len - fade + i] *= 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) i / (float) fade));

    normaliseEnergy (ir);
    return ir;
}

} // namespace bf50
