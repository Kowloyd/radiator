#pragma once
#include <JuceHeader.h>
#include "Params.h"
#include "PresetManager.h"
#include "DSP/RadiatorDSP.h"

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
    bool supportsDoublePrecisionProcessing() const override { return false; }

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
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    // ---------- MIDI learn (lock free; index = parameter index)
    int getParamIndex (const juce::String& paramID) const;
    void startMidiLearn (const juce::String& paramID);
    void cancelMidiLearn() { learnIndex.store (-1); }
    void clearMidiMapping (const juce::String& paramID);
    void clearAllMidiMappings();
    int  getMidiCC (const juce::String& paramID) const;
    juce::String getLearningParamID() const;

    // ---------- tap tempo (called from GUI)
    void tapTempo();

    // ---------- UI state
    std::atomic<float> uiScale { 1.0f };

    // ---------- meters / info for the GUI (written by audio thread)
    std::atomic<float> detectedHz { 0.0f }, carrierHz { 0.0f }, hostBpm { 120.0f };
    std::atomic<int>   currentStep { 0 };
    std::atomic<float> modValue { 0.0f }, inputLevel { 0.0f }, outputLevel { 0.0f };
    std::atomic<int>   lastMidiNote { -1 };
    std::atomic<int>   lastCCnumber { -1 }, lastCCvalue { 0 };

    static constexpr int maxParams = 128;

private:
    void timerCallback() override;
    void updateOversampling (int index);
    void handleMidiInput (const juce::MidiBuffer& in, juce::MidiBuffer& out);
    void processChunk (float* const* chans, int numCh, int n, double ppqStart, double bpm, bool playing, juce::MidiBuffer& midiOut, int offset);
    void sendMidiFeedback (juce::MidiBuffer& out);
    float getWithExpression (std::atomic<float>* raw, juce::RangedAudioParameter* p, std::atomic<float>* depth, float expr) const;

    // ---- parameters (raw pointers to the atomic values)
    juce::AudioParameterBool* bypassParam = nullptr;
    std::atomic<float> *pFreq, *pRange, *pBlend, *pShift2x, *pTrack, *pMix, *pFeedback, *pFbTime, *pRate, *pSync,
                       *pSyncDiv, *pAmount, *pWave, *pEnvTrig, *pEnvSens, *pNumSteps, *pStereo, *pInGain, *pOutGain,
                       *pOversample, *pMidiCarrier, *pGlide, *pMidiThru, *pPitchToMidi, *pTune, *pExpr,
                       *pExFreq, *pExBlend, *pExTrack, *pExMix, *pExRate, *pExAmount, *pExFeedback, *pBypass;
    std::array<std::atomic<float>*, 8> pSteps {};
    juce::RangedAudioParameter *rpFreq, *rpBlend, *rpTrack, *rpMix, *rpRate, *rpAmount, *rpFeedback;

    // ---- DSP
    rad::ShiftEngine engine;
    rad::ModEngine mod;
    rad::PitchDetector pitch;
    rad::EnvFollower envFollow;
    rad::ControlBlock ctrl;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;
    int osIndex = -1;
    juce::AudioBuffer<float> dryBuffer;
    std::vector<float> dryDelay[2];
    int dryDelayW = 0, dryDelayLen = 1, latency = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smFreq;
    juce::SmoothedValue<float> smBlend, smMix, smFeedback, smFbTime, smInGain, smOutGain, smAmount, smStereo, smBypass, smTrack;

    double sampleRate = 48000.0;
    int maxBlock = 512;
    float trackedHzSmoothed = 261.63f;

    // ---- MIDI carrier
    std::vector<int> heldNotes;
    double midiTargetNote = 60.0, midiCurrentNote = 60.0;
    double pitchBendSemis = 0.0;
    bool midiNoteEverReceived = false;
    int pitchOutNote = -1;

    // ---- MIDI learn
    std::array<std::atomic<int>, maxParams> paramCC;
    std::array<int, maxParams> lastSentCC {};
    std::atomic<int> learnIndex { -1 };
    juce::Array<juce::RangedAudioParameter*> paramList;

    // ---- program change / tune requests (handled on message thread)
    std::atomic<int> pendingProgram { -1 };
    std::atomic<float> pendingTuneHz { 0.0f };

    // ---- tap tempo
    juce::Array<double> tapTimes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RadiatorProcessor)
};
