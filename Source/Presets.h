#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace bf50
{

/** Factory presets (built in) + user presets (XML files in the user's app-data
    folder). Presets store amp/front-panel settings; the loaded IR is kept.   */
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    juce::StringArray getPresetNames() const;
    int getNumFactoryPresets() const;
    int getCurrentIndex() const noexcept { return current; }
    juce::String getCurrentName() const;

    void loadPreset (int index);
    void next();
    void previous();

    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (int index);
    void refreshUserPresets();

    static juce::File getUserPresetFolder();

private:
    struct Factory { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<Factory>& factory();
    void applyValues (const std::vector<std::pair<juce::String, float>>& values);

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<juce::File> userFiles;
    int current = 0;
};

} // namespace bf50
