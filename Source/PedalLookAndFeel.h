#pragma once

#include <JuceHeader.h>

/** RADIATOR palette: dark petrol aluminium, cashmere print, latte accent, black knobs. */
namespace Palette
{
    const juce::Colour petrol      { 0xff24545d };   // main colour
    const juce::Colour bodyTop     { 0xff2b616b };
    const juce::Colour bodyBottom  { 0xff1c454d };
    const juce::Colour petrolDeep  { 0xff102c32 };   // inset wells
    const juce::Colour cashmere    { 0xffe8dcc8 };   // silkscreen print
    const juce::Colour cashmereDim { 0x99e8dcc8 };
    const juce::Colour taupe       { 0xffbfae99 };   // value read-outs
    const juce::Colour taupeDark   { 0xff8b7d6b };
    const juce::Colour accent      { 0xffd9bf9f };   // latte (selected states, MIDI learn)
    const juce::Colour ink         { 0xff0b0b0b };   // title / logo
    const juce::Colour ledOn       { 0xffff4d2e };
    const juce::Colour ledTune     { 0xffffc36b };
    const juce::Colour ledMidi     { 0xffd9bf9f };
}

//==============================================================================
class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();

    juce::Font labelFont (float height) const;     // Inter SemiBold, spaced
    juce::Font valueFont (float height) const;     // Inter Medium
    juce::Font brandBold (float height) const;     // Montserrat ExtraBold
    juce::Font brandRegular (float height) const;  // Montserrat Regular
    juce::Font brandSemi (float height) const;     // Montserrat SemiBold

    juce::Font getPopupMenuFont() override;
    juce::Font getAlertWindowMessageFont() override { return valueFont (14.0f); }
    juce::Font getAlertWindowTitleFont() override   { return brandSemi (16.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return labelFont (11.0f); }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    static void drawKnob (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
    static void drawTicks (juce::Graphics&, juce::Point<float> centre, float radius, int numTicks,
                           float startAngle, float endAngle);

    static constexpr float startAngle = juce::MathConstants<float>::pi * 1.2f;
    static constexpr float endAngle   = juce::MathConstants<float>::pi * 2.8f;

private:
    juce::Typeface::Ptr medium, semibold, mBold, mRegular, mSemi;
};
