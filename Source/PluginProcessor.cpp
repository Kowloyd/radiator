#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
const StringArray& RadiatorProcessor::learnableIDs()
{
    static const StringArray ids = []
    {
        StringArray s { ID::bypass, ID::freq, ID::range, ID::blend, ID::shift2x, ID::track, ID::mix, ID::feedback,
                        ID::fbTime, ID::stereo, ID::rate, ID::sync, ID::syncDiv, ID::amount, ID::wave, ID::envTrig,
                        ID::envSens, ID::numSteps };
        for (int i = 0; i < 8; ++i) s.add (ID::step (i));
        s.addArray (StringArray { ID::inGain, ID::outGain, ID::oversample, ID::midiCarrier, ID::glide, ID::midiThru,
                                  ID::pitchToMidi, ID::tune, ID::expr, ID::exFreq, ID::exBlend, ID::exTrack, ID::exMix,
                                  ID::exRate, ID::exAmount, ID::exFeedback, ID::stereoMode, ID::loCut, ID::hiCut });
        jassert (s.size() <= MidiControl::maxParams);
        return s;
    }();
    return ids;
}

//==============================================================================
RadiatorProcessor::RadiatorProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RADIATOR", createParameterLayout())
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
    pStereoMode = raw (ID::stereoMode); pLoCut = raw (ID::loCut);       pHiCut = raw (ID::hiCut);
    for (int i = 0; i < 8; ++i) pSteps[(size_t) i] = raw (ID::step (i));

    rpFreq = apvts.getParameter (ID::freq);       rpBlend = apvts.getParameter (ID::blend);
    rpTrack = apvts.getParameter (ID::track);     rpMix = apvts.getParameter (ID::mix);
    rpRate = apvts.getParameter (ID::rate);       rpAmount = apvts.getParameter (ID::amount);
    rpFeedback = apvts.getParameter (ID::feedback);

    const auto& ids = learnableIDs();
    for (int i = 0; i < ids.size(); ++i)
        learnParams[(size_t) i] = apvts.getParameter (ids[i]);

    presets = std::make_unique<PresetManager> (apvts);
    midiOut.ensureSize (4096);
    loadGlobalSettings();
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
    wetFilters.setCutoffs (pLoCut->load(), pHiCut->load());
    wetFilters.prepare (sr);
    ctrl.resize (maxBlock);

    dryDelayLen = 1024;
    for (auto* d : { &dryDelay[0], &dryDelay[1], &origDelay[0], &origDelay[1] }) d->assign ((size_t) dryDelayLen, 0.0f);
    dryDelayW = 0;
    dryBuffer.setSize (2, maxBlock);
    origBuffer.setSize (2, maxBlock);
    scratch.setSize (1, maxBlock);
    monoAmount.assign ((size_t) maxBlock, 0.0f);
    midiOut.ensureSize (4096);

    smFreq.reset (sr, 0.04);     smFreq.setCurrentAndTargetValue (jmax (0.01f, pFreq->load()));
    for (auto* s : { &smBlend, &smMix, &smFeedback, &smFbTime, &smInGain, &smOutGain, &smAmount, &smStereo, &smTrack })
        s->reset (sr, 0.03);
    smBypass.reset (sr, 0.015);
    smMono.reset (sr, 0.03);
    smOsGain.reset (sr, 0.006);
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
    smMono.setCurrentAndTargetValue (pStereoMode->load() > 0.5f ? 0.0f : 1.0f);
    smOsGain.setCurrentAndTargetValue (1.0f);

    hzSmoothK   = 1.0 - std::exp (-1.0 / (sr * 0.002));   // 2 ms glide of the final carrier frequency
    gainSmoothK = 1.0 - std::exp (-1.0 / (sr * 0.005));   // 5 ms for the X-Mod voice gains
    hzInit = false;

    osIndex = -1; osPending = -1;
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
    for (auto* d : { &dryDelay[0], &dryDelay[1], &origDelay[0], &origDelay[1] }) std::fill (d->begin(), d->end(), 0.0f);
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

//==============================================================================
// MIDI
//==============================================================================
void RadiatorProcessor::setParamFromMidi (int index, float norm)
{
    auto* p = learnParams[(size_t) index];
    if (p == nullptr) return;
    if (auto* c = dynamic_cast<AudioParameterChoice*> (p))
        norm = c->convertTo0to1 ((float) roundToInt (norm * (float) (c->choices.size() - 1)));
    else if (auto* ip = dynamic_cast<AudioParameterInt*> (p))
        norm = ip->convertTo0to1 ((float) roundToInt (ip->convertFrom0to1 (norm)));
    else if (dynamic_cast<AudioParameterBool*> (p) != nullptr)
        norm = norm >= 0.5f ? 1.0f : 0.0f;
    if (std::abs (p->getValue() - norm) > 1.0e-6f)
        p->setValueNotifyingHost (norm);
    movedByMidi[(size_t) index] = true;
}

void RadiatorProcessor::handleMidi (const MidiBuffer& in)
{
    midiOut.clear();
    movedByMidi.fill (false);
    if (resetMidiFeedback.exchange (false))
        midi.lastSent.fill (-1);

    const bool thru = pMidiThru->load() > 0.5f;
    const int numLearn = learnableIDs().size();
    const int tuneIndex = learnIndexOf (ID::tune);

    for (const auto meta : in)
    {
        const auto msg = meta.getMessage();
        midi.inCount.fetch_add (1, std::memory_order_relaxed);
        if (thru)
            midiOut.addEvent (msg, meta.samplePosition);

        const int ch = msg.getChannel();
        const bool isCC = msg.isController();
        const bool isNoteOn = msg.isNoteOn();

        // ---- MIDI learn: the next CC / note is assigned to the waiting control
        const int learn = midi.learnIndex.load();
        if (learn >= 0 && (isCC || isNoteOn))
        {
            midi.assign (learn, MidiControl::pack (isCC ? MidiControl::CC : MidiControl::Note, ch,
                                                   isCC ? msg.getControllerNumber() : msg.getNoteNumber()));
            midi.learnIndex = -1;
            midi.lastSent[(size_t) learn] = -1;
            continue;
        }

        bool consumedNote = false;
        if (isCC || msg.isNoteOnOrOff())
        {
            const int key = MidiControl::pack (isCC ? MidiControl::CC : MidiControl::Note, ch,
                                               isCC ? msg.getControllerNumber() : msg.getNoteNumber());
            for (int i = 0; i < numLearn; ++i)
            {
                if (midi.map[(size_t) i].load() != key) continue;
                consumedNote = ! isCC;
                if (isCC)
                    setParamFromMidi (i, (float) msg.getControllerValue() / 127.0f);
                else if (i == tuneIndex)
                    setParamFromMidi (i, isNoteOn ? 1.0f : 0.0f);                       // TUNE is momentary
                else if (isNoteOn)
                    if (auto* p = learnParams[(size_t) i])
                    {
                        if (dynamic_cast<AudioParameterBool*> (p) != nullptr)
                            setParamFromMidi (i, p->getValue() > 0.5f ? 0.0f : 1.0f);   // a note toggles a switch
                        else
                            setParamFromMidi (i, (float) msg.getVelocity() / 127.0f);
                    }
            }
        }

        // ---- MIDI carrier (notes that are not MIDI-learned to a control)
        if (! consumedNote)
        {
            if (isNoteOn)
            {
                const int nn = msg.getNoteNumber();
                int w = 0;
                for (int k = 0; k < numHeld; ++k) if (heldNotes[(size_t) k] != nn) heldNotes[(size_t) w++] = heldNotes[(size_t) k];
                numHeld = w;
                if (numHeld < 128) heldNotes[(size_t) numHeld++] = nn;
                midiTargetNote = nn;
                if (! midiNoteEverReceived) midiCurrentNote = nn;
                midiNoteEverReceived = true;
            }
            else if (msg.isNoteOnOrOff())   // note-off (or note-on with velocity 0); checks the status byte only
            {
                const int nn = msg.getNoteNumber();
                int w = 0;
                for (int k = 0; k < numHeld; ++k) if (heldNotes[(size_t) k] != nn) heldNotes[(size_t) w++] = heldNotes[(size_t) k];
                numHeld = w;
                if (numHeld > 0) midiTargetNote = heldNotes[(size_t) numHeld - 1];   // last-note priority; the carrier holds its pitch
            }
        }

        if (msg.isPitchWheel())
            pitchBendSemis = (msg.getPitchWheelValue() - 8192) / 8192.0 * 2.0;
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            numHeld = 0;
        else if (msg.isProgramChange() && midi.receiveProgram.load())
        {
            const int pc = midi.programChannel.load();
            if (pc == 0 || pc == ch)
                pendingProgram = msg.getProgramChangeNumber();   // loaded on the message thread
        }
    }
}

void RadiatorProcessor::finishMidiOut()
{
    const int numLearn = learnableIDs().size();

    // CC feedback for learned controls (controller LEDs / motor faders follow)
    if (midi.sendFeedback.load())
        for (int i = 0; i < numLearn; ++i)
        {
            const int m = midi.map[(size_t) i].load();
            auto* p = learnParams[(size_t) i];
            if (m < 0 || p == nullptr || MidiControl::typeOf (m) != MidiControl::CC) continue;
            const int v = roundToInt (p->getValue() * 127.0f);
            auto& last = midi.lastSent[(size_t) i];
            if (v != last)
            {
                if (! movedByMidi[(size_t) i] && last >= 0)
                    midiOut.addEvent (MidiMessage::controllerEvent (MidiControl::channelOf (m), MidiControl::numberOf (m), v), 0);
                last = v;
            }
        }

    // Program Change out when a preset was loaded
    const int prog = presets->programChangedTo.exchange (-1);
    if (midi.sendProgram.load() && prog >= 0 && prog < 128 && prog != lastProgramSent)
    {
        const int pc = midi.programChannel.load();
        midiOut.addEvent (MidiMessage::programChange (pc == 0 ? 1 : pc, prog), 0);
    }
    if (prog >= 0) lastProgramSent = prog;

    if (! midiOut.isEmpty())
        midi.outCount.fetch_add (1, std::memory_order_relaxed);
}

//==============================================================================
void RadiatorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    if (numIn == 1 && numOut >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);   // mono track feeding a stereo output
    for (int ch = jmax (2, numIn); ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    handleMidi (midiMessages);

    // oversampling change: fade the output out, switch, fade back in (no click)
    const int osWanted = jlimit (0, 2, (int) pOversample->load());
    if (osWanted != osIndex)
    {
        osPending = osWanted;
        smOsGain.setTargetValue (0.0f);
    }
    else if (osPending >= 0)   // switched back before the fade finished
    {
        osPending = -1;
        smOsGain.setTargetValue (1.0f);
    }

    // ---- DAW transport / tempo
    double bpm = (double) hostBpm.load(), ppq = 0.0;
    bool playing = false, ppqValid = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = jlimit (10.0, 999.0, *b);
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
        processChunk (sub, nCh, n, ppqStart, bpm, playing && ppqValid, start);

        if (osPending >= 0 && ! smOsGain.isSmoothing() && smOsGain.getCurrentValue() <= 0.0f)
        {
            updateOversampling (osPending);
            osPending = -1;
            smOsGain.setTargetValue (1.0f);
        }
    }

    finishMidiOut();
    midiMessages.swapWith (midiOut);
}

void RadiatorProcessor::processChunk (float* const* chans, int numCh, int n, double ppqStart, double bpm,
                                      bool transportLocked, int offset)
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
    smMono.setTargetValue (pStereoMode->load() > 0.5f ? 0.0f : 1.0f);
    wetFilters.setCutoffs (pLoCut->load(), pHiCut->load());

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

    // SYNC: rate follows the host tempo (also while the transport is stopped);
    // while the transport runs the phase is locked to the bar position
    const double rateHz = sync ? (bpm / 60.0) / beatsPerCycle
                               : (double) getWithExpression (pRate, rpRate, pExRate, expr);
    const double glideMs = pGlide->load();
    const double glideCoef = glideMs < 0.5 ? 1.0 : 1.0 - std::exp (-1.0 / (sampleRate * glideMs * 0.001));
    const double trackCoef = 1.0 - std::exp (-1.0 / (sampleRate * 0.012));
    const double ppqPerSample = (bpm / 60.0) / sampleRate;

    const bool needPitch = std::abs (pTrack->load()) > 0.05f || std::abs (pExTrack->load()) > 0.05f || tuneHeld || pitchOut;
    pitch.setEnabled (needPitch);

    float* dry[2]  = { dryBuffer.getWritePointer (0), dryBuffer.getWritePointer (1) };
    float* orig[2] = { origBuffer.getWritePointer (0), origBuffer.getWritePointer (1) };
    float inPeak = 0.0f;
    double lastHz = 0.0;

    // ------------------------------------------------------------ per-sample control + analysis
    for (int i = 0; i < n; ++i)
    {
        const float xl = chans[0][i];
        const float xr = numCh > 1 ? chans[1][i] : xl;
        orig[0][i] = xl; orig[1][i] = xr;

        // MONO: both channels carry (L + R) / 2 (cross-faded); STEREO: untouched
        const float m = smMono.getNextValue();
        monoAmount[(size_t) i] = m;
        const float mid = 0.5f * (xl + xr);
        const float dl = xl + m * (mid - xl), dr = xr + m * (mid - xr);
        dry[0][i] = dl; dry[1][i] = dr;

        const float g = smInGain.getNextValue();
        const float il = dl * g, ir = dr * g;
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
        if (range == 2) knob = rad::midiToHz (std::round (rad::hzToMidi (knob)));   // QUANT: semitones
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

        double hzA, hzB, gA = 1.0, gB = 0.0;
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
        else
        {
            hzA = base * std::pow (2.0, amt * mo.m * (mo.unipolarEnv ? 3.0 : 2.0));
            hzB = hzA;
        }

        // final carrier glides 2 ms in the log domain, voice gains 5 ms: a jump of RANGE,
        // WAVE, a MIDI note or a preset can never step the carrier abruptly
        const double lA = std::log (jlimit (0.001, 20000.0, hzA)), lB = std::log (jlimit (0.001, 20000.0, hzB));
        if (! hzInit) { lnHzA = lA; lnHzB = lB; gAs = gA; gBs = gB; hzInit = true; }
        lnHzA += hzSmoothK * (lA - lnHzA);
        lnHzB += hzSmoothK * (lB - lnHzB);
        gAs += gainSmoothK * (gA - gAs);
        gBs += gainSmoothK * (gB - gBs);
        const double fA = std::exp (lnHzA), fB = std::exp (lnHzB);
        lastHz = fA;

        // ---- sideband balance (RING MOD <-> FREQ SHIFT), equal-power normalised
        const double b = smBlend.getNextValue() * 0.01;
        double gU = jmin (1.0, 1.0 + b), gL = jmin (1.0, 1.0 - b);
        const double norm = 1.0 / std::sqrt (gU * gU + gL * gL);
        gU *= norm; gL *= norm;

        ctrl.hzA[(size_t) i] = (float) fA;   ctrl.hzB[(size_t) i] = (float) fB;
        ctrl.gA[(size_t) i]  = (float) gAs;  ctrl.gB[(size_t) i]  = (float) gBs;
        ctrl.gUp[(size_t) i] = (float) gU;   ctrl.gLo[(size_t) i] = (float) gL;
        ctrl.fb[(size_t) i]  = smFeedback.getNextValue() * 0.01f;
        ctrl.fbDelayMs[(size_t) i] = smFbTime.getNextValue();
        ctrl.stereoPhase[(size_t) i] = smStereo.getNextValue() / 360.0f * (1.0f - m);   // centred carrier in MONO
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

    // LO CUT / HI CUT on the wet signal only (the dry guitar stays untouched)
    wetFilters.process (chans[0], numCh > 1 ? chans[1] : scratch.getWritePointer (0), n);

    // ------------------------------------------------------------ mix, output, bypass (latency-aligned dry)
    float outPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float mixv = smMix.getNextValue() * 0.01f;
        const float dG = std::cos (mixv * MathConstants<float>::halfPi);
        const float wG = std::sin (mixv * MathConstants<float>::halfPi);
        const float og = smOutGain.getNextValue();
        const float byp = smBypass.getNextValue();
        const float osg = smOsGain.getNextValue();
        const float m = monoAmount[(size_t) i];

        int r = dryDelayW - latency;
        if (r < 0) r += dryDelayLen;

        float wet[2] = { chans[0][i], numCh > 1 ? chans[1][i] : chans[0][i] };
        const float wMid = 0.5f * (wet[0] + wet[1]);
        wet[0] += m * (wMid - wet[0]);
        wet[1] += m * (wMid - wet[1]);

        for (int ch = 0; ch < numCh; ++ch)
        {
            dryDelay[ch][(size_t) dryDelayW] = dry[ch][i];
            origDelay[ch][(size_t) dryDelayW] = orig[ch][i];
            const float d = dryDelay[ch][(size_t) r];
            const float o = origDelay[ch][(size_t) r];
            const float y = (d * dG + wet[ch] * wG) * og;
            const float out = (y * (1.0f - byp) + o * byp) * osg;   // bypassed -> original input at unity
            chans[ch][i] = out;
            outPeak = jmax (outPeak, std::abs (out));
        }
        dryDelayW = (dryDelayW + 1) % dryDelayLen;
    }

    // ------------------------------------------------------------ GUI read-outs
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
    if (prog >= 0 && prog < presets->numTotal())
    {
        presets->load (prog);
        lastProgramSent = prog;   // don't echo a Program Change we just received
    }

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

    if (midi.mapChanged.exchange (false))
        saveGlobalSettings();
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
// global settings (zoom, MIDI map and MIDI options shared by new instances)
//==============================================================================
File RadiatorProcessor::globalSettingsFile()
{
    auto dir = File::getSpecialLocation (File::userApplicationDataDirectory)
                   .getChildFile ("fiftyONE3").getChildFile ("RADIATOR");
    dir.createDirectory();
    return dir.getChildFile ("settings.xml");
}

void RadiatorProcessor::loadGlobalSettings()
{
    if (auto xml = parseXML (globalSettingsFile()))
    {
        zoom = (float) jlimit (0.5, 1.5, xml->getDoubleAttribute ("zoom", 1.0));
        midi.readFrom (xml.get(), learnableIDs());
    }
}

void RadiatorProcessor::saveGlobalSettings()
{
    XmlElement xml ("RADIATOR_SETTINGS");
    xml.setAttribute ("zoom", (double) zoom.load());
    midi.writeTo (xml, learnableIDs());
    xml.writeTo (globalSettingsFile());
}

void RadiatorProcessor::setZoom (float z)
{
    zoom = jlimit (0.5f, 1.5f, z);
    saveGlobalSettings();
}

//==============================================================================
int RadiatorProcessor::getNumPrograms()                { return PresetManager::numFactory(); }
int RadiatorProcessor::getCurrentProgram()             { return jlimit (0, PresetManager::numFactory() - 1, presets->getCurrent()); }
const String RadiatorProcessor::getProgramName (int i) { return PresetManager::factoryName (i); }

void RadiatorProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, PresetManager::numFactory())) return;
    if (MessageManager::getInstanceWithoutCreating() != nullptr
        && MessageManager::getInstance()->isThisTheMessageThread())
        presets->load (i);
    else
        pendingProgram = i;
}

//==============================================================================
void RadiatorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", presets->getCurrent(), nullptr);
    state.setProperty ("presetName", presets->getCurrentName(), nullptr);
    state.setProperty ("presetDirty", presets->isDirty(), nullptr);
    state.setProperty ("zoom", (double) zoom.load(), nullptr);

    if (auto xml = state.createXml())
    {
        midi.writeTo (*xml, learnableIDs());
        copyXmlToBinary (*xml, destData);
    }
}

void RadiatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    midi.readFrom (xml.get(), learnableIDs());
    for (auto* tag : { "MIDI", "MIDIMAP", "UI" })          // MIDIMAP / UI: v1 projects
        if (auto* e = xml->getChildByName (tag))
        {
            if (String (tag) == "UI")
                zoom = (float) jlimit (0.5, 1.5, e->getDoubleAttribute ("scale", 1.0));
            xml->removeChildElement (e, true);
        }

    auto tree = ValueTree::fromXml (*xml);
    apvts.replaceState (tree);

    // replaceState can skip values that "look" unchanged; push every value so the state is exact
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            if (auto* v = apvts.getRawParameterValue (rp->paramID))
            {
                const float norm = rp->convertTo0to1 (v->load());
                if (std::abs (rp->getValue() - norm) > 1.0e-7f)
                    rp->setValueNotifyingHost (norm);
            }

    if (tree.hasProperty ("zoom"))
        zoom = (float) jlimit (0.5, 1.5, (double) tree.getProperty ("zoom"));
    presets->restore (tree.getProperty ("presetIndex", 0), tree.getProperty ("presetName", String()),
                      tree.getProperty ("presetDirty", false));
    resetMidiFeedback = true;   // the audio thread owns lastSent
}

//==============================================================================
AudioProcessorEditor* RadiatorProcessor::createEditor() { return new RadiatorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RadiatorProcessor(); }
