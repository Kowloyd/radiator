#include "PresetManager.h"

using namespace juce;

//==============================================================================
// wave:   0 TRI 1 SQR 2 RND 3 SMART 4 STEP 5 X-MOD+ 6 X-MOD- 7 ENV
// range:  0 LOW 1 HIGH 2 QUANT      shift2x: 0 LOWER 1 OFF 2 UPPER
// syncDiv: 2 = 1/1, 3 = 1/2, 6 = 1/4, 9 = 1/8, 11 = 1/8T, 12 = 1/16
const std::vector<PresetManager::FactoryPreset>& PresetManager::getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets
    {
        // ------------------------------------------------ CLASSIC (the pedal's signature sounds)
        { "Classic Ring",        "Classic", { { ID::freq, 440.0f }, { ID::blend, 0.0f }, { ID::mix, 100.0f } } },
        { "Quantized Bells",     "Classic", { { ID::range, 2 }, { ID::freq, 523.25f }, { ID::track, 100.0f }, { ID::mix, 70.0f } } },
        { "Soft Tremolo",        "Classic", { { ID::range, 0 }, { ID::freq, 450.0f }, { ID::blend, 0.0f }, { ID::mix, 50.0f } } },
        { "Bubbly Phaser",       "Classic", { { ID::range, 0 }, { ID::freq, 25.0f }, { ID::blend, 100.0f }, { ID::mix, 50.0f } } },
        { "Shift Up",            "Classic", { { ID::freq, 180.0f }, { ID::blend, 100.0f }, { ID::mix, 80.0f } } },
        { "Shift Down",          "Classic", { { ID::freq, 150.0f }, { ID::blend, -100.0f }, { ID::mix, 80.0f } } },
        { "Upper 2X Ratio",      "Classic", { { ID::shift2x, 2 }, { ID::freq, 300.0f }, { ID::blend, 0.0f }, { ID::mix, 85.0f } } },
        { "Tracking Octave",     "Classic", { { ID::track, 100.0f }, { ID::freq, 261.63f }, { ID::blend, 100.0f }, { ID::mix, 60.0f } } },
        { "Inverse Track",       "Classic", { { ID::track, -100.0f }, { ID::freq, 300.0f }, { ID::blend, 0.0f }, { ID::mix, 80.0f } } },
        { "Step Sequence",       "Classic", { { ID::wave, 4 }, { ID::sync, 1 }, { ID::syncDiv, 12 }, { ID::amount, 60.0f }, { ID::range, 2 },
                                              { ID::freq, 330.0f }, { ID::mix, 80.0f } } },
        { "X-Mod Glissando",     "Classic", { { ID::wave, 5 }, { ID::rate, 0.15f }, { ID::amount, 60.0f }, { ID::blend, 50.0f }, { ID::mix, 70.0f } } },
        { "Envelope Sweep",      "Classic", { { ID::wave, 7 }, { ID::amount, 55.0f }, { ID::freq, 120.0f }, { ID::blend, 60.0f }, { ID::mix, 80.0f } } },
        { "Triggered Ramp",      "Classic", { { ID::wave, 0 }, { ID::envTrig, 1 }, { ID::rate, 1.5f }, { ID::amount, 70.0f }, { ID::freq, 200.0f },
                                              { ID::mix, 75.0f } } },
        { "MIDI Keys Carrier",   "Classic", { { ID::midiCarrier, 1 }, { ID::glide, 60.0f }, { ID::blend, 0.0f }, { ID::mix, 90.0f } } },

        // ------------------------------------------------ RADIATOR originals
        { "Dalek Command",       "Radiator", { { ID::freq, 30.0f }, { ID::blend, 0.0f }, { ID::mix, 100.0f }, { ID::outGain, 2.0f } } },
        { "Spiral Staircase",    "Radiator", { { ID::freq, 12.0f }, { ID::blend, 100.0f }, { ID::feedback, 75.0f }, { ID::fbTime, 140.0f },
                                               { ID::mix, 55.0f } } },
        { "Barberpole Echo",     "Radiator", { { ID::freq, 9.0f }, { ID::blend, -100.0f }, { ID::feedback, 70.0f }, { ID::fbTime, 220.0f },
                                               { ID::mix, 50.0f }, { ID::stereo, 45.0f } } },
        { "Endless Descent",     "Radiator", { { ID::wave, 6 }, { ID::rate, 0.12f }, { ID::amount, 65.0f }, { ID::blend, -60.0f },
                                               { ID::stereo, 90.0f }, { ID::mix, 70.0f } } },
        { "Smart Robot",         "Radiator", { { ID::wave, 3 }, { ID::sync, 1 }, { ID::syncDiv, 9 }, { ID::amount, 100.0f }, { ID::range, 2 },
                                               { ID::freq, 220.0f }, { ID::mix, 80.0f } } },
        { "Sample & Hold SciFi", "Radiator", { { ID::wave, 2 }, { ID::rate, 9.0f }, { ID::amount, 70.0f }, { ID::freq, 600.0f },
                                               { ID::blend, 30.0f }, { ID::mix, 85.0f } } },
        { "Stereo Swirl",        "Radiator", { { ID::range, 0 }, { ID::freq, 60.0f }, { ID::blend, 100.0f }, { ID::stereo, 180.0f },
                                               { ID::mix, 50.0f } } },
        { "Square Chopper",      "Radiator", { { ID::wave, 1 }, { ID::sync, 1 }, { ID::syncDiv, 9 }, { ID::amount, 45.0f },
                                               { ID::freq, 250.0f }, { ID::mix, 80.0f } } },
        { "Metallic Bass",       "Radiator", { { ID::range, 2 }, { ID::freq, 55.0f }, { ID::track, 50.0f }, { ID::blend, -30.0f },
                                               { ID::mix, 65.0f } } },
        { "Radiator Heat",       "Radiator", { { ID::freq, 95.0f }, { ID::blend, 35.0f }, { ID::feedback, 45.0f }, { ID::fbTime, 8.0f },
                                               { ID::wave, 0 }, { ID::rate, 0.3f }, { ID::amount, 25.0f }, { ID::stereo, 60.0f },
                                               { ID::mix, 70.0f } } },
    };
    return presets;
}

//==============================================================================
PresetManager::PresetManager (AudioProcessorValueTreeState& s) : state (s)
{
    getUserPresetFolder().createDirectory();
    rescanUserPresets();
}

File PresetManager::getUserPresetFolder()
{
    return File::getSpecialLocation (File::userDocumentsDirectory)
             .getChildFile ("RADIATOR").getChildFile ("Presets");
}

void PresetManager::rescanUserPresets()
{
    userFiles = getUserPresetFolder().findChildFiles (File::findFiles, false, "*.radpreset");
    std::sort (userFiles.begin(), userFiles.end(), [] (const File& a, const File& b)
               { return a.getFileNameWithoutExtension().compareIgnoreCase (b.getFileNameWithoutExtension()) < 0; });
}

StringArray PresetManager::getAllPresetNames() const
{
    StringArray names;
    for (auto& p : getFactoryPresets()) names.add (p.name);
    for (auto& f : userFiles) names.add (f.getFileNameWithoutExtension());
    return names;
}

bool PresetManager::isExcludedFromPresets (const String& id)
{
    return id == ID::bypass || id == ID::oversample || id == ID::midiThru
        || id == ID::pitchToMidi || id == ID::tune || id == ID::expr;
}

void PresetManager::setParam (const String& id, float realValue)
{
    if (auto* p = state.getParameter (id))
    {
        const float norm = p->convertTo0to1 (realValue);
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }
}

void PresetManager::applyValues (const std::vector<std::pair<String, float>>& values)
{
    // everything back to default first, so presets are fully deterministic
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (! isExcludedFromPresets (rp->paramID))
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->getDefaultValue());
                rp->endChangeGesture();
            }

    for (auto& [id, v] : values)
        if (! isExcludedFromPresets (id))
            setParam (id, v);
}

void PresetManager::loadPreset (int index)
{
    const auto& fac = getFactoryPresets();
    if (index < 0) return;

    if (index < (int) fac.size())
    {
        applyValues (fac[(size_t) index].values);
        currentIndex = index;
        currentName = fac[(size_t) index].name;
        return;
    }

    const int u = index - (int) fac.size();
    if (u >= userFiles.size()) return;

    if (auto xml = parseXML (userFiles[u]))
    {
        std::vector<std::pair<String, float>> values;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            values.emplace_back (e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
        applyValues (values);
        currentIndex = index;
        currentName = userFiles[u].getFileNameWithoutExtension();
    }
}

bool PresetManager::saveUserPreset (const String& rawName)
{
    auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    XmlElement root ("RADIATORPRESET");
    root.setAttribute ("name", name);
    root.setAttribute ("version", JucePlugin_VersionString);
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (! isExcludedFromPresets (rp->paramID))
            {
                auto* e = root.createNewChildElement ("PARAM");
                e->setAttribute ("id", rp->paramID);
                e->setAttribute ("value", rp->convertFrom0to1 (rp->getValue()));
            }

    auto folder = getUserPresetFolder();
    folder.createDirectory();
    auto file = folder.getChildFile (name + ".radpreset");
    if (! root.writeTo (file)) return false;

    rescanUserPresets();
    for (int i = 0; i < userFiles.size(); ++i)
        if (userFiles[i] == file) { currentIndex = getNumFactory() + i; break; }
    currentName = name;
    return true;
}

bool PresetManager::deleteUserPreset (int index)
{
    if (! isUserIndex (index)) return false;
    const int u = index - getNumFactory();
    if (u >= userFiles.size()) return false;
    const bool ok = userFiles[u].deleteFile();
    rescanUserPresets();
    currentIndex = 0;
    currentName = "Init";
    return ok;
}

//==============================================================================
void PresetManager::randomise()
{
    auto r = [this] { return random.nextFloat(); };
    auto pick = [this] (int n) { return random.nextInt (n); };

    std::vector<std::pair<String, float>> v;

    // carrier: mostly musical areas, sometimes extreme
    const int range = r() < 0.15f ? 0 : (r() < 0.55f ? 1 : 2);
    v.push_back ({ ID::range, (float) range });
    if (auto* fp = state.getParameter (ID::freq))
        v.push_back ({ ID::freq, fp->convertFrom0to1 (jlimit (0.0f, 1.0f, 0.15f + 0.75f * r())) });

    const float b = r();
    v.push_back ({ ID::blend, b < 0.3f ? 0.0f : (b < 0.55f ? (r() < 0.5f ? -100.0f : 100.0f) : (r() * 200.0f - 100.0f)) });
    v.push_back ({ ID::shift2x, (float) (r() < 0.6f ? 1 : pick (3)) });

    const float t = r();
    v.push_back ({ ID::track, t < 0.45f ? 0.0f : (t < 0.75f ? 100.0f : (r() * 200.0f - 100.0f)) });
    v.push_back ({ ID::mix, 35.0f + 65.0f * r() });

    const bool fb = r() < 0.35f;
    v.push_back ({ ID::feedback, fb ? 20.0f + 60.0f * r() : 0.0f });
    if (auto* p = state.getParameter (ID::fbTime))
        v.push_back ({ ID::fbTime, p->convertFrom0to1 (r()) });
    v.push_back ({ ID::stereo, r() < 0.5f ? 0.0f : 180.0f * r() });

    // modulation
    v.push_back ({ ID::wave, (float) pick (8) });
    v.push_back ({ ID::amount, r() < 0.25f ? 0.0f : 100.0f * r() });
    if (auto* p = state.getParameter (ID::rate))
        v.push_back ({ ID::rate, p->convertFrom0to1 (0.1f + 0.7f * r()) });
    v.push_back ({ ID::sync, r() < 0.4f ? 1.0f : 0.0f });
    v.push_back ({ ID::syncDiv, (float) (2 + pick (12)) });
    v.push_back ({ ID::envTrig, r() < 0.2f ? 1.0f : 0.0f });
    v.push_back ({ ID::envSens, 25.0f + 50.0f * r() });
    v.push_back ({ ID::numSteps, (float) (r() < 0.5f ? 8 : 2 + pick (7)) });
    for (int i = 0; i < 8; ++i)
        v.push_back ({ ID::step (i), std::round ((r() * 200.0f - 100.0f) / 12.5f) * 12.5f });

    // keep the user's I/O / MIDI / expression setup intact: only touch pedal functions
    for (auto& [id, val] : v)
        setParam (id, val);

    currentName = "Random";
    currentIndex = -1;
}
