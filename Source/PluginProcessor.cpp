#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
RadiatorProcessor::RadiatorProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RADIATOR", createParameterLayout()),
      presets (apvts)
{
    auto raw = [this] (const String& id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); return p; };

    bypassParam = dynamic_cast<AudioParameterBool*> (apvts.getParameter (ID::bypass));
    pBypass = raw (ID::bypass);       pFreq = raw (ID::freq);           pRange = raw (ID::range);
    pBlend = raw (ID::blend);         pShift2x = raw (ID::shift2x);     pTrack = raw (ID::track);
    pMix = raw (ID::mix);             pFeedback = raw (ID::feedback);   pFbTime = raw (ID::fbTime);
    pRate = raw (ID::rate);           pSync = raw (ID::sync);           pSyncDiv = raw (ID::syncDiv);
    pAmount = raw (ID::amount);       pWave = raw (ID::wave);           pEnvTrig = raw (ID::envTrig);
    pEnvSens = raw (ID::envSens);     pNumSteps = raw (ID::numSteps);   pStereo = raw (ID::stereo);
    pInGain = raw (ID::inGain);       pOutGain = raw (ID::outGain);     pOversample = raw (ID::oversample);
    pMidiCarrier = raw (ID::midiCarrier); pGlide = raw (ID::glide);     pMidiThru = raw (ID::midiThru);
    pPitchToMidi = raw (ID::pitchToMidi); pTune = raw (ID::tune);       pExpr = raw (ID::expr);
    pExFreq = raw (ID::exFreq);       pExBlend = raw (ID::exBlend);     pExTrack = raw (ID::exTrack);
    pExMix = raw (ID::exMix);         pExRate = raw (ID::exRate);       pExAmount = raw (ID::exAmount);
    pExFeedback = raw (ID::exFeedback);
    for (int i = 0; i < 8; ++i) pSteps[(size_t) i] = raw (ID::step (i));

    rpFreq = apvts.getParameter (ID::freq);       rpBlend = apvts.getParameter (ID::blend);
    rpTrack = apvts.getParameter (ID::track);     rpMix = apvts.getParameter (ID::mix);
    rpRate = apvts.getParameter (ID::rate);       rpAmount = apvts.getParameter (ID::amount);
    rpFeedback = apvts.getParameter (ID::feedback);

    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            paramList.add (rp);
    jassert (paramList.size() <= maxParams);

    for (auto& c : paramCC) c.store (-1);
    lastSentCC.fill (-1);
    heldNotes.reserve (128);

    startTimerHz (30);
}

RadiatorProcessor::~RadiatorProcessor() { stopTimer(); }

//==============================================================================
bool RadiatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (in  != AudioChannelSet::mono() && in  != AudioChannelSet::stereo()) return false;
    if (in == AudioChannelSet::stereo() && out == AudioChannelSet::mono()) return false;
    return true;
}

void RadiatorProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    maxBlock = jmax (32, samplesPerBlock);
    const int nCh = jlimit (1, 2, getTotalNumOutputChannels());

    oversamplers[0].reset();
    for (int i = 1; i < 3; ++i)
    {
        oversamplers[(size_t) i] = std::make_unique<dsp::Oversampling<float>> (
            (size_t) nCh, (size_t) i, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[(size_t) i]->initProcessing ((size_t) maxBlock);
    }

    engine.prepare (sr, 2);
    mod.prepare (sr);
    pitch.prepare (sr);
    envFollow.prepare (sr);
    ctrl.resize (maxBlock);

    dryDelayLen = 1024;
    for (auto& d : dryDelay) d.assign ((size_t) dryDelayLen, 0.0f);
    dryDelayW = 0;
    dryBuffer.setSize (2, maxBlock);

    smFreq.reset (sr, 0.04);     smFreq.setCurrentAndTargetValue (jmax (0.01f, pFreq->load()));
    for (auto* s : { &smBlend, &smMix, &smFeedback, &smFbTime, &smInGain, &smOutGain, &smAmount, &smStereo, &smTrack })
        s->reset (sr, 0.03);
    smBypass.reset (sr, 0.015);
    smBlend.setCurrentAndTargetValue (pBlend->load());
    smMix.setCurrentAndTargetValue (pMix->load());
    smFeedback.setCurrentAndTargetValue (pFeedback->load());
    smFbTime.setCurrentAndTargetValue (pFbTime->load());
    smInGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pInGain->load()));
    smOutGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pOutGain->load()));
    smAmount.setCurrentAndTargetValue (pAmount->load());
    smStereo.setCurrentAndTargetValue (pStereo->load());
    smTrack.setCurrentAndTargetValue (pTrack->load());
    smBypass.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);

    osIndex = -1;
    updateOversampling ((int) pOversample->load());
}

void RadiatorProcessor::updateOversampling (int idx)
{
    idx = jlimit (0, 2, idx);
    if (idx == osIndex) return;
    osIndex = idx;

    latency = 0;
    if (idx > 0 && oversamplers[(size_t) idx] != nullptr)
    {
        oversamplers[(size_t) idx]->reset();
        latency = (int) std::round (oversamplers[(size_t) idx]->getLatencyInSamples());
    }
    latency = jlimit (0, dryDelayLen - 1, latency);
    setLatencySamples (latency);   // DAW plug-in delay compensation
    for (auto& d : dryDelay) std::fill (d.begin(), d.end(), 0.0f);
    engine.reset();
}

//==============================================================================
float RadiatorProcessor::getWithExpression (std::atomic<float>* raw, RangedAudioParameter* p, std::atomic<float>* depth, float expr) const
{
    const float base = raw->load();
    const float d = depth->load() * 0.01f;
    if (expr <= 0.0f || std::abs (d) < 1.0e-6f) return base;
    const float n = jlimit (0.0f, 1.0f, p->convertTo0to1 (base) + expr * d);
    return p->convertFrom0to1 (n);
}

int RadiatorProcessor::getParamIndex (const String& paramID) const
{
    for (int i = 0; i < paramList.size(); ++i)
        if (paramList[i]->paramID == paramID) return i;
    return -1;
}

void RadiatorProcessor::startMidiLearn (const String& paramID) { learnIndex.store (getParamIndex (paramID)); }

void RadiatorProcessor::clearMidiMapping (const String& paramID)
{
    const int i = getParamIndex (paramID);
    if (i >= 0) { paramCC[(size_t) i].store (-1); lastSentCC[(size_t) i] = -1; }
}

void RadiatorProcessor::clearAllMidiMappings()
{
    for (auto& c : paramCC) c.store (-1);
    learnIndex.store (-1);
}

int RadiatorProcessor::getMidiCC (const String& paramID) const
{
    const int i = getParamIndex (paramID);
    return i >= 0 ? paramCC[(size_t) i].load() : -1;
}

String RadiatorProcessor::getLearningParamID() const
{
    const int i = learnIndex.load();
    return (i >= 0 && i < paramList.size()) ? paramList[i]->getName (32) : String();
}

//==============================================================================
void RadiatorProcessor::handleMidiInput (const MidiBuffer& in, MidiBuffer& out)
{
    const bool thru = pMidiThru->load() > 0.5f;

    for (const auto meta : in)
    {
        const auto msg = meta.getMessage();

        if (msg.isController())
        {
            const int cc = msg.getControllerNumber(), val = msg.getControllerValue();
            lastCCnumber.store (cc); lastCCvalue.store (val);

            const int li = learnIndex.exchange (-1);
            if (li >= 0 && li < paramList.size())
                paramCC[(size_t) li].store (cc);

            for (int i = 0; i < paramList.size(); ++i)
                if (paramCC[(size_t) i].load() == cc)
                {
                    paramList[i]->setValueNotifyingHost ((float) val / 127.0f);
                    lastSentCC[(size_t) i] = val;   // no echo
                }
        }
        else if (msg.isNoteOn())
        {
            const int n = msg.getNoteNumber();
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), n), heldNotes.end());
            if (heldNotes.size() < 127) heldNotes.push_back (n);
            midiTargetNote = n;
            if (! midiNoteEverReceived) midiCurrentNote = n;
            midiNoteEverReceived = true;
            lastMidiNote.store (n);
        }
        else if (msg.isNoteOff())
        {
            const int n = msg.getNoteNumber();
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), n), heldNotes.end());
            if (! heldNotes.empty()) midiTargetNote = heldNotes.back();   // last-note priority, carrier holds pitch
        }
        else if (msg.isPitchWheel())
        {
            pitchBendSemis = (msg.getPitchWheelValue() - 8192) / 8192.0 * 2.0;
        }
        else if (msg.isProgramChange())
        {
            pendingProgram.store (msg.getProgramChangeNumber());
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            heldNotes.clear();
        }

        if (thru)
            out.addEvent (msg, meta.samplePosition);
    }
}

void RadiatorProcessor::sendMidiFeedback (MidiBuffer& out)
{
    for (int i = 0; i < paramList.size(); ++i)
    {
        const int cc = paramCC[(size_t) i].load();
        if (cc < 0) continue;
        const int v = roundToInt (paramList[i]->getValue() * 127.0f);
        if (v != lastSentCC[(size_t) i])
        {
            out.addEvent (MidiMessage::controllerEvent (1, cc, v), 0);
            lastSentCC[(size_t) i] = v;
        }
    }
}

//==============================================================================
void RadiatorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    if (numIn == 1 && numOut >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    for (int ch = jmax (numIn, numIn == 1 ? 2 : numIn); ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    MidiBuffer midiOut;
    handleMidiInput (midi, midiOut);
    updateOversampling ((int) pOversample->load());

    // ---- DAW transport / tempo
    double bpm = 120.0, ppq = 0.0;
    bool playing = false, ppqValid = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition()) { ppq = *p; ppqValid = true; }
            playing = pos->getIsPlaying();
        }
    hostBpm.store ((float) bpm);

    const int nCh = jlimit (1, 2, numOut);
    float* chans[2] = { buffer.getWritePointer (0), buffer.getWritePointer (nCh > 1 ? 1 : 0) };

    for (int start = 0; start < numSamples; start += maxBlock)
    {
        const int n = jmin (maxBlock, numSamples - start);
        float* sub[2] = { chans[0] + start, chans[1] + start };
        const double ppqStart = ppq + (start / sampleRate) * (bpm / 60.0);
        processChunk (sub, nCh, n, ppqStart, bpm, playing && ppqValid, midiOut, start);
    }

    sendMidiFeedback (midiOut);
    midi.swapWith (midiOut);
}

void RadiatorProcessor::processChunk (float* const* chans, int numCh, int n, double ppqStart, double bpm,
                                      bool transportLocked, MidiBuffer& midiOut, int offset)
{
    // ------------------------------------------------------------ block-rate controls
    const float expr = pExpr->load() * 0.01f;
    smFreq.setTargetValue (jmax (0.01f, getWithExpression (pFreq, rpFreq, pExFreq, expr)));
    smBlend.setTargetValue (getWithExpression (pBlend, rpBlend, pExBlend, expr));
    smTrack.setTargetValue (getWithExpression (pTrack, rpTrack, pExTrack, expr));
    smMix.setTargetValue (getWithExpression (pMix, rpMix, pExMix, expr));
    smAmount.setTargetValue (getWithExpression (pAmount, rpAmount, pExAmount, expr));
    smFeedback.setTargetValue (getWithExpression (pFeedback, rpFeedback, pExFeedback, expr));
    smFbTime.setTargetValue (pFbTime->load());
    smStereo.setTargetValue (pStereo->load());
    smInGain.setTargetValue (Decibels::decibelsToGain (pInGain->load()));
    smOutGain.setTargetValue (Decibels::decibelsToGain (pOutGain->load()));
    smBypass.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);

    const int range   = (int) pRange->load();
    const int wave    = (int) pWave->load();
    const bool envTrig = pEnvTrig->load() > 0.5f;
    const bool sync    = pSync->load() > 0.5f;
    const int div     = jlimit (0, 15, (int) pSyncDiv->load());
    const double beatsPerCycle = Choices::syncBeats[div];
    const int numSteps = jlimit (1, 8, (int) pNumSteps->load());
    const double envSens = pEnvSens->load() * 0.01;
    const bool midiCarrier = pMidiCarrier->load() > 0.5f;
    const bool tuneHeld = pTune->load() > 0.5f;
    const bool pitchOut = pPitchToMidi->load() > 0.5f;
    engine.setShift2x ((int) pShift2x->load());

    std::array<float, 8> steps {};
    for (size_t i = 0; i < 8; ++i) steps[i] = pSteps[i]->load() * 0.01f;

    const double rateHz = sync ? (bpm / 60.0) / beatsPerCycle
                               : (double) getWithExpression (pRate, rpRate, pExRate, expr);
    const double glideMs = pGlide->load();
    const double glideCoef = glideMs < 0.5 ? 1.0 : 1.0 - std::exp (-1.0 / (sampleRate * glideMs * 0.001));
    const double trackCoef = 1.0 - std::exp (-1.0 / (sampleRate * 0.012));
    const double ppqPerSample = (bpm / 60.0) / sampleRate;

    const bool needPitch = std::abs (pTrack->load()) > 0.05f || std::abs (pExTrack->load()) > 0.05f || tuneHeld || pitchOut;
    pitch.setEnabled (needPitch);

    float* dry[2] = { dryBuffer.getWritePointer (0), dryBuffer.getWritePointer (1) };
    float inPeak = 0.0f;
    double lastHz = 0.0;

    // ------------------------------------------------------------ per-sample control + analysis
    for (int i = 0; i < n; ++i)
    {
        const float xl = chans[0][i];
        const float xr = numCh > 1 ? chans[1][i] : xl;
        dry[0][i] = xl; dry[1][i] = xr;

        const float g = smInGain.getNextValue();
        const float il = xl * g, ir = xr * g;
        chans[0][i] = il;
        if (numCh > 1) chans[1][i] = ir;

        const double mono = 0.5 * (il + ir);
        inPeak = jmax (inPeak, (float) std::abs (mono));
        envFollow.process (mono);
        const double envNorm = envFollow.normalised (envSens);

        if (pitch.push (mono))
        {
            const double det = pitch.getFrequency();
            if (tuneHeld && det > 0.0) pendingTuneHz.store ((float) det);
            if (pitchOut)
            {
                const int note = det > 0.0 ? jlimit (0, 127, (int) std::round (rad::hzToMidi (det))) : -1;
                if (note != pitchOutNote)
                {
                    if (pitchOutNote >= 0) midiOut.addEvent (MidiMessage::noteOff (1, pitchOutNote), offset + i);
                    if (note >= 0)         midiOut.addEvent (MidiMessage::noteOn (1, note, (uint8) 100), offset + i);
                    pitchOutNote = note;
                }
            }
        }
        else if (! pitchOut && pitchOutNote >= 0)
        {
            midiOut.addEvent (MidiMessage::noteOff (1, pitchOutNote), offset + i);
            pitchOutNote = -1;
        }

        const double good = pitch.getLastGood();
        if (good > 0.0)
            trackedHzSmoothed += (float) (trackCoef * (good - trackedHzSmoothed));

        // ---- carrier base frequency
        double knob = smFreq.getNextValue();
        if (range == 2) knob = rad::midiToHz (std::round (rad::hzToMidi (knob)));   // quantized to semitones
        else if (range == 0) knob *= 0.01;                                           // LOW: sub-audio / tremolo

        double base = knob;
        if (midiCarrier && midiNoteEverReceived)
        {
            midiCurrentNote += glideCoef * (midiTargetNote - midiCurrentNote);
            base = rad::midiToHz (midiCurrentNote + pitchBendSemis);
        }

        const double trackAmt = smTrack.getNextValue() * 0.01;
        if (std::abs (trackAmt) > 1.0e-4 && good > 0.0)
            base *= std::pow (trackedHzSmoothed / 261.6256, trackAmt);

        // ---- modulation
        double locked = -1.0;
        if (sync && transportLocked)
        {
            const double cyc = (ppqStart + i * ppqPerSample) / beatsPerCycle;
            locked = cyc - std::floor (cyc);
        }
        const auto mo = mod.tick (wave, rateHz, envTrig, envNorm, steps, numSteps, locked);
        const double amt = smAmount.getNextValue() * 0.01;

        double hzA, hzB = 0.0, gA = 1.0, gB = 0.0;
        if (mo.xmod)
        {
            const double dir = (wave == rad::ModEngine::XModUp) ? 1.0 : -1.0;
            const double span = amt * 3.0;                       // up to 3 octaves glissando
            const double rA = mo.rampA, rB = std::fmod (mo.rampA + 0.5, 1.0);
            hzA = base * std::pow (2.0, dir * span * (rA - 0.5));
            hzB = base * std::pow (2.0, dir * span * (rB - 0.5));
            gA = std::sin (rad::kPi * rA);
            gB = std::sin (rad::kPi * rB);                       // equal-power crossfade -> endless
        }
        else if (mo.unipolarEnv)
            hzA = base * std::pow (2.0, amt * mo.m * 3.0);
        else
            hzA = base * std::pow (2.0, amt * mo.m * 2.0);

        hzA = jlimit (0.0, 20000.0, hzA);
        hzB = jlimit (0.0, 20000.0, hzB);
        lastHz = hzA;

        // ---- sideband balance (RING MOD <-> FREQ SHIFT), equal-power normalised
        const double b = smBlend.getNextValue() * 0.01;
        double gU = jmin (1.0, 1.0 + b), gL = jmin (1.0, 1.0 - b);
        const double norm = 1.0 / std::sqrt (gU * gU + gL * gL);
        gU *= norm; gL *= norm;

        ctrl.hzA[(size_t) i] = (float) hzA;  ctrl.hzB[(size_t) i] = (float) hzB;
        ctrl.gA[(size_t) i]  = (float) gA;   ctrl.gB[(size_t) i]  = (float) gB;
        ctrl.gUp[(size_t) i] = (float) gU;   ctrl.gLo[(size_t) i] = (float) gL;
        ctrl.fb[(size_t) i]  = smFeedback.getNextValue() * 0.01f;
        ctrl.fbDelayMs[(size_t) i] = smFbTime.getNextValue();
        ctrl.stereoPhase[(size_t) i] = smStereo.getNextValue() / 360.0f;
    }

    // ------------------------------------------------------------ wet path (optionally oversampled)
    if (osIndex <= 0 || oversamplers[(size_t) osIndex] == nullptr)
    {
        engine.process (chans, numCh, n, 1, ctrl);
    }
    else
    {
        auto& os = *oversamplers[(size_t) osIndex];
        dsp::AudioBlock<float> block (chans, (size_t) numCh, (size_t) n);
        auto up = os.processSamplesUp (block);
        float* upPtr[2] = { up.getChannelPointer (0), up.getChannelPointer (numCh > 1 ? 1 : 0) };
        engine.process (upPtr, numCh, n, (int) os.getOversamplingFactor(), ctrl);
        os.processSamplesDown (block);
    }

    // ------------------------------------------------------------ mix, output, bypass (latency-aligned dry)
    float outPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float mixv = smMix.getNextValue() * 0.01f;
        const float dG = std::cos (mixv * MathConstants<float>::halfPi);
        const float wG = std::sin (mixv * MathConstants<float>::halfPi);
        const float og = smOutGain.getNextValue();
        const float byp = smBypass.getNextValue();

        int r = dryDelayW - latency;
        if (r < 0) r += dryDelayLen;

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto& dl = dryDelay[ch];
            dl[(size_t) dryDelayW] = dry[ch][i];
            const float d = dl[(size_t) r];
            const float y = (d * dG + chans[ch][i] * wG) * og;
            const float o = y * (1.0f - byp) + d * byp;
            chans[ch][i] = o;
            outPeak = jmax (outPeak, std::abs (o));
        }
        dryDelayW = (dryDelayW + 1) % dryDelayLen;
    }

    // ------------------------------------------------------------ GUI info
    detectedHz.store ((float) pitch.getFrequency());
    carrierHz.store ((float) lastHz);
    currentStep.store (mod.getStepIndex());
    inputLevel.store (jmax (inPeak, inputLevel.load() * 0.9f));
    outputLevel.store (jmax (outPeak, outputLevel.load() * 0.9f));
}

//==============================================================================
void RadiatorProcessor::timerCallback()
{
    const int prog = pendingProgram.exchange (-1);
    if (prog >= 0 && prog < presets.getNumTotal())
        presets.loadPreset (prog);

    // push-to-tune: set FREQ so that the carrier lands on the played note
    const float det = pendingTuneHz.exchange (0.0f);
    if (det > 0.0f && pTune->load() > 0.5f)
    {
        const double t = pTrack->load() * 0.01;
        double knob = det / std::pow (det / 261.6256, t);
        if ((int) pRange->load() == 0) knob *= 100.0;
        if (auto* p = apvts.getParameter (ID::freq))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) jlimit (0.65, 4000.0, knob)));
            p->endChangeGesture();
        }
    }
}

void RadiatorProcessor::tapTempo()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (! tapTimes.isEmpty() && now - tapTimes.getLast() > 2000.0) tapTimes.clear();
    tapTimes.add (now);
    while (tapTimes.size() > 5) tapTimes.remove (0);
    if (tapTimes.size() < 2) return;

    const double avg = (tapTimes.getLast() - tapTimes.getFirst()) / (tapTimes.size() - 1);
    const float hz = (float) jlimit (0.1, 55.0, 1000.0 / avg);

    if (auto* s = apvts.getParameter (ID::sync)) { s->beginChangeGesture(); s->setValueNotifyingHost (0.0f); s->endChangeGesture(); }
    if (auto* r = apvts.getParameter (ID::rate)) { r->beginChangeGesture(); r->setValueNotifyingHost (r->convertTo0to1 (hz)); r->endChangeGesture(); }
}

//==============================================================================
int RadiatorProcessor::getNumPrograms() { return presets.getNumFactory(); }

int RadiatorProcessor::getCurrentProgram()
{
    const int i = presets.getCurrentIndex();
    return (i >= 0 && i < presets.getNumFactory()) ? i : 0;
}

void RadiatorProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < presets.getNumFactory())
        presets.loadPreset (index);
}

const String RadiatorProcessor::getProgramName (int index)
{
    const auto& f = PresetManager::getFactoryPresets();
    return (index >= 0 && index < (int) f.size()) ? f[(size_t) index].name : String();
}

//==============================================================================
void RadiatorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());

    auto* map = xml->createNewChildElement ("MIDIMAP");
    for (int i = 0; i < paramList.size(); ++i)
    {
        const int cc = paramCC[(size_t) i].load();
        if (cc >= 0)
        {
            auto* e = map->createNewChildElement ("MAP");
            e->setAttribute ("param", paramList[i]->paramID);
            e->setAttribute ("cc", cc);
        }
    }
    auto* ui = xml->createNewChildElement ("UI");
    ui->setAttribute ("scale", (double) uiScale.load());
    ui->setAttribute ("preset", presets.getCurrentName());
    ui->setAttribute ("presetIndex", presets.getCurrentIndex());

    copyXmlToBinary (*xml, destData);
}

void RadiatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    if (auto* map = xml->getChildByName ("MIDIMAP"))
    {
        for (auto& c : paramCC) c.store (-1);
        for (auto* e : map->getChildWithTagNameIterator ("MAP"))
        {
            const int idx = getParamIndex (e->getStringAttribute ("param"));
            if (idx >= 0) paramCC[(size_t) idx].store (jlimit (0, 127, e->getIntAttribute ("cc")));
        }
        xml->removeChildElement (map, true);
    }
    if (auto* ui = xml->getChildByName ("UI"))
    {
        uiScale.store ((float) jlimit (0.5, 1.5, ui->getDoubleAttribute ("scale", 1.0)));
        presets.setCurrentNameFromState (ui->getStringAttribute ("preset", "Init"), ui->getIntAttribute ("presetIndex", -1));
        xml->removeChildElement (ui, true);
    }
    apvts.replaceState (ValueTree::fromXml (*xml));
}

//==============================================================================
AudioProcessorEditor* RadiatorProcessor::createEditor() { return new RadiatorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RadiatorProcessor(); }
