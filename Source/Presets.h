#pragma once
#include <JuceHeader.h>
#include "Params.h"

/**
    RADIATOR preset manager.

    One combined list: indices 0..numFactory-1 are the factory presets (built in,
    read-only), the rest are user presets sorted by name. User presets live in
        Documents/fiftyONE3/RADIATOR/Presets   (files: <name>.radpreset, XML)
    so they are easy to back up and share. All methods run on the message thread;
    the parameter listener only touches atomics, because MIDI-driven parameter
    changes can arrive on the audio thread.
*/
class PresetManager : private juce::AudioProcessorValueTreeState::Listener
{
public:
    struct FactoryPreset
    {
        const char* name;
        const char* category;
        std::vector<std::pair<juce::String, float>> values;   // real (denormalised) values
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState&);
    ~PresetManager() override;

    static const std::vector<FactoryPreset>& factory();
    static int numFactory()                 { return (int) factory().size(); }
    static juce::String factoryName (int i) { return juce::isPositiveAndBelow (i, numFactory()) ? juce::String (factory()[(size_t) i].name) : juce::String(); }

    /** parameters a preset stores (everything except routing / performance switches) */
    static bool isPresetParameter (const juce::String& paramID);

    int  numTotal() const                   { return numFactory() + userFiles.size(); }
    int  numUser() const                    { return userFiles.size(); }
    bool isUser (int index) const           { return index >= numFactory() && index < numTotal(); }
    juce::String getName (int index) const;

    void load (int index);
    bool stepInBank (bool userBank, int direction);

    bool saveUser (const juce::String& name);          // overwrites a user preset of the same name
    bool deleteUser (int index);
    bool renameUser (int index, const juce::String& newName);
    bool userPresetExists (const juce::String& name) const;

    /** RANDOM: new values for every pedal function (I/O, MIDI and expression setup are kept) */
    void randomise();

    void refresh();
    static juce::File getUserFolder();

    int  getCurrent() const                 { return current; }
    juce::String getCurrentName() const     { return currentName; }
    bool isDirty() const                    { return dirty.load(); }
    void restore (int index, const juce::String& name, bool wasDirty);

    std::atomic<int> programChangedTo { -1 };   // for MIDI Program Change out
    std::atomic<int> savedCounter { 0 };        // GUI flashes "SAVED"
    std::function<void()> onChange;

private:
    void parameterChanged (const juce::String&, float) override;
    void applyValues (const std::map<juce::String, float>& values);
    void migrateLegacyFolder();

    juce::AudioProcessorValueTreeState& state;
    juce::StringArray presetIDs;
    juce::Array<juce::File> userFiles;
    int current = 0;
    juce::String currentName;
    std::atomic<bool> dirty { false }, loading { false };
    juce::Random random;
};
