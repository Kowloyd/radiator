#pragma once
#include <JuceHeader.h>
#include "Params.h"
#include "Presets.h"
#include "MidiControl.h"
#include "DSP/RadiatorDSP.h"
#include "DSP/WetFilters.h"

//==============================================================================
class RadiatorProcessor : public juce::AudioProcessor,
                          private juce::Timer
{
public:
    RadiatorProcessor();
    ~RadiatorProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    // host programs = factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    //==============================================================================
    /** Parameters that can be MIDI-learned, fixed order (index = MIDI slot). */
    static const juce::StringArray& learnableIDs();
    int learnIndexOf (const juce::String& paramID) const { return learnableIDs().indexOf (paramID); }

    juce::AudioProcessorValueTreeState apvts;
    MidiControl midi;
    std::unique_ptr<PresetManager> presets;

    // GUI zoom (0.5 .. 1.5), remembered per project and globally for new instances
    std::atomic<float> zoom { 1.0f };
    void setZoom (float z);
    void saveGlobalSettings();

    void tapTempo();                       // message thread (TAP button)
    std::atomic<bool> resetMidiFeedback { false };

    // ---------- read-outs for the GUI (written by the audio thread)
    std::atomic<float> detectedHz { 0.0f }, carrierHz { 0.0f }, hostBpm { 120.0f };
    std::atomic<int>   currentStep { 0 };
    std::atomic<float> inputLevel { 0.0f }, outputLevel { 0.0f };

private:
    void timerCallback() override;
    void updateOversampling (int index);
    void handleMidi (const juce::MidiBuffer& in);
    void finishMidiOut();
    void setParamFromMidi (int index, float normalised);
    void processChunk (float* const* chans, int numCh, int n, double ppqStart, double bpm, bool playing, int offset);
    float getWithExpression (std::atomic<float>* raw, juce::RangedAudioParameter* p, std::atomic<float>* depth, float expr) const;
    static juce::File globalSettingsFile();
    void loadGlobalSettings();

    // ---- parameters (raw pointers to the atomic values)
    juce::AudioParameterBool* bypassParam = nullptr;
    std::atomic<float> *pFreq, *pRange, *pBlend, *pShift2x, *pTrack, *pMix, *pFeedback, *pFbTime, *pRate, *pSync,
                       *pSyncDiv, *pAmount, *pWave, *pEnvTrig, *pEnvSens, *pNumSteps, *pStereo, *pInGain, *pOutGain,
                       *pOversample, *pMidiCarrier, *pGlide, *pMidiThru, *pPitchToMidi, *pTune, *pExpr,
                       *pExFreq, *pExBlend, *pExTrack, *pExMix, *pExRate, *pExAmount, *pExFeedback, *pBypass,
                       *pStereoMode, *pLoCut, *pHiCut;
    std::array<std::atomic<float>*, 8> pSteps {};
    juce::RangedAudioParameter *rpFreq, *rpBlend, *rpTrack, *rpMix, *rpRate, *rpAmount, *rpFeedback;

    // ---- DSP
    rad::ShiftEngine engine;
    rad::ModEngine mod;
    rad::PitchDetector pitch;
    rad::EnvFollower envFollow;
    rad::WetFilters wetFilters;
    rad::ControlBlock ctrl;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;
    int osIndex = -1, osPending = -1;
    juce::AudioBuffer<float> dryBuffer, origBuffer, scratch;
    std::vector<float> monoAmount;
    std::vector<float> dryDelay[2], origDelay[2];
    int dryDelayW = 0, dryDelayLen = 1, latency = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smFreq;
    juce::SmoothedValue<float> smBlend, smMix, smFeedback, smFbTime, smInGain, smOutGain, smAmount, smStereo,
                               smBypass, smTrack, smMono, smOsGain;

    double sampleRate = 48000.0;
    int maxBlock = 512;
    float trackedHzSmoothed = 261.63f;
    double lnHzA = 0.0, lnHzB = 0.0, gAs = 1.0, gBs = 0.0, hzSmoothK = 0.01, gainSmoothK = 0.005;
    bool hzInit = false;

    // ---- MIDI carrier
    std::array<int, 128> heldNotes {};
    int numHeld = 0;
    double midiTargetNote = 60.0, midiCurrentNote = 60.0, pitchBendSemis = 0.0;
    bool midiNoteEverReceived = false;
    int pitchOutNote = -1;

    // ---- MIDI learn / out
    std::array<juce::RangedAudioParameter*, MidiControl::maxParams> learnParams {};
    std::array<bool, MidiControl::maxParams> movedByMidi {};
    juce::MidiBuffer midiOut;
    std::atomic<int> pendingProgram { -1 };
    int lastProgramSent = -1;
    std::atomic<float> pendingTuneHz { 0.0f };
    juce::Array<double> tapTimes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RadiatorProcessor)
};
