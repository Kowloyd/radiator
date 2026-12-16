#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

//==============================================================================
/** Adds right-click (MIDI learn menu) to any JUCE component without disturbing
    its normal left-click behaviour. */
template <class Base>
class Learnable : public Base
{
public:
    using Base::Base;
    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { rc = true; if (onRightClick) onRightClick(); return; }
        rc = false;
        Base::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! rc) Base::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (rc) { rc = false; return; } Base::mouseUp (e); }

private:
    bool rc = false;
};

using LearnSlider = Learnable<juce::Slider>;
using LearnButton = Learnable<juce::TextButton>;

class RadiatorEditor;

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (RadiatorEditor& ed, const juce::String& paramID, const juce::String& title, bool bipolar = false);
    void resized() override;

    LearnSlider slider;
    juce::Label label;
    juce::String paramID;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class ToggleSwitch : public juce::Component
{
public:
    ToggleSwitch (RadiatorEditor& ed, const juce::String& paramID, const juce::String& text);
    void resized() override { button.setBounds (getLocalBounds()); }

    LearnButton button;
    juce::String paramID;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
/** Segmented selector for a choice parameter (RANGE, SHIFT 2X, WAVE) */
class ChoiceButtons : public juce::Component
{
public:
    ChoiceButtons (RadiatorEditor& ed, const juce::String& paramID, const juce::StringArray& names, int rows = 1);
    void resized() override;

    juce::String paramID;
    juce::OwnedArray<LearnButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int rows = 1;
};

//==============================================================================
/** Stomp footswitch with LED */
class Footswitch : public juce::Button
{
public:
    Footswitch (const juce::String& name, bool ledWhenOff, bool momentary);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    std::function<void()> onRightClick;
    std::function<void (bool)> onMomentary;
    bool ledLit() const;

private:
    bool ledWhenOff, momentary, rc = false;
};

//==============================================================================
class StepSequencer : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepSequencer (RadiatorEditor& ed);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setCurrentStep (int s) { if (s != current) { current = s; repaint(); } }

private:
    int stepAt (float x) const;
    void setFromMouse (const juce::MouseEvent&);
    RadiatorEditor& editor;
    std::array<juce::RangedAudioParameter*, 8> params {};
    std::array<std::unique_ptr<juce::ParameterAttachment>, 8> atts;
    std::unique_ptr<juce::ParameterAttachment> numAtt;
    std::array<float, 8> values {};
    int numSteps = 8, current = 0, dragStep = -1;
};

//==============================================================================
class Display : public juce::Component
{
public:
    explicit Display (RadiatorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    juce::String statusLine;
private:
    RadiatorProcessor& proc;
};

//==============================================================================
class Panel : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    struct Section { juce::Rectangle<int> r; juce::String title; };
    std::vector<Section> sections;
    juce::Image logo;
};

//==============================================================================
class RadiatorEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit RadiatorEditor (RadiatorProcessor&);
    ~RadiatorEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    void showLearnMenu (const juce::String& paramID, juce::Component* target);

    RadiatorProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;

    static constexpr int baseW = 1100, baseH = 760;

private:
    void timerCallback() override;
    void layout();
    void applyScale (float s);
    void refreshPresetBox();
    void savePresetDialog();
    void deletePreset();

    RadiatorLookAndFeel laf;
    Panel panel;
    juce::TooltipWindow tooltips { &panel, 700 };

    // header
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, deleteBtn { "DEL" }, randomBtn { "RANDOM" }, folderBtn { "..." };
    juce::ComboBox presetBox, sizeBox;
    juce::Label sizeLabel;

    // carrier
    Knob freq, blend, track, mix, feedback, fbTime, stereo;
    ChoiceButtons range, shift2x;
    juce::Label rangeLbl, shiftLbl;

    // modulation
    Knob rate, amount, envSens, numSteps;
    ChoiceButtons wave;
    ToggleSwitch sync, envTrig;
    juce::ComboBox divBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAtt;
    LearnButton tapBtn { "TAP" };
    StepSequencer stepSeq;

    // midi / expression / io
    ToggleSwitch midiCarrier, midiThru, pitchToMidi;
    Knob glide;
    Knob expr, exFreq, exBlend, exTrack, exMix, exRate, exAmount, exFeedback;
    Knob inGain, outGain;
    juce::ComboBox osBox;
    juce::Label osLbl;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;

    Footswitch tuneSwitch { "TUNE", false, true }, bypassSwitch { "ON", true, false };
    std::unique_ptr<juce::ParameterAttachment> tuneAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    Display display;
    std::unique_ptr<juce::AlertWindow> alert;

    juce::String lastPresetName;
    int lastRange = -1;
    int lastPresetCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RadiatorEditor)
};
