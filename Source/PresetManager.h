#pragma once
#include <JuceHeader.h>
#include "Params.h"

/** Factory presets (in code) + user presets (XML files on disk).
    All methods are message-thread only. */
class PresetManager
{
public:
    struct FactoryPreset
    {
        juce::String name, category;
        std::vector<std::pair<juce::String, float>> values;   // real (denormalised) values
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState& s);

    static juce::File getUserPresetFolder();
    static const std::vector<FactoryPreset>& getFactoryPresets();

    void rescanUserPresets();
    juce::StringArray getAllPresetNames() const;          // factory + user (combined index)
    int getNumFactory() const { return (int) getFactoryPresets().size(); }
    int getNumTotal() const   { return getNumFactory() + userFiles.size(); }
    bool isUserIndex (int i) const { return i >= getNumFactory(); }

    void loadPreset (int combinedIndex);
    bool saveUserPreset (const juce::String& name);       // overwrites same name
    bool deleteUserPreset (int combinedIndex);

    int getCurrentIndex() const { return currentIndex; }
    juce::String getCurrentName() const { return currentName; }
    void setCurrentNameFromState (const juce::String& n, int idx) { currentName = n; currentIndex = idx; }

    /** parameters which presets never touch (performance / setup controls) */
    static bool isExcludedFromPresets (const juce::String& paramID);

    /** randomise every pedal function */
    void randomise();

private:
    void applyValues (const std::vector<std::pair<juce::String, float>>& values);
    void setParam (const juce::String& id, float realValue);

    juce::AudioProcessorValueTreeState& state;
    juce::Array<juce::File> userFiles;
    int currentIndex = 0;
    juce::String currentName { "Init" };
    juce::Random random;
};
