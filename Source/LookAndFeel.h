#pragma once
#include <JuceHeader.h>

namespace RadColours
{
    // Anthracite panel, pearl-cashmere lettering, orange values
    inline const juce::Colour anthracite     { 0xff383e42 };   // RAL 7016-like
    inline const juce::Colour anthraciteDark { 0xff2a2e31 };
    inline const juce::Colour anthraciteLite { 0xff454b50 };
    inline const juce::Colour sectionFill    { 0xff31363a };
    inline const juce::Colour pearl          { 0xffe8dcc8 };   // pearl cashmere
    inline const juce::Colour pearlDim       { 0xffa89f90 };
    inline const juce::Colour orange         { 0xffd9bf9f };   // knob values
    inline const juce::Colour orangeDim      { 0xff6b5d4f };
    inline const juce::Colour lcd            { 0xff141617 };
    inline const juce::Colour ledRed         { 0xffff3b2e };
}

class RadiatorLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RadiatorLookAndFeel()
    {
        using namespace juce;
        using namespace RadColours;
        setColour (Slider::textBoxTextColourId, orange);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (Slider::textBoxHighlightColourId, orangeDim);
        setColour (Slider::rotarySliderFillColourId, orange);
        setColour (Slider::rotarySliderOutlineColourId, anthraciteDark);
        setColour (Label::textColourId, pearl);
        setColour (TextEditor::textColourId, orange);
        setColour (TextEditor::backgroundColourId, lcd);
        setColour (TextEditor::outlineColourId, anthraciteLite);
        setColour (TextEditor::focusedOutlineColourId, orange);
        setColour (TextEditor::highlightColourId, orangeDim);
        setColour (CaretComponent::caretColourId, orange);
        setColour (TextButton::buttonColourId, anthraciteDark);
        setColour (TextButton::buttonOnColourId, orange);
        setColour (TextButton::textColourOffId, pearl);
        setColour (TextButton::textColourOnId, anthraciteDark);
        setColour (ComboBox::backgroundColourId, lcd);
        setColour (ComboBox::textColourId, orange);
        setColour (ComboBox::outlineColourId, anthraciteLite);
        setColour (ComboBox::arrowColourId, pearl);
        setColour (PopupMenu::backgroundColourId, anthraciteDark);
        setColour (PopupMenu::textColourId, pearl);
        setColour (PopupMenu::highlightedBackgroundColourId, orange);
        setColour (PopupMenu::highlightedTextColourId, anthraciteDark);
        setColour (PopupMenu::headerTextColourId, orange);
        setColour (AlertWindow::backgroundColourId, anthracite);
        setColour (AlertWindow::textColourId, pearl);
        setColour (AlertWindow::outlineColourId, orange);
        setColour (ResizableWindow::backgroundColourId, anthracite);
    }

    static juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font getLabelFont (juce::Label&) override              { return font (12.5f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override        { return font (13.0f, true); }
    juce::Font getPopupMenuFont() override                       { return font (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (12.5f, h * 0.55f), true); }
    juce::Font getAlertWindowMessageFont() override              { return font (14.0f); }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (font (12.5f, true));
        l->setColour (juce::Label::textColourId, RadColours::orange);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::outlineWhenEditingColourId, RadColours::orange);
        l->setColour (juce::Label::backgroundWhenEditingColourId, RadColours::lcd);
        l->setColour (juce::Label::textWhenEditingColourId, RadColours::orange);
        return l;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        using namespace RadColours;
        auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const float size = jmin (bounds.getWidth(), bounds.getHeight());
        auto r = bounds.withSizeKeepingCentre (size, size);
        const auto c = r.getCentre();
        const float arcR = size * 0.5f - 2.0f;
        const float arcW = jmax (2.5f, size * 0.055f);
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);

        // value track
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (anthraciteDark.darker (0.4f));
        g.strokePath (track, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));

        Path val;
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (s.isEnabled() ? orange : orangeDim);
        g.strokePath (val, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));

        // knob body (machined anthracite cap)
        const float bodyR = arcR - arcW - size * 0.05f;
        auto body = Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (body.translated (0.0f, size * 0.03f).expanded (1.5f));
        ColourGradient grad (anthraciteLite.brighter (0.25f), body.getX(), body.getY(),
                             anthraciteDark.darker (0.3f), body.getRight(), body.getBottom(), false);
        g.setGradientFill (grad);
        g.fillEllipse (body);
        g.setColour (anthraciteDark.darker (0.6f));
        g.drawEllipse (body, 1.2f);

        // knurl ring
        g.setColour (Colours::white.withAlpha (0.05f));
        for (int i = 0; i < 24; ++i)
        {
            const float a = MathConstants<float>::twoPi * i / 24.0f;
            g.drawLine (c.x + std::sin (a) * bodyR * 0.86f, c.y - std::cos (a) * bodyR * 0.86f,
                        c.x + std::sin (a) * bodyR * 0.98f, c.y - std::cos (a) * bodyR * 0.98f, 1.0f);
        }

        // pointer in pearl
        Path p;
        const float pw = jmax (2.0f, size * 0.045f);
        p.addRoundedRectangle (-pw * 0.5f, -bodyR * 0.92f, pw, bodyR * 0.5f, pw * 0.5f);
        g.setColour (pearl);
        g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace juce;
        using namespace RadColours;
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        const bool accent = b.getProperties().getWithDefault ("accent", false);
        Colour base = on ? orange : (accent ? orangeDim.darker (0.3f) : anthraciteDark);
        if (over) base = base.brighter (0.12f);
        if (down) base = base.darker (0.15f);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 4.0f);
        g.setGradientFill (ColourGradient (base.brighter (0.08f), 0, r.getY(), base.darker (0.12f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? orange.brighter (0.3f) : anthraciteLite);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.getToggleState() ? RadColours::anthraciteDark : RadColours::pearl);
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (RadColours::lcd);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (box.hasKeyboardFocus (true) ? RadColours::orange : RadColours::anthraciteLite);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        Path arrow;
        const float ax = (float) w - 14.0f, ay = h * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (RadColours::pearl);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centredLeft);
    }
};
