#include "Presets.h"

using namespace juce;

namespace { constexpr const char* fileExtension = ".radpreset"; }

//==============================================================================
// wave:   0 TRI 1 SQR 2 RND 3 SMART 4 STEP 5 X-MOD+ 6 X-MOD- 7 ENV
// range:  0 LOW 1 HIGH 2 QUANT      shift2x: 0 LOWER 1 OFF 2 UPPER
// syncDiv: 2 = 1/1, 3 = 1/2, 6 = 1/4, 9 = 1/8, 11 = 1/8T, 12 = 1/16
const std::vector<PresetManager::FactoryPreset>& PresetManager::factory()
{
    static const std::vector<FactoryPreset> presets
    {
        // ------------------------------------------------ CLASSIC (the pedal's signature sounds)
        { "Classic Ring",        "Classic", { { ID::freq, 440.0f }, { ID::blend, 0.0f }, { ID::mix, 100.0f } } },
        { "Quantized Bells",     "Classic", { { ID::range, 2.0f }, { ID::freq, 523.25f }, { ID::track, 100.0f }, { ID::mix, 70.0f } } },
        { "Soft Tremolo",        "Classic", { { ID::range, 0.0f }, { ID::freq, 450.0f }, { ID::blend, 0.0f }, { ID::mix, 50.0f } } },
        { "Bubbly Phaser",       "Classic", { { ID::range, 0.0f }, { ID::freq, 25.0f }, { ID::blend, 100.0f }, { ID::mix, 50.0f } } },
        { "Shift Up",            "Classic", { { ID::freq, 180.0f }, { ID::blend, 100.0f }, { ID::mix, 80.0f } } },
        { "Shift Down",          "Classic", { { ID::freq, 150.0f }, { ID::blend, -100.0f }, { ID::mix, 80.0f } } },
        { "Upper 2X Ratio",      "Classic", { { ID::shift2x, 2.0f }, { ID::freq, 300.0f }, { ID::blend, 0.0f }, { ID::mix, 85.0f } } },
        { "Tracking Octave",     "Classic", { { ID::track, 100.0f }, { ID::freq, 261.63f }, { ID::blend, 100.0f }, { ID::mix, 60.0f } } },
        { "Inverse Track",       "Classic", { { ID::track, -100.0f }, { ID::freq, 300.0f }, { ID::blend, 0.0f }, { ID::mix, 80.0f } } },
        { "Step Sequence",       "Classic", { { ID::wave, 4.0f }, { ID::sync, 1.0f }, { ID::syncDiv, 12.0f }, { ID::amount, 60.0f }, { ID::range, 2.0f },
                                              { ID::freq, 330.0f }, { ID::mix, 80.0f } } },
        { "X-Mod Glissando",     "Classic", { { ID::wave, 5.0f }, { ID::rate, 0.15f }, { ID::amount, 60.0f }, { ID::blend, 50.0f }, { ID::mix, 70.0f } } },
        { "Envelope Sweep",      "Classic", { { ID::wave, 7.0f }, { ID::amount, 55.0f }, { ID::freq, 120.0f }, { ID::blend, 60.0f }, { ID::mix, 80.0f } } },
        { "Triggered Ramp",      "Classic", { { ID::wave, 0.0f }, { ID::envTrig, 1.0f }, { ID::rate, 1.5f }, { ID::amount, 70.0f }, { ID::freq, 200.0f },
                                              { ID::mix, 75.0f } } },
        { "MIDI Keys Carrier",   "Classic", { { ID::midiCarrier, 1.0f }, { ID::glide, 60.0f }, { ID::blend, 0.0f }, { ID::mix, 90.0f } } },

        // ------------------------------------------------ RADIATOR originals
        { "Dalek Command",       "Radiator", { { ID::freq, 30.0f }, { ID::blend, 0.0f }, { ID::mix, 100.0f }, { ID::outGain, 2.0f } } },
        { "Spiral Staircase",    "Radiator", { { ID::freq, 12.0f }, { ID::blend, 100.0f }, { ID::feedback, 75.0f }, { ID::fbTime, 140.0f },
                                               { ID::mix, 55.0f } } },
        { "Barberpole Echo",     "Radiator", { { ID::freq, 9.0f }, { ID::blend, -100.0f }, { ID::feedback, 70.0f }, { ID::fbTime, 220.0f },
                                               { ID::mix, 50.0f }, { ID::stereo, 45.0f } } },
        { "Endless Descent",     "Radiator", { { ID::wave, 6.0f }, { ID::rate, 0.12f }, { ID::amount, 65.0f }, { ID::blend, -60.0f },
                                               { ID::stereo, 90.0f }, { ID::mix, 70.0f } } },
        { "Smart Robot",         "Radiator", { { ID::wave, 3.0f }, { ID::sync, 1.0f }, { ID::syncDiv, 9.0f }, { ID::amount, 100.0f }, { ID::range, 2.0f },
                                               { ID::freq, 220.0f }, { ID::mix, 80.0f } } },
        { "Sample & Hold SciFi", "Radiator", { { ID::wave, 2.0f }, { ID::rate, 9.0f }, { ID::amount, 70.0f }, { ID::freq, 600.0f },
                                               { ID::blend, 30.0f }, { ID::mix, 85.0f } } },
        { "Stereo Swirl",        "Radiator", { { ID::range, 0.0f }, { ID::freq, 60.0f }, { ID::blend, 100.0f }, { ID::stereo, 180.0f },
                                               { ID::mix, 50.0f } } },
        { "Square Chopper",      "Radiator", { { ID::wave, 1.0f }, { ID::sync, 1.0f }, { ID::syncDiv, 9.0f }, { ID::amount, 45.0f },
                                               { ID::freq, 250.0f }, { ID::mix, 80.0f } } },
        { "Metallic Bass",       "Radiator", { { ID::range, 2.0f }, { ID::freq, 55.0f }, { ID::track, 50.0f }, { ID::blend, -30.0f },
                                               { ID::mix, 65.0f } } },
        { "Radiator Heat",       "Radiator", { { ID::freq, 95.0f }, { ID::blend, 35.0f }, { ID::feedback, 45.0f }, { ID::fbTime, 8.0f },
                                               { ID::wave, 0.0f }, { ID::rate, 0.3f }, { ID::amount, 25.0f }, { ID::stereo, 60.0f },
                                               { ID::mix, 70.0f } } },
    };
    return presets;
}

bool PresetManager::isPresetParameter (const String& id)
{
    return ! (id == ID::bypass || id == ID::oversample || id == ID::midiThru || id == ID::pitchToMidi
              || id == ID::tune || id == ID::expr || id == ID::stereoMode);
}

//==============================================================================
PresetManager::PresetManager (AudioProcessorValueTreeState& s) : state (s)
{
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (isPresetParameter (rp->paramID))
                presetIDs.add (rp->paramID);

    for (auto& id : presetIDs)
        state.addParameterListener (id, this);

    currentName = factoryName (0);
    migrateLegacyFolder();
    refresh();
}

PresetManager::~PresetManager()
{
    for (auto& id : presetIDs)
        state.removeParameterListener (id, this);
}

void PresetManager::parameterChanged (const String&, float)
{
    if (! loading.load()) dirty = true;
}

File PresetManager::getUserFolder()
{
    auto dir = File::getSpecialLocation (File::userDocumentsDirectory)
                   .getChildFile ("fiftyONE3").getChildFile ("RADIATOR").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

/** v1 stored user presets in Documents/RADIATOR/Presets - copy them over once. */
void PresetManager::migrateLegacyFolder()
{
    const auto legacy = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("RADIATOR").getChildFile ("Presets");
    if (! legacy.isDirectory()) return;
    const auto dest = getUserFolder();
    for (auto& f : legacy.findChildFiles (File::findFiles, false, String ("*") + fileExtension))
        if (! dest.getChildFile (f.getFileName()).existsAsFile())
            f.copyFileTo (dest.getChildFile (f.getFileName()));
}

void PresetManager::refresh()
{
    const auto keepName = isUser (current) ? getName (current) : String();
    userFiles = getUserFolder().findChildFiles (File::findFiles, false, String ("*") + fileExtension);
    std::sort (userFiles.begin(), userFiles.end(), [] (const File& a, const File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });

    if (keepName.isNotEmpty())
    {
        current = 0;
        for (int i = 0; i < userFiles.size(); ++i)
            if (userFiles[i].getFileNameWithoutExtension() == keepName)
                current = numFactory() + i;
    }
}

String PresetManager::getName (int index) const
{
    if (index < numFactory()) return factoryName (index);
    if (isUser (index)) return userFiles[index - numFactory()].getFileNameWithoutExtension();
    return {};
}

bool PresetManager::userPresetExists (const String& name) const
{
    return getUserFolder().getChildFile (File::createLegalFileName (name.trim()) + fileExtension).existsAsFile();
}

bool PresetManager::stepInBank (bool userBank, int direction)
{
    const int first = userBank ? numFactory() : 0;
    const int count = userBank ? numUser() : numFactory();
    if (count <= 0) return false;
    const bool inBank = userBank ? isUser (current) : current < numFactory();
    const int pos = inBank ? current - first : (direction > 0 ? -1 : 0);
    load (first + ((pos + direction) % count + count) % count);
    return true;
}

/** each parameter is set exactly once (no detour through the defaults) */
void PresetManager::applyValues (const std::map<String, float>& values)
{
    loading = true;
    for (auto& [id, v] : values)
        if (auto* p = state.getParameter (id))
        {
            const float norm = p->convertTo0to1 (v);
            if (std::abs (p->getValue() - norm) > 1.0e-7f)
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (norm);
                p->endChangeGesture();
            }
        }
    loading = false;
}

void PresetManager::load (int index)
{
    if (! isPositiveAndBelow (index, numTotal())) return;

    // start from the defaults so every stored parameter is defined, then overlay the preset
    std::map<String, float> v;
    for (auto& id : presetIDs)
        if (auto* p = state.getParameter (id))
            v[id] = p->convertFrom0to1 (p->getDefaultValue());

    if (index < numFactory())
    {
        for (auto& [id, val] : factory()[(size_t) index].values)
            if (presetIDs.contains (id)) v[id] = val;
    }
    else
    {
        auto xml = parseXML (userFiles[index - numFactory()]);
        if (xml == nullptr || ! xml->hasTagName ("RADIATORPRESET")) return;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (presetIDs.contains (e->getStringAttribute ("id")))
                v[e->getStringAttribute ("id")] = (float) e->getDoubleAttribute ("value");
    }

    applyValues (v);
    current = index;
    currentName = getName (index);
    dirty = false;
    programChangedTo = index;
    if (onChange) onChange();
}

bool PresetManager::saveUser (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;

    XmlElement xml ("RADIATORPRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("version", 2);
    for (auto& id : presetIDs)
        if (auto* p = state.getParameter (id))
        {
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", id);
            e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
        }

    const auto file = getUserFolder().getChildFile (name + fileExtension);
    if (! xml.writeTo (file)) return false;

    refresh();
    for (int i = 0; i < userFiles.size(); ++i)
        if (userFiles[i] == file) current = numFactory() + i;
    currentName = name;
    dirty = false;
    ++savedCounter;
    if (onChange) onChange();
    return true;
}

bool PresetManager::deleteUser (int index)
{
    if (! isUser (index)) return false;
    if (! userFiles[index - numFactory()].deleteFile()) return false;
    refresh();
    if (index == current) { current = 0; currentName = factoryName (0); dirty = true; }
    else if (index < current) --current;
    if (onChange) onChange();
    return true;
}

bool PresetManager::renameUser (int index, const String& rawName)
{
    if (! isUser (index)) return false;
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    const auto src = userFiles[index - numFactory()];
    const auto dst = getUserFolder().getChildFile (name + fileExtension);
    if (dst.existsAsFile() && dst != src) return false;

    // the stored name follows the file name
    if (auto xml = parseXML (src))
    {
        xml->setAttribute ("name", name);
        xml->writeTo (src);
    }
    if (! src.moveFileTo (dst)) return false;

    const bool wasCurrent = (index == current);
    refresh();
    if (wasCurrent)
        for (int i = 0; i < userFiles.size(); ++i)
            if (userFiles[i] == dst) { current = numFactory() + i; currentName = name; }
    if (onChange) onChange();
    return true;
}

void PresetManager::restore (int index, const String& name, bool wasDirty)
{
    refresh();
    if (name.isNotEmpty())
    {
        current = -1;
        for (int i = 0; i < numTotal(); ++i)
            if (getName (i) == name && (i < numFactory()) == (index < numFactory())) { current = i; break; }
        if (current < 0) current = isPositiveAndBelow (index, numFactory()) ? index : 0;
        currentName = name;
    }
    dirty = wasDirty;
    if (onChange) onChange();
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
    std::map<String, float> values;
    for (auto& [id, val] : v) values[id] = val;
    applyValues (values);
    currentName = "Random";
    dirty = true;
    if (onChange) onChange();
}
