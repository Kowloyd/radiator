#include "PedalLookAndFeel.h"
#include "BinaryData.h"

using namespace juce;

PedalLookAndFeel::PedalLookAndFeel()
{
    medium   = Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,         BinaryData::InterMedium_otfSize);
    semibold = Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf,       BinaryData::InterSemiBold_otfSize);
    mBold    = Typeface::createSystemTypefaceFor (BinaryData::MontserratExtraBold_ttf, BinaryData::MontserratExtraBold_ttfSize);
    mRegular = Typeface::createSystemTypefaceFor (BinaryData::MontserratRegular_ttf,   BinaryData::MontserratRegular_ttfSize);
    mSemi    = Typeface::createSystemTypefaceFor (BinaryData::MontserratSemiBold_ttf,  BinaryData::MontserratSemiBold_ttfSize);

    setDefaultSansSerifTypeface (medium);
    setColour (Slider::textBoxTextColourId, Palette::cashmere);

    // dark petrol menus and dialogs
    const Colour menuBg (0xff132f35);
    setColour (PopupMenu::backgroundColourId,            menuBg);
    setColour (PopupMenu::textColourId,                  Palette::cashmere);
    setColour (PopupMenu::headerTextColourId,            Palette::accent);
    setColour (PopupMenu::highlightedBackgroundColourId, Palette::accent);
    setColour (PopupMenu::highlightedTextColourId,       Palette::ink);
    setColour (AlertWindow::backgroundColourId,          Colour (0xff1a3d44));
    setColour (AlertWindow::textColourId,                Palette::cashmere);
    setColour (AlertWindow::outlineColourId,             Colour (0xff3a6a73));
    setColour (TextEditor::backgroundColourId,           Palette::petrolDeep);
    setColour (TextEditor::textColourId,                 Colours::white);
    setColour (TextEditor::outlineColourId,              Colour (0xff3a6a73));
    setColour (TextEditor::focusedOutlineColourId,       Palette::accent);
    setColour (TextEditor::highlightColourId,            Palette::accent.withAlpha (0.4f));
    setColour (TextButton::buttonColourId,               Colour (0xff2a5c65));
    setColour (TextButton::textColourOffId,              Palette::cashmere);
    setColour (CaretComponent::caretColourId,            Palette::accent);
}

Font PedalLookAndFeel::getPopupMenuFont() { return valueFont (14.0f); }

Font PedalLookAndFeel::labelFont (float h) const    { return Font (FontOptions (semibold).withHeight (h)).withExtraKerningFactor (0.14f); }
Font PedalLookAndFeel::valueFont (float h) const    { return Font (FontOptions (medium).withHeight (h)).withExtraKerningFactor (0.04f); }
Font PedalLookAndFeel::brandBold (float h) const    { return Font (FontOptions (mBold).withHeight (h)); }
Font PedalLookAndFeel::brandRegular (float h) const { return Font (FontOptions (mRegular).withHeight (h)); }
Font PedalLookAndFeel::brandSemi (float h) const    { return Font (FontOptions (mSemi).withHeight (h)); }

//==============================================================================
void PedalLookAndFeel::drawTicks (Graphics& g, Point<float> c, float r, int numTicks, float a0, float a1)
{
    g.setColour (Palette::cashmereDim);
    for (int i = 0; i < numTicks; ++i)
    {
        const float t = numTicks > 1 ? (float) i / (float) (numTicks - 1) : 0.0f;
        const float a = a0 + t * (a1 - a0);
        const bool major = (i == 0 || i == numTicks - 1 || (numTicks > 7 && i == numTicks / 2));
        const float r0 = r * 1.14f, r1 = r * (major ? 1.30f : 1.24f);
        g.drawLine ({ c.getPointOnCircumference (r0, a), c.getPointOnCircumference (r1, a) }, major ? r * 0.06f : r * 0.045f);
    }
}

/** Black boutique knob: knurled skirt, thin polished metal ring, satin cap, cashmere pointer. */
void PedalLookAndFeel::drawKnob (Graphics& g, Point<float> c, float r, float angle)
{
    {   // soft contact shadow on the enclosure
        Path shadow;
        shadow.addEllipse (c.x - r * 1.04f, c.y - r * 0.96f, r * 2.08f, r * 2.2f);
        DropShadow (Colour (0xb0000000), (int) (r * 0.45f), { 0, (int) (r * 0.22f) }).drawForPath (g, shadow);
    }

    // skirt
    const Rectangle<float> skirt (c.x - r, c.y - r, r * 2, r * 2);
    g.setGradientFill (ColourGradient (Colour (0xff1e1f21), c.x, c.y - r, Colour (0xff030303), c.x, c.y + r, false));
    g.fillEllipse (skirt);

    // knurling
    g.setColour (Colour (0x1fffffff));
    for (int i = 0; i < 48; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 48.0f + angle;
        g.drawLine ({ c.getPointOnCircumference (r * 0.84f, a), c.getPointOnCircumference (r * 0.985f, a) }, r * 0.035f);
    }
    g.setColour (Colour (0x80000000));
    g.drawEllipse (skirt.reduced (0.5f), 1.0f);

    // polished metal ring between skirt and cap
    const float rr = r * 0.80f;
    g.setGradientFill (ColourGradient (Colour (0xffd6d9dc), c.x - rr * 0.6f, c.y - rr, Colour (0xff3b3e42), c.x + rr * 0.6f, c.y + rr, false));
    g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, jmax (1.0f, r * 0.045f));

    // cap
    const float rc = r * 0.76f;
    const Rectangle<float> cap (c.x - rc, c.y - rc, rc * 2, rc * 2);
    g.setGradientFill (ColourGradient (Colour (0xff2c2d30), c.x - rc * 0.5f, c.y - rc * 0.7f,
                                       Colour (0xff060607), c.x + rc * 0.6f, c.y + rc * 0.9f, true));
    g.fillEllipse (cap);

    // satin machining rings + top highlight
    g.setColour (Colour (0x0dffffff));
    for (float k = 0.25f; k < 0.95f; k += 0.18f)
        g.drawEllipse (cap.reduced (rc * k), 0.7f);
    g.setGradientFill (ColourGradient (Colour (0x24ffffff), c.x, c.y - rc, Colour (0x00ffffff), c.x, c.y, false));
    g.fillEllipse (cap.reduced (rc * 0.04f));

    // pointer
    Path ptr;
    const float w = jmax (1.6f, r * 0.085f);
    ptr.addRoundedRectangle (-w * 0.5f, -rc * 0.94f, w, rc * 0.62f, w * 0.5f);
    g.setColour (Palette::cashmere);
    g.fillPath (ptr, AffineTransform::rotation (angle).translated (c));
}

void PedalLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float a0, float a1, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f / 1.36f;
    const auto c = bounds.getCentre();

    const int steps = (int) s.getProperties().getWithDefault ("steps", 11);
    drawTicks (g, c, r, steps, a0, a1);
    drawKnob (g, c, r, a0 + pos * (a1 - a0));

    if (s.isMouseButtonDown())   // highlight only while turning (no hover pop-ups)
    {
        g.setColour (Palette::accent.withAlpha (0.55f));
        g.drawEllipse (c.x - r * 1.06f, c.y - r * 1.06f, r * 2.12f, r * 2.12f, 1.2f);
    }
}
