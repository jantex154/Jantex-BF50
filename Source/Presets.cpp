#include "Presets.h"

namespace bf50
{

namespace
{
    // Parameters a preset recalls (global I/O and tuner settings are left alone).
    const char* const presetParams[] = { "ampModel", "nfb", "presence", "bass", "middle", "treble", "volume1", "volume2", "channel",
                                         "gate", "doubler", "spread", "cabOn", "cabLowCut", "cabHighCut", "cabLevel" };
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    refreshUserPresets();
}

const std::vector<PresetManager::Factory>& PresetManager::factory()
{
    // channel: 0 = High Treble, 1 = Normal, 2 = Jumpered
    static const std::vector<Factory> presets {
        { "* Default",              { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 5 }, { "bass", 5 }, { "middle", 5 }, { "treble", 5 }, { "volume1", 5 }, { "volume2", 3 }, { "channel", 2 }, { "gate", -96 } } },
        { "Rock Rhythm Crunch",     { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 6 }, { "bass", 4 }, { "middle", 7 }, { "treble", 6 }, { "volume1", 6 }, { "volume2", 4 }, { "channel", 2 }, { "gate", -72 } } },
        { "Lead Push",              { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 5 }, { "bass", 4 }, { "middle", 8 }, { "treble", 7 }, { "volume1", 8 }, { "volume2", 5 }, { "channel", 2 }, { "gate", -68 } } },
        { "Everything On 10",       { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 10 }, { "bass", 10 }, { "middle", 10 }, { "treble", 10 }, { "volume1", 10 }, { "volume2", 10 }, { "channel", 2 }, { "gate", -64 } } },
        { "Edge Of Breakup",        { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 5 }, { "bass", 5 }, { "middle", 6 }, { "treble", 6 }, { "volume1", 3.5f }, { "volume2", 0 }, { "channel", 0 }, { "gate", -96 } } },
        { "Normal Channel Warmth",  { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 3 }, { "bass", 6 }, { "middle", 6 }, { "treble", 4 }, { "volume1", 0 }, { "volume2", 7 }, { "channel", 1 }, { "gate", -80 } } },
        { "Bright Chime",           { { "ampModel", 0 }, { "nfb", 0 }, { "presence", 7 }, { "bass", 3 }, { "middle", 5 }, { "treble", 7 }, { "volume1", 4.5f }, { "volume2", 0 }, { "channel", 0 }, { "gate", -96 } } },
        // 1967 Super Bass 100 W model (ampModel 1); nfb 0 = 27k stock, 1 = 47k
        { "SB-100 Clean Thump",     { { "ampModel", 1 }, { "nfb", 0 }, { "presence", 4 }, { "bass", 5 }, { "middle", 5 }, { "treble", 6 }, { "volume1", 0 }, { "volume2", 5 }, { "channel", 1 }, { "gate", -96 } } },
        { "SB-100 Rhythm Crunch",   { { "ampModel", 1 }, { "nfb", 0 }, { "presence", 6 }, { "bass", 3 }, { "middle", 8 }, { "treble", 7 }, { "volume1", 8 }, { "volume2", 3 }, { "channel", 2 }, { "gate", -72 } } },
        { "SB-100 47k Raw Rock",    { { "ampModel", 1 }, { "nfb", 1 }, { "presence", 5 }, { "bass", 4 }, { "middle", 7 }, { "treble", 6 }, { "volume1", 7 }, { "volume2", 5 }, { "channel", 2 }, { "gate", -70 } } },
        { "SB-100 Full Up 47k",     { { "ampModel", 1 }, { "nfb", 1 }, { "presence", 7 }, { "bass", 5 }, { "middle", 10 }, { "treble", 8 }, { "volume1", 10 }, { "volume2", 10 }, { "channel", 2 }, { "gate", -64 } } },
    };
    return presets;
}

int PresetManager::getNumFactoryPresets() const { return (int) factory().size(); }

juce::File PresetManager::getUserPresetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("OpenTube Audio").getChildFile ("BF-50 Plexi").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

void PresetManager::refreshUserPresets()
{
    userFiles = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.bf50preset");
    userFiles.sort();
}

juce::StringArray PresetManager::getPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : factory())
        names.add (f.name);
    for (const auto& f : userFiles)
        names.add (f.getFileNameWithoutExtension());
    return names;
}

juce::String PresetManager::getCurrentName() const
{
    const auto names = getPresetNames();
    return juce::isPositiveAndBelow (current, names.size()) ? names[current] : juce::String();
}

void PresetManager::applyValues (const std::vector<std::pair<juce::String, float>>& values)
{
    for (const auto& [id, value] : values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PresetManager::loadPreset (int index)
{
    const int nf = getNumFactoryPresets();
    if (index < 0 || index >= nf + userFiles.size())
        return;

    current = index;

    if (index < nf)
    {
        std::vector<std::pair<juce::String, float>> v;
        // reset optional parameters to their defaults first
        for (auto* id : presetParams)
            if (auto* p = apvts.getParameter (id))
                v.emplace_back (id, p->convertFrom0to1 (p->getDefaultValue()));
        for (const auto& [id, value] : factory()[(size_t) index].values)
            v.emplace_back (id, value);
        applyValues (v);
        return;
    }

    if (auto xml = juce::XmlDocument::parse (userFiles[index - nf]))
    {
        std::vector<std::pair<juce::String, float>> v;
        for (auto* id : presetParams)
            if (xml->hasAttribute (id))
                v.emplace_back (id, (float) xml->getDoubleAttribute (id));
        applyValues (v);
    }
}

void PresetManager::next()
{
    const int total = getNumFactoryPresets() + userFiles.size();
    loadPreset ((current + 1) % total);
}

void PresetManager::previous()
{
    const int total = getNumFactoryPresets() + userFiles.size();
    loadPreset ((current + total - 1) % total);
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;

    juce::XmlElement xml ("BF50Preset");
    xml.setAttribute ("version", 1);
    for (auto* id : presetParams)
        if (auto* p = apvts.getParameter (id))
            xml.setAttribute (id, p->convertFrom0to1 (p->getValue()));

    const auto file = getUserPresetFolder().getChildFile (name + ".bf50preset");
    if (! xml.writeTo (file))
        return false;

    refreshUserPresets();
    current = getNumFactoryPresets() + userFiles.indexOf (file);
    return true;
}

bool PresetManager::deleteUserPreset (int index)
{
    const int nf = getNumFactoryPresets();
    if (index < nf || index >= nf + userFiles.size())
        return false;
    const bool ok = userFiles[index - nf].moveToTrash();
    refreshUserPresets();
    current = 0;
    return ok;
}

} // namespace bf50
