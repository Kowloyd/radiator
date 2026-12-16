#include "PluginEditor.h"

using namespace juce;
using namespace RadColours;

static String noteName (double hz)
{
    if (hz <= 0.0) return "---";
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double m = rad::hzToMidi (hz);
    const int n = (int) std::round (m);
    const int cents = (int) std::round ((m - n) * 100.0);
    String s = String (names[((n % 12) + 12) % 12]) + String (n / 12 - 1);
    if (cents != 0) s << (cents > 0 ? " +" : " ") << cents << "c";
    return s;
}

//==============================================================================
Knob::Knob (RadiatorEditor& ed, const String& id, const String& title, bool bipolar) : paramID (id)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 18);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.setTooltip (title + "  (right-click: MIDI learn, double-click: default)");
    addAndMakeVisible (slider);

    label.setText (title, dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (ed.apvts, id, slider);
    if (auto* p = ed.apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));

    slider.onRightClick = [&ed, this] { ed.showLearnMenu (paramID, &slider); };
}

void Knob::resized()
{
    auto r = getLocalBounds();
    const bool small = getWidth() < 70;
    label.setFont (RadiatorLookAndFeel::font (small ? 10.5f : 12.5f, true));
    label.setBounds (r.removeFromTop (small ? 14 : 17));
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, getWidth(), small ? 15 : 18);
    slider.setBounds (r);
}

//==============================================================================
ToggleSwitch::ToggleSwitch (RadiatorEditor& ed, const String& id, const String& text) : paramID (id)
{
    button.setButtonText (text);
    button.setClickingTogglesState (true);
    addAndMakeVisible (button);
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (ed.apvts, id, button);
    button.onRightClick = [&ed, this] { ed.showLearnMenu (paramID, &button); };
}

//==============================================================================
ChoiceButtons::ChoiceButtons (RadiatorEditor& ed, const String& id, const StringArray& names, int nRows)
    : paramID (id), rows (nRows)
{
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new LearnButton (names[i]));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { if (attachment) attachment->setValueAsCompleteGesture ((float) i); };
        b->onRightClick = [&ed, this, b] { ed.showLearnMenu (paramID, b); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<ParameterAttachment> (*ed.apvts.getParameter (id), [this] (float v)
    {
        const int sel = roundToInt (v);
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == sel, dontSendNotification);
    }, nullptr);
    attachment->sendInitialUpdate();
}

void ChoiceButtons::resized()
{
    const int perRow = (buttons.size() + rows - 1) / rows;
    const int gap = 4;
    const int h = (getHeight() - gap * (rows - 1)) / rows;
    const int w = (getWidth() - gap * (perRow - 1)) / perRow;
    for (int i = 0; i < buttons.size(); ++i)
    {
        const int row = i / perRow, col = i % perRow;
        buttons[i]->setBounds (col * (w + gap), row * (h + gap), w, h);
    }
}

//==============================================================================
Footswitch::Footswitch (const String& name, bool ledOff, bool mom)
    : Button (name), ledWhenOff (ledOff), momentary (mom)
{
    setClickingTogglesState (! momentary);
}

bool Footswitch::ledLit() const
{
    if (momentary) return isDown();
    return ledWhenOff ? ! getToggleState() : getToggleState();
}

void Footswitch::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { rc = true; if (onRightClick) onRightClick(); return; }
    rc = false;
    Button::mouseDown (e);
    if (momentary && onMomentary) onMomentary (true);
    repaint();
}

void Footswitch::mouseUp (const MouseEvent& e)
{
    if (rc) { rc = false; return; }
    Button::mouseUp (e);
    if (momentary && onMomentary) onMomentary (false);
    repaint();
}

void Footswitch::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    // LED
    auto led = Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getCentreX(), r.getY() + 12.0f });
    const bool lit = ledLit() || (momentary && down);
    const Colour lc = momentary ? orange : ledRed;
    if (lit)
    {
        g.setColour (lc.withAlpha (0.25f));
        g.fillEllipse (led.expanded (6.0f));
    }
    g.setColour (lit ? lc : lc.darker (2.2f));
    g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (led, 1.0f);

    // chrome footswitch
    const float d = jmin (r.getWidth() - 8.0f, 56.0f);
    auto sw = Rectangle<float> (d, d).withCentre ({ r.getCentreX(), r.getCentreY() + 6.0f });
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (sw.translated (0.0f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xffd9d9d9), sw.getX(), sw.getY(), Colour (0xff5a5f63), sw.getRight(), sw.getBottom(), false));
    g.fillEllipse (sw);
    auto inner = sw.reduced (d * 0.16f + (down ? 1.5f : 0.0f));
    g.setGradientFill (ColourGradient (Colour (0xff8d9296), inner.getX(), inner.getBottom(), Colour (0xfff2f2f2), inner.getRight(), inner.getY(), false));
    g.fillEllipse (inner);
    if (over) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillEllipse (sw); }

    g.setColour (pearl);
    g.setFont (RadiatorLookAndFeel::font (12.5f, true));
    g.drawText (getName(), r.removeFromBottom (18.0f), Justification::centred);
}

//==============================================================================
StepSequencer::StepSequencer (RadiatorEditor& ed) : editor (ed)
{
    for (int i = 0; i < 8; ++i)
    {
        params[(size_t) i] = ed.apvts.getParameter (ID::step (i));
        atts[(size_t) i] = std::make_unique<ParameterAttachment> (*params[(size_t) i], [this, i] (float v)
        {
            values[(size_t) i] = v * 0.01f;
            repaint();
        }, nullptr);
        atts[(size_t) i]->sendInitialUpdate();
    }
    numAtt = std::make_unique<ParameterAttachment> (*ed.apvts.getParameter (ID::numSteps), [this] (float v)
    {
        numSteps = jlimit (1, 8, roundToInt (v));
        repaint();
    }, nullptr);
    numAtt->sendInitialUpdate();
    setTooltip ("Draw the 8-step pattern. Right-click a step for MIDI learn.");
}

int StepSequencer::stepAt (float x) const
{
    return jlimit (0, 7, (int) (x / (getWidth() / 8.0f)));
}

void StepSequencer::setFromMouse (const MouseEvent& e)
{
    const int s = stepAt ((float) e.x);
    if (s != dragStep)
    {
        if (dragStep >= 0) atts[(size_t) dragStep]->endGesture();
        dragStep = s;
        atts[(size_t) s]->beginGesture();
    }
    const float v = jlimit (-1.0f, 1.0f, 1.0f - 2.0f * (float) e.y / (float) getHeight());
    // snaps to 1/8 steps; hold SHIFT for fine (unquantised) values
    const float val = e.mods.isShiftDown() ? v * 100.0f : std::round (v * 8.0f) * 12.5f;
    atts[(size_t) s]->setValueAsPartOfGesture (val);
}

void StepSequencer::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        editor.showLearnMenu (ID::step (stepAt ((float) e.x)), this);
        return;
    }
    dragStep = -1;
    setFromMouse (e);
}

void StepSequencer::mouseDrag (const MouseEvent& e) { if (! e.mods.isPopupMenu()) setFromMouse (e); }

void StepSequencer::mouseUp (const MouseEvent&)
{
    if (dragStep >= 0) atts[(size_t) dragStep]->endGesture();
    dragStep = -1;
}

void StepSequencer::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (lcd);
    g.fillRoundedRectangle (r, 5.0f);
    const float mid = r.getCentreY();
    g.setColour (anthraciteLite);
    g.drawHorizontalLine ((int) mid, r.getX() + 4.0f, r.getRight() - 4.0f);

    const float w = r.getWidth() / 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        auto col = Rectangle<float> (r.getX() + i * w, r.getY(), w, r.getHeight()).reduced (5.0f, 8.0f);
        const bool active = i < numSteps;
        const float v = values[(size_t) i];
        const float y = mid - v * (col.getHeight() * 0.5f);
        auto bar = Rectangle<float>::leftTopRightBottom (col.getX(), jmin (y, mid), col.getRight(), jmax (y, mid));
        if (bar.getHeight() < 2.0f) bar = bar.withSizeKeepingCentre (bar.getWidth(), 2.0f);
        Colour c = active ? orange : orangeDim.darker (0.6f);
        if (i == current && active) c = c.brighter (0.45f);
        g.setColour (c.withAlpha (active ? 0.95f : 0.5f));
        g.fillRoundedRectangle (bar, 2.0f);

        // step LED
        g.setColour (i == current && active ? ledRed : anthraciteLite);
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ col.getCentreX(), r.getBottom() - 5.0f }));
        g.setColour (pearlDim);
        g.setFont (RadiatorLookAndFeel::font (10.0f, true));
        g.drawText (String (i + 1), Rectangle<float> (col.getX(), r.getY() + 1.0f, col.getWidth(), 10.0f), Justification::centred);
    }
}

//==============================================================================
void Display::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (lcd);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colours::black);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.5f);

    auto& ap = proc.apvts;
    const float carrier = proc.carrierHz.load();
    const float det = proc.detectedHz.load();
    const int wave = (int) ap.getRawParameterValue (ID::wave)->load();
    const bool sync = ap.getRawParameterValue (ID::sync)->load() > 0.5f;
    const int div = (int) ap.getRawParameterValue (ID::syncDiv)->load();
    const float rate = ap.getRawParameterValue (ID::rate)->load();
    const float bpm = proc.hostBpm.load();

    Font mono (FontOptions (Font::getDefaultMonospacedFontName(), 13.5f, Font::bold));
    g.setFont (mono);
    auto area = r.reduced (10.0f, 8.0f);
    auto line = [&] (const String& left, const String& right, Colour c = orange)
    {
        auto row = area.removeFromTop (19.0f);
        g.setColour (pearlDim);
        g.drawText (left, row, Justification::centredLeft);
        g.setColour (c);
        g.drawText (right, row.withTrimmedLeft (70.0f), Justification::centredLeft);
    };

    line ("CARRIER", formatHz (carrier) + "  " + noteName (carrier));
    line ("INPUT", det > 0.0f ? formatHz (det) + "  " + noteName (det) : String ("---"));
    line ("MOD", Choices::wave[wave] + "  " + (sync ? Choices::syncDiv[div] + " SYNC" : formatHz (rate)));
    line ("TEMPO", String (bpm, 1) + " BPM");
    const int cc = proc.lastCCnumber.load();
    const int note = proc.lastMidiNote.load();
    line ("MIDI", (cc >= 0 ? "CC" + String (cc) + "=" + String (proc.lastCCvalue.load()) : String ("--"))
                  + "  " + (note >= 0 ? noteName (rad::midiToHz (note)) : String ("")));
    line ("LATENCY", String (proc.getLatencySamples()) + " smp");

    // meters
    area.removeFromTop (6.0f);
    auto meter = [&] (const String& name, float lvl)
    {
        auto row = area.removeFromTop (14.0f);
        g.setColour (pearlDim);
        g.drawText (name, row.removeFromLeft (36.0f), Justification::centredLeft);
        auto bar = row.reduced (0.0f, 3.0f);
        g.setColour (anthraciteDark);
        g.fillRoundedRectangle (bar, 2.0f);
        const float db = Decibels::gainToDecibels (lvl, -60.0f);
        const float frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1.0f ? ledRed : orange);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac), 2.0f);
        area.removeFromTop (3.0f);
    };
    meter ("IN", proc.inputLevel.load());
    meter ("OUT", proc.outputLevel.load());

    // status line
    g.setColour (pearl);
    g.setFont (RadiatorLookAndFeel::font (11.5f, true));
    g.drawFittedText (statusLine, r.reduced (10.0f, 6.0f).removeFromBottom (30.0f).toNearestInt(), Justification::centredLeft, 2);
}

//==============================================================================
void Panel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (anthracite.brighter (0.06f), 0, 0, anthracite.darker (0.18f), 0, r.getBottom(), false));
    g.fillAll();

    // brushed texture
    Random rng (7016);
    for (int y = 0; y < getHeight(); y += 2)
    {
        g.setColour (Colours::white.withAlpha (rng.nextFloat() * 0.018f));
        g.drawHorizontalLine (y, 0.0f, r.getRight());
    }

    // header
    auto header = r.removeFromTop (62.0f);
    g.setColour (anthraciteDark.withAlpha (0.85f));
    g.fillRect (header);
    g.setColour (orange);
    g.fillRect (header.removeFromBottom (2.0f));

    // brand logo (transparent PNG, embedded as binary data)
    if (logo.isNull())
        logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    if (logo.isValid())
        g.drawImage (logo, Rectangle<float> (16.0f, 9.0f, 60.0f, 44.0f), RectanglePlacement::centred);

    g.setColour (pearl);
    g.setFont (RadiatorLookAndFeel::font (32.0f, true).withExtraKerningFactor (0.22f));
    g.drawText ("RADIATOR", Rectangle<float> (86.0f, 6.0f, 280.0f, 36.0f), Justification::centredLeft);
    g.setColour (pearlDim);
    g.setFont (RadiatorLookAndFeel::font (10.5f, true).withExtraKerningFactor (0.12f));
    g.drawText ("RING MODULATOR  /  FREQUENCY SHIFTER", Rectangle<float> (88.0f, 40.0f, 300.0f, 14.0f), Justification::centredLeft);

    // sections
    for (auto& s : sections)
    {
        auto sr = s.r.toFloat();
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (sr.translated (0.0f, 2.0f), 8.0f);
        g.setColour (sectionFill);
        g.fillRoundedRectangle (sr, 8.0f);
        g.setColour (anthraciteLite);
        g.drawRoundedRectangle (sr.reduced (0.5f), 8.0f, 1.0f);

        if (s.title.isEmpty()) continue;
        g.setColour (orange);
        g.fillRoundedRectangle (sr.getX() + 12.0f, sr.getY() + 9.0f, 3.0f, 11.0f, 1.0f);
        g.setColour (pearl);
        g.setFont (RadiatorLookAndFeel::font (11.5f, true).withExtraKerningFactor (0.1f));
        g.drawText (s.title, Rectangle<float> (sr.getX() + 20.0f, sr.getY() + 6.0f, sr.getWidth() - 30.0f, 17.0f), Justification::centredLeft);
    }

    // screws
    auto screw = [&] (float x, float y)
    {
        auto c = Rectangle<float> (10.0f, 10.0f).withCentre ({ x, y });
        g.setGradientFill (ColourGradient (Colour (0xffb8b8b8), c.getX(), c.getY(), Colour (0xff4a4a4a), c.getRight(), c.getBottom(), false));
        g.fillEllipse (c);
        g.setColour (Colour (0xff2a2a2a));
        g.drawLine (c.getX() + 2.0f, c.getCentreY(), c.getRight() - 2.0f, c.getCentreY(), 1.4f);
    };
    screw (8.0f, (float) getHeight() - 8.0f);
    screw ((float) getWidth() - 8.0f, (float) getHeight() - 8.0f);
}

//==============================================================================
RadiatorEditor::RadiatorEditor (RadiatorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), apvts (p.apvts),
      freq (*this, ID::freq, "FREQ"), blend (*this, ID::blend, "RING MOD / FREQ SHIFT", true),
      track (*this, ID::track, "TRACK", true), mix (*this, ID::mix, "MIX"),
      feedback (*this, ID::feedback, "FEEDBACK"), fbTime (*this, ID::fbTime, "FB TIME"),
      stereo (*this, ID::stereo, "STEREO"),
      range (*this, ID::range, Choices::range), shift2x (*this, ID::shift2x, Choices::shift2x),
      rate (*this, ID::rate, "RATE"), amount (*this, ID::amount, "AMOUNT"),
      envSens (*this, ID::envSens, "ENV SENS"), numSteps (*this, ID::numSteps, "STEPS"),
      wave (*this, ID::wave, Choices::wave, 2),
      sync (*this, ID::sync, "SYNC"), envTrig (*this, ID::envTrig, "ENV TRIG"),
      stepSeq (*this),
      midiCarrier (*this, ID::midiCarrier, "MIDI CARRIER"), midiThru (*this, ID::midiThru, "MIDI THRU"),
      pitchToMidi (*this, ID::pitchToMidi, "PITCH > MIDI"),
      glide (*this, ID::glide, "GLIDE"),
      expr (*this, ID::expr, "EXPRESSION"),
      exFreq (*this, ID::exFreq, "FREQ", true), exBlend (*this, ID::exBlend, "BLEND", true),
      exTrack (*this, ID::exTrack, "TRACK", true), exMix (*this, ID::exMix, "MIX", true),
      exRate (*this, ID::exRate, "RATE", true), exAmount (*this, ID::exAmount, "AMT", true),
      exFeedback (*this, ID::exFeedback, "FB", true),
      inGain (*this, ID::inGain, "INPUT", true), outGain (*this, ID::outGain, "OUTPUT", true),
      display (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (panel);

    for (auto* c : std::initializer_list<Component*> {
             &prevBtn, &nextBtn, &saveBtn, &deleteBtn, &folderBtn, &randomBtn, &presetBox, &sizeBox, &sizeLabel,
             &freq, &blend, &track, &mix, &feedback, &fbTime, &stereo, &range, &shift2x, &rangeLbl, &shiftLbl,
             &rate, &amount, &envSens, &numSteps, &wave, &sync, &envTrig, &divBox, &tapBtn, &stepSeq,
             &midiCarrier, &midiThru, &pitchToMidi, &glide, &expr, &exFreq, &exBlend, &exTrack, &exMix, &exRate,
             &exAmount, &exFeedback, &inGain, &outGain, &osBox, &osLbl, &tuneSwitch, &bypassSwitch, &display })
        panel.addAndMakeVisible (c);
    sendLookAndFeelChange();   // make sure every child (incl. slider text boxes) uses the RADIATOR look

    // ---------------- header
    randomBtn.getProperties().set ("accent", true);
    randomBtn.setTooltip ("Randomise every pedal function");
    randomBtn.onClick = [this] { proc.presets.randomise(); refreshPresetBox(); };
    prevBtn.onClick = [this]
    {
        const int n = proc.presets.getNumTotal();
        const int i = proc.presets.getCurrentIndex();
        proc.presets.loadPreset (i <= 0 ? n - 1 : i - 1);
        refreshPresetBox();
    };
    nextBtn.onClick = [this]
    {
        const int n = proc.presets.getNumTotal();
        const int i = proc.presets.getCurrentIndex();
        proc.presets.loadPreset (i < 0 || i >= n - 1 ? 0 : i + 1);
        refreshPresetBox();
    };
    saveBtn.onClick = [this] { savePresetDialog(); };
    deleteBtn.onClick = [this] { deletePreset(); };
    folderBtn.setTooltip ("Open user preset folder");
    folderBtn.onClick = [] { auto f = PresetManager::getUserPresetFolder(); f.createDirectory(); f.startAsProcess(); };
    presetBox.setTextWhenNothingSelected ("Init");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id - 1 != proc.presets.getCurrentIndex())
            proc.presets.loadPreset (id - 1);
        lastPresetName = proc.presets.getCurrentName();
    };

    sizeLabel.setText ("SIZE", dontSendNotification);
    sizeLabel.setJustificationType (Justification::centredRight);
    for (int i = 0; i <= 10; ++i)
    {
        const int pct = i * 10 - 50;
        sizeBox.addItem ((pct > 0 ? "+" : "") + String (pct) + "%", i + 1);
    }
    sizeBox.onChange = [this] { applyScale (0.5f + (sizeBox.getSelectedId() - 1) * 0.1f); };

    // ---------------- carrier
    rangeLbl.setText ("RANGE", dontSendNotification);
    shiftLbl.setText ("SHIFT 2X", dontSendNotification);
    for (auto* l : { &rangeLbl, &shiftLbl, &osLbl })
    {
        l->setJustificationType (Justification::centredLeft);
        l->setFont (RadiatorLookAndFeel::font (12.0f, true));
    }
    freq.slider.textFromValueFunction = [this] (double v)
    {
        const int rg = (int) apvts.getRawParameterValue (ID::range)->load();
        if (rg == 0) return formatHz ((float) v * 0.01f);
        if (rg == 2) return noteName (rad::midiToHz (std::round (rad::hzToMidi (v))));
        return formatHz ((float) v);
    };
    freq.slider.updateText();

    // ---------------- modulation
    divBox.addItemList (Choices::syncDiv, 1);
    divAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ID::syncDiv, divBox);
    tapBtn.setTooltip ("Tap tempo for the modulation rate");
    tapBtn.onClick = [this] { proc.tapTempo(); };
    tapBtn.onRightClick = [this] { showLearnMenu (ID::rate, &tapBtn); };

    // ---------------- io
    osLbl.setText ("OS", dontSendNotification);
    osBox.addItemList (Choices::oversample, 1);
    osBox.setTooltip ("Oversampling: OFF = zero latency, 2x/4x = less aliasing (few samples latency, auto-compensated)");
    osAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ID::oversample, osBox);

    // ---------------- footswitches
    bypassAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, ID::bypass, bypassSwitch);
    bypassSwitch.onRightClick = [this] { showLearnMenu (ID::bypass, &bypassSwitch); };
    tuneAtt = std::make_unique<ParameterAttachment> (*apvts.getParameter (ID::tune), [this] (float) { tuneSwitch.repaint(); }, nullptr);
    tuneSwitch.onMomentary = [this] (bool down) { tuneAtt->setValueAsCompleteGesture (down ? 1.0f : 0.0f); };
    tuneSwitch.onRightClick = [this] { showLearnMenu (ID::tune, &tuneSwitch); };
    tuneSwitch.setTooltip ("Push-to-tune: hold and play a note, the carrier locks to it");

    panel.sections = {
        { { 16, 72, 560, 268 },   "CARRIER" },
        { { 586, 72, 220, 268 },  "FEEDBACK  /  STEREO" },
        { { 816, 72, 268, 268 },  "MONITOR" },
        { { 16, 350, 640, 230 },  "MODULATION" },
        { { 666, 350, 418, 230 }, "STEP MODULATOR" },
        { { 16, 590, 250, 158 },  "MIDI" },
        { { 276, 590, 470, 158 }, "EXPRESSION PEDAL" },
        { { 756, 590, 160, 158 }, "I/O" },
        { { 926, 590, 158, 158 }, "" },
    };

    refreshPresetBox();
    const float s = proc.uiScale.load();
    sizeBox.setSelectedId (jlimit (1, 11, roundToInt ((s - 0.5f) / 0.1f) + 1), dontSendNotification);
    applyScale (s);
    startTimerHz (30);
}

RadiatorEditor::~RadiatorEditor()
{
    stopTimer();
    proc.cancelMidiLearn();
    if (alert) alert->setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void RadiatorEditor::applyScale (float s)
{
    s = jlimit (0.5f, 1.5f, s);
    proc.uiScale.store (s);
    panel.setTransform (AffineTransform::scale (s));
    setSize (roundToInt (baseW * s), roundToInt (baseH * s));
}

void RadiatorEditor::resized()
{
    panel.setBounds (0, 0, baseW, baseH);
    layout();
}

void RadiatorEditor::layout()
{
    // header
    prevBtn.setBounds (370, 16, 28, 30);
    presetBox.setBounds (402, 16, 250, 30);
    nextBtn.setBounds (656, 16, 28, 30);
    saveBtn.setBounds (690, 16, 54, 30);
    deleteBtn.setBounds (748, 16, 44, 30);
    folderBtn.setBounds (796, 16, 32, 30);
    randomBtn.setBounds (840, 16, 100, 30);
    sizeLabel.setBounds (944, 16, 44, 30);
    sizeBox.setBounds (990, 16, 94, 30);

    // carrier
    freq.setBounds (28, 96, 124, 156);
    blend.setBounds (162, 96, 140, 156);
    track.setBounds (306, 96, 124, 156);
    mix.setBounds (440, 96, 124, 156);
    rangeLbl.setBounds (28, 258, 200, 18);
    range.setBounds (30, 278, 250, 32);
    shiftLbl.setBounds (298, 258, 200, 18);
    shift2x.setBounds (300, 278, 262, 32);

    // feedback / stereo
    feedback.setBounds (594, 96, 102, 120);
    fbTime.setBounds (698, 96, 102, 120);
    stereo.setBounds (646, 214, 102, 120);

    display.setBounds (828, 98, 244, 230);

    // modulation
    rate.setBounds (28, 378, 100, 128);
    amount.setBounds (130, 378, 100, 128);
    envSens.setBounds (232, 378, 100, 128);
    wave.setBounds (344, 382, 300, 64);
    sync.setBounds (344, 456, 64, 30);
    divBox.setBounds (412, 456, 82, 30);
    tapBtn.setBounds (498, 456, 56, 30);
    envTrig.setBounds (558, 456, 86, 30);

    // steps
    stepSeq.setBounds (678, 378, 300, 188);
    numSteps.setBounds (986, 400, 90, 120);

    // midi
    midiCarrier.setBounds (28, 618, 116, 28);
    midiThru.setBounds (28, 652, 116, 28);
    pitchToMidi.setBounds (28, 686, 116, 28);
    glide.setBounds (152, 614, 104, 118);

    // expression
    expr.setBounds (286, 614, 84, 118);
    {
        Knob* ex[] = { &exFreq, &exBlend, &exTrack, &exMix, &exRate, &exAmount, &exFeedback };
        for (int i = 0; i < 7; ++i)
            ex[i]->setBounds (374 + i * 53, 622, 54, 106);
    }

    // io
    inGain.setBounds (762, 614, 74, 96);
    outGain.setBounds (836, 614, 74, 96);
    osLbl.setBounds (764, 714, 30, 24);
    osBox.setBounds (794, 714, 116, 24);

    // footswitches
    tuneSwitch.setBounds (934, 598, 70, 144);
    bypassSwitch.setBounds (1008, 598, 70, 144);
}

//==============================================================================
void RadiatorEditor::refreshPresetBox()
{
    auto& pm = proc.presets;
    pm.rescanUserPresets();
    presetBox.clear (dontSendNotification);

    const auto& fac = PresetManager::getFactoryPresets();
    String lastCat;
    for (int i = 0; i < (int) fac.size(); ++i)
    {
        if (fac[(size_t) i].category != lastCat)
        {
            lastCat = fac[(size_t) i].category;
            presetBox.addSectionHeading (lastCat.toUpperCase() + (lastCat == "Classic" ? "  (pedal sounds)" : "  (originals)"));
        }
        presetBox.addItem (String (i + 1).paddedLeft ('0', 2) + "  " + fac[(size_t) i].name, i + 1);
    }
    const auto names = pm.getAllPresetNames();
    if (names.size() > pm.getNumFactory())
    {
        presetBox.addSectionHeading ("USER");
        for (int i = pm.getNumFactory(); i < names.size(); ++i)
            presetBox.addItem ("U  " + names[i], i + 1);
    }

    const int cur = pm.getCurrentIndex();
    if (cur >= 0 && cur < pm.getNumTotal())
        presetBox.setSelectedId (cur + 1, dontSendNotification);
    else
        presetBox.setText (pm.getCurrentName(), dontSendNotification);

    deleteBtn.setEnabled (pm.isUserIndex (cur) && cur >= 0);
    lastPresetName = pm.getCurrentName();
    lastPresetCount = pm.getNumTotal();
}

void RadiatorEditor::savePresetDialog()
{
    alert = std::make_unique<AlertWindow> ("SAVE PRESET", "Preset name:", MessageBoxIconType::NoIcon, this);
    alert->setLookAndFeel (&laf);
    const auto cur = proc.presets.getCurrentName();
    alert->addTextEditor ("name", cur == "Random" || cur == "Init" ? String ("My Preset") : cur);
    alert->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey));
    alert->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));

    SafePointer<RadiatorEditor> safe (this);
    alert->enterModalState (true, ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr || safe->alert == nullptr) return;
        if (result == 1)
        {
            const auto name = safe->alert->getTextEditorContents ("name");
            safe->proc.presets.saveUserPreset (name);
            safe->refreshPresetBox();
        }
        MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->alert.reset(); } });
    }), false);
}

void RadiatorEditor::deletePreset()
{
    auto& pm = proc.presets;
    const int cur = pm.getCurrentIndex();
    if (! pm.isUserIndex (cur)) return;

    SafePointer<RadiatorEditor> safe (this);
    AlertWindow::showOkCancelBox (MessageBoxIconType::WarningIcon, "DELETE PRESET",
                                  "Delete user preset \"" + pm.getCurrentName() + "\"?", "DELETE", "CANCEL", this,
                                  ModalCallbackFunction::create ([safe, cur] (int r)
                                  {
                                      if (safe == nullptr || r != 1) return;
                                      safe->proc.presets.deleteUserPreset (cur);
                                      safe->refreshPresetBox();
                                  }));
}

//==============================================================================
void RadiatorEditor::showLearnMenu (const String& paramID, Component* target)
{
    auto* param = apvts.getParameter (paramID);
    if (param == nullptr) return;
    const int cc = proc.getMidiCC (paramID);

    PopupMenu m;
    m.addSectionHeader (param->getName (40) + (cc >= 0 ? "   [CC " + String (cc) + "]" : String()));
    m.addItem (1, "MIDI Learn  (move a controller)");
    m.addItem (2, cc >= 0 ? "Clear MIDI mapping (CC " + String (cc) + ")" : "Clear MIDI mapping", cc >= 0);
    m.addItem (3, "Reset to default");
    m.addSeparator();
    m.addItem (4, "Clear ALL MIDI mappings");

    SafePointer<RadiatorEditor> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [safe, paramID] (int r)
    {
        if (safe == nullptr) return;
        auto& pr = safe->proc;
        switch (r)
        {
            case 1: pr.startMidiLearn (paramID); break;
            case 2: pr.clearMidiMapping (paramID); break;
            case 3:
                if (auto* p = safe->apvts.getParameter (paramID))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->getDefaultValue());
                    p->endChangeGesture();
                }
                break;
            case 4: pr.clearAllMidiMappings(); break;
            default: break;
        }
    });
}

//==============================================================================
void RadiatorEditor::timerCallback()
{
    // preset name may change from host program change / MIDI PC / random
    if (proc.presets.getCurrentName() != lastPresetName || proc.presets.getNumTotal() != lastPresetCount)
        refreshPresetBox();

    const int rg = (int) apvts.getRawParameterValue (ID::range)->load();
    if (rg != lastRange) { lastRange = rg; freq.slider.updateText(); }

    stepSeq.setCurrentStep (proc.currentStep.load());

    const auto learning = proc.getLearningParamID();
    display.statusLine = learning.isNotEmpty()
        ? "MIDI LEARN: " + learning + "  -  move a knob on your controller"
        : String ("Right-click any control for MIDI Learn");
    display.repaint();
    tuneSwitch.repaint();
}
