#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/PlexiAmp.h"
#include "dsp/CabinetIR.h"
#include "Presets.h"

class BF50AudioProcessor : public juce::AudioProcessor
{
public:
    BF50AudioProcessor();
    ~BF50AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    bf50::PresetManager presets { apvts };
    bf50::CabinetIR cabinet;

    // Tuner (analysis happens on the message thread)
    std::atomic<bool> tunerOpen { false };
    float analyseTuner() { return pitch.analyse(); }
    float getTunerLevel() const { return pitch.getLevel(); }

    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

    static constexpr int oversamplingFactors[] { 1, 2, 4, 8 };

private:
    void configureAmp (int osIndex);
    void updateAmpControls (int numBaseSamples);
    double feedbackResistor() const;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;
    bf50::PlexiAmp amp;
    bf50::NoiseGate gate;
    bf50::Doubler doubler;
    bf50::PitchDetector pitch;

    juce::AudioBuffer<float> mono, stereo;
    double baseRate = 48000.0;
    int maxBlock = 512;
    int currentOS = -1;
    int currentModel = -1;
    int modelFade = 0;
    static constexpr int fadeLength = 2048;

    juce::SmoothedValue<float> inGain, outGain;
    std::array<juce::SmoothedValue<float>, 6> knobSmooth;   // presence, bass, middle, treble, vol1, vol2

    // cached parameter pointers
    std::atomic<float>* pInput {}; std::atomic<float>* pGate {}; std::atomic<float>* pInputMode {};
    std::atomic<float>* pOS {}; std::atomic<float>* pDoubler {}; std::atomic<float>* pSpread {};
    std::atomic<float>* pOutput {}; std::atomic<float>* pPower {}; std::atomic<float>* pOperate {};
    std::atomic<float>* pChannel {}; std::atomic<float>* pCabOn {}; std::atomic<float>* pLowCut {};
    std::atomic<float>* pHighCut {}; std::atomic<float>* pCabLevel {}; std::atomic<float>* pTunerMute {};
    std::atomic<float>* pModel {}; std::atomic<float>* pNfb {};
    std::array<std::atomic<float>*, 6> pKnobs {};

    static constexpr float voltsPerFullScale = 1.5f;   // 0 dBFS at the input = 1.5 V peak at the jack
    static constexpr float fullScalePerVolt  = 1.0f / 40.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BF50AudioProcessor)
};
