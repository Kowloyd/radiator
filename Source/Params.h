#pragma once
#include <JuceHeader.h>

namespace ID
{
    #define RAD_PID(name, str) inline const juce::String name { str };
    RAD_PID (bypass,      "bypass")
    RAD_PID (freq,        "freq")
    RAD_PID (range,       "range")
    RAD_PID (blend,       "blend")
    RAD_PID (shift2x,     "shift2x")
    RAD_PID (track,       "track")
    RAD_PID (mix,         "mix")
    RAD_PID (feedback,    "feedback")
    RAD_PID (fbTime,      "fbTime")
    RAD_PID (rate,        "rate")
    RAD_PID (sync,        "sync")
    RAD_PID (syncDiv,     "syncDiv")
    RAD_PID (amount,      "amount")
    RAD_PID (wave,        "wave")
    RAD_PID (envTrig,     "envTrig")
    RAD_PID (envSens,     "envSens")
    RAD_PID (numSteps,    "numSteps")
    RAD_PID (stereo,      "stereo")
    RAD_PID (inGain,      "inGain")
    RAD_PID (outGain,     "outGain")
    RAD_PID (oversample,  "oversample")
    RAD_PID (midiCarrier, "midiCarrier")
    RAD_PID (glide,       "glide")
    RAD_PID (midiThru,    "midiThru")
    RAD_PID (pitchToMidi, "pitchToMidi")
    RAD_PID (tune,        "tune")
    RAD_PID (expr,        "expr")
    RAD_PID (exFreq,      "exFreq")
    RAD_PID (exBlend,     "exBlend")
    RAD_PID (exTrack,     "exTrack")
    RAD_PID (exMix,       "exMix")
    RAD_PID (exRate,      "exRate")
    RAD_PID (exAmount,    "exAmount")
    RAD_PID (exFeedback,  "exFeedback")
    RAD_PID (stereoMode,  "stereoMode")
    RAD_PID (loCut,       "loCut")
    RAD_PID (hiCut,       "hiCut")
    #undef RAD_PID

    inline juce::String step (int i) { return "step" + juce::String (i + 1); }
}

namespace Choices
{
    inline const juce::StringArray range   { "LOW", "HIGH", "QUANT" };
    inline const juce::StringArray shift2x { "LOWER", "OFF", "UPPER" };
    inline const juce::StringArray wave    { "TRIANGLE", "SQUARE", "RANDOM", "SMART RND", "STEP", "X-MOD +", "X-MOD -", "ENVELOPE" };
    inline const juce::StringArray syncDiv { "4/1", "2/1", "1/1", "1/2", "1/2.", "1/2T", "1/4", "1/4.", "1/4T",
                                             "1/8", "1/8.", "1/8T", "1/16", "1/16.", "1/16T", "1/32" };
    inline const double syncBeats[]        { 16.0, 8.0, 4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
                                             0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125 };
    inline const juce::StringArray oversample { "OFF (0 lat.)", "2x", "4x" };
}

inline juce::String formatHz (float hz)
{
    if (hz >= 1000.0f) return juce::String (hz / 1000.0f, 2) + " kHz";
    if (hz >= 100.0f)  return juce::String (juce::roundToInt (hz)) + " Hz";   // String (x, 0) would mean "all decimals"
    if (hz >= 10.0f)   return juce::String (hz, 1) + " Hz";
    return juce::String (hz, 2) + " Hz";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using APF = AudioParameterFloat;
    using APC = AudioParameterChoice;
    using APB = AudioParameterBool;
    using Attr = AudioParameterFloatAttributes;

    AudioProcessorValueTreeState::ParameterLayout layout;
    auto pid = [] (const String& s) { return ParameterID { s, 1 }; };

    auto pct = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    auto pctB = [] (float v, int) { auto r = roundToInt (v); return (r > 0 ? "+" : "") + String (r) + " %"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };
    auto ms  = [] (float v, int) { return v < 0.05f ? String ("1 smp") : String (v, v < 10.0f ? 1 : 0) + " ms"; };
    auto hzS = [] (float v, int) { return formatHz (v); };

    NormalisableRange<float> freqR (0.65f, 4000.0f);
    freqR.setSkewForCentre (120.0f);
    NormalisableRange<float> rateR (0.1f, 55.0f);
    rateR.setSkewForCentre (3.0f);
    NormalisableRange<float> fbTimeR (0.0f, 250.0f);
    fbTimeR.setSkewForCentre (25.0f);
    NormalisableRange<float> glideR (0.0f, 2000.0f);
    glideR.setSkewForCentre (150.0f);

    layout.add (std::make_unique<APB> (pid (ID::bypass), "Bypass", false));

    // ---------------- carrier / main
    layout.add (std::make_unique<APF> (pid (ID::freq), "Frequency", freqR, 440.0f, Attr().withStringFromValueFunction (hzS).withLabel ("Hz")));
    layout.add (std::make_unique<APC> (pid (ID::range), "Range", Choices::range, 1));
    layout.add (std::make_unique<APF> (pid (ID::blend), "Ring Mod / Freq Shift", NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int)
                                       {
                                           const int r = roundToInt (v);
                                           if (r == 0) return String ("RING");
                                           return (r < 0 ? String ("DOWN ") : String ("UP ")) + String (std::abs (r)) + "%";
                                       })));
    layout.add (std::make_unique<APC> (pid (ID::shift2x), "Shift 2X", Choices::shift2x, 1));
    layout.add (std::make_unique<APF> (pid (ID::track), "Track", NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (pctB)));
    layout.add (std::make_unique<APF> (pid (ID::mix), "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<APF> (pid (ID::feedback), "Feedback", NormalisableRange<float> (0.0f, 95.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<APF> (pid (ID::fbTime), "Feedback Time", fbTimeR, 0.0f, Attr().withStringFromValueFunction (ms)));
    layout.add (std::make_unique<APF> (pid (ID::stereo), "Stereo Phase", NormalisableRange<float> (0.0f, 180.0f, 0.1f), 0.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + juce::String (CharPointer_UTF8 ("\xc2\xb0")); })));

    // ---------------- modulation
    layout.add (std::make_unique<APF> (pid (ID::rate), "Mod Rate", rateR, 1.0f, Attr().withStringFromValueFunction (hzS)));
    layout.add (std::make_unique<APB> (pid (ID::sync), "Tempo Sync", false));
    layout.add (std::make_unique<APC> (pid (ID::syncDiv), "Sync Division", Choices::syncDiv, 6));
    layout.add (std::make_unique<APF> (pid (ID::amount), "Mod Amount", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<APC> (pid (ID::wave), "Mod Wave", Choices::wave, 0));
    layout.add (std::make_unique<APB> (pid (ID::envTrig), "Envelope Trigger", false));
    layout.add (std::make_unique<APF> (pid (ID::envSens), "Envelope Sensitivity", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterInt> (pid (ID::numSteps), "Steps", 1, 8, 8));
    for (int i = 0; i < 8; ++i)
    {
        static const float defaults[8] = { 0.0f, 50.0f, 25.0f, 100.0f, -25.0f, 50.0f, -50.0f, 75.0f };
        layout.add (std::make_unique<APF> (pid (ID::step (i)), "Step " + String (i + 1), NormalisableRange<float> (-100.0f, 100.0f, 0.1f),
                                           defaults[i], Attr().withStringFromValueFunction (pctB)));
    }

    // ---------------- I/O & quality
    layout.add (std::make_unique<APF> (pid (ID::inGain), "Input Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (db)));
    layout.add (std::make_unique<APF> (pid (ID::outGain), "Output Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (db)));
    layout.add (std::make_unique<APC> (pid (ID::oversample), "Oversampling", Choices::oversample, 1));

    // ---------------- MIDI
    layout.add (std::make_unique<APB> (pid (ID::midiCarrier), "MIDI Carrier", false));
    layout.add (std::make_unique<APF> (pid (ID::glide), "Glide", glideR, 40.0f, Attr().withStringFromValueFunction (ms)));
    layout.add (std::make_unique<APB> (pid (ID::midiThru), "MIDI Thru", true));
    layout.add (std::make_unique<APB> (pid (ID::pitchToMidi), "Pitch to MIDI Out", false));
    layout.add (std::make_unique<APB> (pid (ID::tune), "Push To Tune", false));

    // ---------------- expression
    layout.add (std::make_unique<APF> (pid (ID::expr), "Expression", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (pct)));
    for (auto* idp : { &ID::exFreq, &ID::exBlend, &ID::exTrack, &ID::exMix, &ID::exRate, &ID::exAmount, &ID::exFeedback })
        layout.add (std::make_unique<APF> (pid (*idp), "Exp > " + idp->substring (2), NormalisableRange<float> (-100.0f, 100.0f, 0.1f),
                                           0.0f, Attr().withStringFromValueFunction (pctB)));

    // ---------------- v2: routing and wet filters
    layout.add (std::make_unique<APB> (ParameterID { ID::stereoMode, 2 }, "Mono / Stereo", true,
                                       AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("STEREO") : String ("MONO"); })));
    NormalisableRange<float> loR (20.0f, 1000.0f);
    loR.setSkewForCentre (150.0f);
    NormalisableRange<float> hiR (1000.0f, 20000.0f);
    hiR.setSkewForCentre (5000.0f);
    layout.add (std::make_unique<APF> (ParameterID { ID::loCut, 2 }, "Lo Cut", loR, 20.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
    layout.add (std::make_unique<APF> (ParameterID { ID::hiCut, 2 }, "Hi Cut", hiR, 20000.0f,
                                       Attr().withStringFromValueFunction ([] (float v, int)
                                       { return v >= 19950.0f ? String ("OFF") : (v < 10000.0f ? String (v / 1000.0f, 1) : String (roundToInt (v / 1000.0f))) + " kHz"; })));
    return layout;
}
