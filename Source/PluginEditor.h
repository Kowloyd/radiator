#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PedalLookAndFeel.h"

//==============================================================================
/** What every MIDI-learnable control needs from the editor. */
class LearnHost
{
public:
    virtual ~LearnHost() = default;
    virtual void showControlMenu (const juce::String& paramID, juce::Component& source) = 0;
    virtual bool isLearnMode() const = 0;
    virtual void learnClicked (const juce::String& paramID) = 0;     // control clicked while in learn mode
    virtual bool isLearning (const juce::String& paramID) const = 0; // waiting for MIDI for this control
    virtual bool isMapped (const juce::String& paramID) const = 0;
    virtual int  pulsePhase() const = 0;
};

/** Right-click → control menu; click in learn mode → arm learn. Returns true if consumed. */
bool interceptLearnClick (const juce::MouseEvent&, LearnHost&, const juce::String& paramID, juce::Component&);
void drawLearnState (juce::Graphics&, juce::Rectangle<float> area, LearnHost&, const juce::String& paramID);

//==============================================================================
class LearnSlider : public juce::Slider
{
public:
    LearnSlider (LearnHost& h, const juce::String& id) : host (h), paramID (id) {}
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    LearnHost& host;
    juce::String paramID;
    bool consumed = false;
};

/** Black rotary knob with its printed name and a fixed value read-out underneath. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID, const juce::String& name, bool small = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;

    LearnSlider slider;

private:
    LearnHost& host;
    juce::String paramID, name;
    bool small;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
/** Base for controls bound to one parameter through a ParameterAttachment. */
class ParamControl : public juce::Component
{
public:
    ParamControl (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID);
    void mouseDown (const juce::MouseEvent&) override;
    void paintOverChildren (juce::Graphics&) override;

protected:
    virtual void clicked (const juce::MouseEvent&) = 0;
    float value() const { return current; }
    void set (float denormalisedValue) { attachment->setValueAsCompleteGesture (denormalisedValue); }

    juce::RangedAudioParameter& param;
    LearnHost& host;
    juce::String paramID;

private:
    float current = 0.0f;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Row of buttons for a choice parameter (WAVE, RANGE). */
class Segmented : public ParamControl
{
public:
    Segmented (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID, juce::StringArray labels);
    void paint (juce::Graphics&) override;

private:
    void clicked (const juce::MouseEvent&) override;
    juce::StringArray labels;
};

/** Drop-down for a choice parameter (SHIFT 2X, OVERSAMPLING). */
class ChoiceBox : public ParamControl
{
public:
    ChoiceBox (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID, juce::String prefix = {});
    void paint (juce::Graphics&) override;

private:
    void clicked (const juce::MouseEvent&) override;
    juce::String prefix;
};

/** Metal bat toggle switch with a label on each side (FREE / SYNC, MONO / STEREO). */
class ToggleSwitch : public ParamControl
{
public:
    ToggleSwitch (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID,
                  juce::String offLabel, juce::String onLabel);
    void paint (juce::Graphics&) override;

private:
    void clicked (const juce::MouseEvent&) override;
    juce::String offLabel, onLabel;
};

/** Small latching push button with an LED (ENV TRIG, MIDI CARRIER, PITCH > MIDI, MIDI THRU). */
class PillSwitch : public ParamControl
{
public:
    PillSwitch (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID, juce::String label);
    void paint (juce::Graphics&) override;

private:
    void clicked (const juce::MouseEvent&) override;
    juce::String label;
};

/** Metal stomp footswitch with LED and label. ON is latching (bypass, inverted), TUNE is momentary. */
class FootSwitch : public ParamControl
{
public:
    FootSwitch (juce::AudioProcessorValueTreeState&, LearnHost&, const juce::String& paramID,
                juce::String label, juce::Colour led, bool inverted, bool momentary);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void clicked (const juce::MouseEvent&) override;
    juce::String label;
    juce::Colour led;
    bool inverted, momentary;
    bool pressed = false;
};

//==============================================================================
class Led : public juce::Component
{
public:
    explicit Led (juce::Colour c) : colour (c) { setInterceptsMouseClicks (false, false); }
    void setLevel (float v) { if (std::abs (v - level) > 0.004f) { level = v; repaint(); } }
    float getLevel() const { return level; }
    void paint (juce::Graphics&) override;

private:
    juce::Colour colour;
    float level = 0.0f;
};

/** Small machined push button (preset arrows, BANK, SAVE, MIDI SETUP, SIZE, RANDOM, TAP). */
class MetalButton : public juce::Button
{
public:
    explicit MetalButton (const juce::String& buttonText) : Button (buttonText) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

/** Round push button with an LED ring (MIDI LEARN). */
class LearnButton : public juce::Button
{
public:
    LearnButton() : Button ("MIDI LEARN") {}
    bool active = false;
    float glow = 0.0f;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
/** 8-step modulation pattern: draw with the mouse, shows the playing step. */
class StepView : public juce::Component
{
public:
    StepView (RadiatorProcessor&, LearnHost&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setCurrentStep (int s) { if (s != current) { current = s; repaint(); } }

private:
    int stepAt (float x) const;
    juce::Rectangle<float> plotArea() const;
    void setFromMouse (const juce::MouseEvent&);

    LearnHost& host;
    std::array<std::unique_ptr<juce::ParameterAttachment>, 8> atts;
    std::unique_ptr<juce::ParameterAttachment> numAtt;
    std::array<float, 8> values {};
    int numSteps = 8, current = 0, dragStep = -1;
};

//==============================================================================
/** Hardware-style preset display with BANK, arrows and SAVE. */
class PresetBar : public juce::Component
{
public:
    PresetBar (RadiatorProcessor&, PedalLookAndFeel&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick();
    void flash (const juce::String& message);

private:
    void showMenu();
    void saveAs();
    void quickSave();
    void rename (int index);
    void confirmDelete (int index);

    RadiatorProcessor& proc;
    PedalLookAndFeel& lnf;
    MetalButton bank { "BANK" }, prev { "<" }, next { ">" }, save { "SAVE" };
    juce::Rectangle<int> display;
    bool userBank = false;
    juce::String flashText;
    int flashFrames = 0, loadFlash = 0, lastSaved = 0, lastPreset = -1;
};

//==============================================================================
/** Lower centre display: carrier read-out and three pages of controls. */
class CentreDisplay : public juce::Component
{
public:
    CentreDisplay (RadiatorProcessor&, PedalLookAndFeel&, LearnHost&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick();

private:
    void setPage (int p);
    juce::Rectangle<float> tabArea (int i) const;

    RadiatorProcessor& proc;
    PedalLookAndFeel& lnf;
    int page = 0;

    // MOD page
    StepView steps;
    Knob numSteps;
    PillSwitch envTrig;
    MetalButton tap { "TAP" };
    // EXPRESSION page
    Knob expr, exFreq, exBlend, exTrack, exMix, exRate, exAmount, exFeedback;
    // I/O - MIDI page
    Knob inGain, outGain, glide;
    PillSwitch midiCarrier, pitchToMidi, midiThru;

    juce::String readout;
};

//==============================================================================
class MainPanel : public juce::Component, public LearnHost
{
public:
    static constexpr int baseW = 1100, baseH = 760;

    MainPanel (RadiatorProcessor&, PedalLookAndFeel&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();

    // LearnHost
    void showControlMenu (const juce::String& paramID, juce::Component& source) override;
    bool isLearnMode() const override { return learnMode; }
    void learnClicked (const juce::String& paramID) override;
    bool isLearning (const juce::String& paramID) const override;
    bool isMapped (const juce::String& paramID) const override;
    int  pulsePhase() const override { return pulse; }

    std::function<void (float)> onZoom;

private:
    void showMidiMenu();
    void showZoomMenu();
    void setLearnMode (bool);
    void drawSectionTitle (juce::Graphics&, juce::Rectangle<float> section, const juce::String& title);

    RadiatorProcessor& proc;
    PedalLookAndFeel& lnf;
    juce::Image logo, texture;

    Knob freq, blend, track, rate, division, amount, envSens, feedback, fbTime, loCut, hiCut, mix, spread;
    Segmented wave, range;
    ChoiceBox shift2x, oversample;
    ToggleSwitch sync, stereoMode;
    FootSwitch tuneSwitch, onSwitch;
    PresetBar presetBar;
    CentreDisplay centre;
    Led midiInLed { Palette::ledMidi }, midiOutLed { Palette::ledMidi };
    LearnButton learnButton;
    MetalButton midiButton { "MIDI SETUP" }, zoomButton { "SIZE 100%" }, randomButton { "RANDOM" };

    juce::Rectangle<float> carrierSec, modSec, shiftSec, filterSec, outSec;
    bool learnMode = false;
    uint32_t lastIn = 0, lastOut = 0;
    int pulse = 0, lastLearn = -2, lastRange = -1;
};

//==============================================================================
class RadiatorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RadiatorEditor (RadiatorProcessor&);
    ~RadiatorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { panel.tick(); }
    void applyZoom (float z);

    RadiatorProcessor& proc;
    PedalLookAndFeel lnf;
    MainPanel panel;
    // Deliberately no TooltipWindow: tooltips were the text that popped up over the knobs.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RadiatorEditor)
};
