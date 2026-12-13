#pragma once

#include <juce_dsp/juce_dsp.h>

namespace bf50
{

/** Cabinet section: impulse-response convolution (user IR files or the built-in
    synthesized 4x12), plus low/high cut and level.                             */
class CabinetIR
{
public:
    CabinetIR();

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();
    void process (juce::dsp::AudioBlock<float>& monoBlock, bool enabled, float lowCutHz, float highCutHz, float levelDb);

    /** Loads a .wav/.aiff/.flac IR. Safe to call from the message thread. */
    bool loadIRFile (const juce::File& file, juce::String& errorMessage);
    void loadBuiltInIR();

    juce::String getIRName() const;
    juce::File getIRFile() const;

    /** A copy of the currently loaded IR (for display). */
    juce::AudioBuffer<float> getIRCopy() const;
    double getIRSampleRate() const;

    static juce::AudioBuffer<float> makeBuiltIn412 (double sampleRate);

private:
    void setIR (juce::AudioBuffer<float>&& ir, double sr, const juce::String& name, const juce::File& file);

    juce::dsp::Convolution convolution { juce::dsp::Convolution::NonUniform { 256 } };
    juce::dsp::IIR::Filter<float> lowCut, highCut;
    juce::SmoothedValue<float> level;
    double sampleRate = 48000.0;
    float lastLow = -1.0f, lastHigh = -1.0f;

    mutable juce::CriticalSection irLock;
    juce::AudioBuffer<float> irForDisplay;
    double irRate = 48000.0;
    juce::String irName;
    juce::File irFile;
};

//==============================================================================
/** Simple downward noise gate with hysteresis, used ahead of the amp. */
class NoiseGate
{
public:
    void prepare (double sr)
    {
        fs = sr;
        envAtt = std::exp (-1.0f / (0.0005f * (float) fs));
        envRel = std::exp (-1.0f / (0.030f * (float) fs));
        gainAtt = std::exp (-1.0f / (0.001f * (float) fs));
        gainRel = std::exp (-1.0f / (0.080f * (float) fs));
        env = 0.0f; gain = 1.0f; hold = 0;
    }

    inline float process (float x, float thresholdDb) noexcept
    {
        if (thresholdDb <= -95.0f)
            return x;

        const float a = std::abs (x);
        env = a > env ? a + envAtt * (env - a) : a + envRel * (env - a);

        const float open  = juce::Decibels::decibelsToGain (thresholdDb);
        const float close = open * 0.5f;   // 6 dB hysteresis
        float target = gain > 0.5f ? (env < close ? 0.0f : 1.0f) : (env > open ? 1.0f : 0.0f);

        if (target < 0.5f && hold > 0) { target = 1.0f; --hold; }
        if (env > open) hold = (int) (0.05 * fs);

        gain = target > gain ? target + gainAtt * (gain - target) : target + gainRel * (gain - target);
        return x * gain;
    }

private:
    double fs = 48000.0;
    float envAtt = 0, envRel = 0, gainAtt = 0, gainRel = 0, env = 0, gain = 1;
    int hold = 0;
};

//==============================================================================
/** Stereo doubler: a modulated short delay panned opposite the dry amp. */
class Doubler
{
public:
    void prepare (double sr, int maxBlock)
    {
        fs = sr;
        line.prepare ({ sr, (juce::uint32) maxBlock, 1 });
        line.setMaximumDelayInSamples ((int) (0.06 * sr) + 4);
        line.reset();
        phase = 0.0;
    }

    void process (const float* mono, float* left, float* right, int n, bool on, float spreadMs) noexcept
    {
        if (! on)
        {
            juce::FloatVectorOperations::copy (left, mono, n);
            juce::FloatVectorOperations::copy (right, mono, n);
            return;
        }
        const double inc = 2.0 * juce::MathConstants<double>::pi * 0.35 / fs;
        for (int i = 0; i < n; ++i)
        {
            const double ms = spreadMs + 1.2 * std::sin (phase) + 6.0;
            phase += inc;
            line.pushSample (0, mono[i]);
            const float wet = line.popSample (0, (float) (ms * 0.001 * fs));
            left[i]  = 0.92f * mono[i] + 0.25f * wet;
            right[i] = 0.25f * mono[i] + 0.92f * wet;
        }
        if (phase > 1000.0) phase = std::fmod (phase, 2.0 * juce::MathConstants<double>::pi);
    }

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> line;
    double fs = 48000.0, phase = 0.0;
};

//==============================================================================
/** YIN pitch detector for the tuner. Runs on the message thread from samples
    the audio thread pushes into a lock-free FIFO (decimated by 4).           */
class PitchDetector
{
public:
    PitchDetector() : fifoBuffer (16384, 0.0f), window (2048, 0.0f), diff (2048, 0.0f) {}

    void prepare (double sr)
    {
        decimation = sr > 100000.0 ? 8 : 4;
        rate = sr / decimation;
        acc = 0.0f; accCount = 0;
    }

    /** Audio thread. */
    void push (const float* data, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            acc += data[i];
            if (++accCount == decimation)
            {
                const float s = acc / (float) decimation;
                acc = 0.0f; accCount = 0;
                int s1, n1, s2, n2;
                fifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 > 0) fifoBuffer[(size_t) s1] = s;
                else if (n2 > 0) fifoBuffer[(size_t) s2] = s;
                fifo.finishedWrite (n1 + n2);
            }
        }
    }

    /** Message thread: returns detected frequency in Hz or 0. */
    float analyse()
    {
        int s1, n1, s2, n2;
        const int avail = fifo.getNumReady();
        fifo.prepareToRead (avail, s1, n1, s2, n2);
        auto append = [this] (const float* p, int n)
        {
            if (n <= 0) return;
            if (n >= (int) window.size()) { std::copy (p + n - (int) window.size(), p + n, window.begin()); return; }
            std::move (window.begin() + n, window.end(), window.begin());
            std::copy (p, p + n, window.end() - n);
        };
        append (fifoBuffer.data() + s1, n1);
        append (fifoBuffer.data() + s2, n2);
        fifo.finishedRead (n1 + n2);

        const int W = (int) window.size() / 2;
        const int tauMin = (int) (rate / 1400.0), tauMax = std::min ((int) (rate / 50.0), W - 2);

        float energy = 0.0f;
        for (auto v : window) energy += v * v;
        level = std::sqrt (energy / (float) window.size());
        if (level < 2.0e-4f)
            return 0.0f;

        std::fill (diff.begin(), diff.begin() + tauMax + 2, 0.0f);
        for (int tau = 1; tau <= tauMax + 1; ++tau)
        {
            float s = 0.0f;
            for (int j = 0; j < W; ++j)
            {
                const float dlt = window[(size_t) j] - window[(size_t) (j + tau)];
                s += dlt * dlt;
            }
            diff[(size_t) tau] = s;
        }
        // cumulative mean normalised difference
        float running = 0.0f;
        diff[0] = 1.0f;
        for (int tau = 1; tau <= tauMax + 1; ++tau)
        {
            running += diff[(size_t) tau];
            diff[(size_t) tau] = running > 0.0f ? diff[(size_t) tau] * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = std::max (tauMin, 2); tau <= tauMax; ++tau)
        {
            if (diff[(size_t) tau] < 0.12f)
            {
                while (tau + 1 <= tauMax && diff[(size_t) (tau + 1)] < diff[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0)
            return 0.0f;

        const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const float den = a - 2.0f * b + c;
        const float shift = std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
        return (float) (rate / ((float) best + juce::jlimit (-1.0f, 1.0f, shift)));
    }

    float getLevel() const noexcept { return level; }

private:
    int decimation = 4;
    double rate = 12000.0;
    std::vector<float> fifoBuffer, window, diff;
    juce::AbstractFifo fifo { 16384 };
    float acc = 0.0f, level = 0.0f;
    int accCount = 0;
};

} // namespace bf50
