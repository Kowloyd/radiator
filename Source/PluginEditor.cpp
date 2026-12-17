#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace
{
    const Colour wellFill  { 0xff0e2529 };   // inset fields (deep petrol)
    const Colour textDim   { 0xffa9b8b6 };   // inactive print
    const Colour divider   { 0x3ae8dcc8 };   // cashmere hairline
    const Colour sectionLn { 0x44000000 };   // black hairline between sections

    String utf8 (const char* s) { return String (CharPointer_UTF8 (s)); }

    String noteName (double hz)
    {
        if (hz <= 0.0) return "--";
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int n = (int) std::round (rad::hzToMidi (hz));
        return String (names[((n % 12) + 12) % 12]) + String (n / 12 - 1);
    }

    void drawScrew (Graphics& g, Point<float> c, float r, float angle)
    {
        g.setColour (Colour (0x66000000));
        g.fillEllipse (c.x - r - 0.5f, c.y - r + 1.0f, r * 2 + 1, r * 2 + 1);
        g.setGradientFill (ColourGradient (Colour (0xffc4c7cb), c.x - r * 0.4f, c.y - r * 0.6f, Colour (0xff4e5156), c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (Colour (0xaa1a1b1d));
        const auto d = Point<float> (std::cos (angle), std::sin (angle)) * (r * 0.72f);
        g.drawLine ({ c - d, c + d }, r * 0.28f);
        const auto d2 = Point<float> (-d.y, d.x);
        g.drawLine ({ c - d2, c + d2 }, r * 0.28f);
    }

    void drawLedLens (Graphics& g, Point<float> c, float r, Colour colour, float level)
    {
        if (level > 0.01f)
        {
            g.setGradientFill (ColourGradient (colour.withAlpha (0.55f * level), c.x, c.y, colour.withAlpha (0.0f), c.x + r * 3.0f, c.y, true));
            g.fillEllipse (c.x - r * 3.0f, c.y - r * 3.0f, r * 6.0f, r * 6.0f);
        }
        g.setColour (Colour (0xff0b0c0d));
        g.fillEllipse (c.x - r * 1.45f, c.y - r * 1.45f, r * 2.9f, r * 2.9f);
        const auto off = colour.darker (2.6f).withMultipliedSaturation (0.5f);
        const auto lit = off.interpolatedWith (colour.brighter (0.25f), level);
        g.setGradientFill (ColourGradient (lit.brighter (0.6f * level + 0.15f), c.x - r * 0.3f, c.y - r * 0.4f, lit, c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (Colour (0x50ffffff));
        g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.5f, r * 0.38f);
    }

    PedalLookAndFeel& lafOf (Component& c) { return dynamic_cast<PedalLookAndFeel&> (c.getLookAndFeel()); }
}

//==============================================================================
// MIDI learn helpers
//==============================================================================
bool interceptLearnClick (const MouseEvent& e, LearnHost& host, const String& paramID, Component& c)
{
    if (e.mods.isPopupMenu()) { host.showControlMenu (paramID, c); return true; }
    if (host.isLearnMode())   { host.learnClicked (paramID);      return true; }
    return false;
}

void drawLearnState (Graphics& g, Rectangle<float> area, LearnHost& host, const String& paramID)
{
    if (host.isLearning (paramID))
    {
        const float a = 0.45f + 0.45f * std::sin ((float) host.pulsePhase() * 0.35f);
        g.setColour (Palette::accent.withAlpha (a));
        g.drawRoundedRectangle (area.reduced (1.0f), 8.0f, 2.0f);
    }
    else if (host.isLearnMode())
    {
        g.setColour (Palette::accent.withAlpha (0.3f));
        g.drawRoundedRectangle (area.reduced (1.0f), 8.0f, 1.0f);
    }

    if (host.isMapped (paramID))
    {
        g.setColour (Palette::accent);
        g.fillEllipse (area.getRight() - 9.0f, area.getY() + 3.0f, 6.0f, 6.0f);
    }
}

//==============================================================================
// Knob
//==============================================================================
void LearnSlider::mouseDown (const MouseEvent& e)
{
    consumed = interceptLearnClick (e, host, paramID, *this);
    if (! consumed) Slider::mouseDown (e);
}
void LearnSlider::mouseDrag (const MouseEvent& e)        { if (! consumed) Slider::mouseDrag (e); }
void LearnSlider::mouseUp (const MouseEvent& e)          { if (! consumed) Slider::mouseUp (e); consumed = false; }
void LearnSlider::mouseDoubleClick (const MouseEvent& e) { if (! host.isLearnMode()) Slider::mouseDoubleClick (e); }

Knob::Knob (AudioProcessorValueTreeState& state, LearnHost& h, const String& id, const String& n, bool isSmall)
    : slider (h, id), host (h), paramID (id), name (n), small (isSmall)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (false, false, nullptr);   // no floating value bubble
    slider.setRotaryParameters (PedalLookAndFeel::startAngle, PedalLookAndFeel::endAngle, true);
    slider.setMouseDragSensitivity (small ? 200 : 260);
    slider.setVelocityBasedMode (false);
    addAndMakeVisible (slider);

    auto* param = state.getParameter (id);
    jassert (param != nullptr);
    if (auto* c = dynamic_cast<AudioParameterChoice*> (param))
        slider.getProperties().set ("steps", c->choices.size());
    else if (auto* ip = dynamic_cast<AudioParameterInt*> (param))
        slider.getProperties().set ("steps", ip->getRange().getLength() + 1);
    else
        slider.getProperties().set ("steps", small ? 7 : 11);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
    slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    slider.onDragStart   = [this] { repaint(); };
    slider.onDragEnd     = [this] { repaint(); };
}

void Knob::resized()
{
    const int s = small ? 50 : 84;
    slider.setBounds (getLocalBounds().removeFromTop (s).withSizeKeepingCentre (s, s));
}

void Knob::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    auto b = getLocalBounds().toFloat();
    b.removeFromTop ((float) slider.getBottom() - 2.0f);

    // fixed positions: name and value never move, appear or disappear
    g.setColour (Palette::cashmere);
    g.setFont (lf.labelFont (small ? 9.5f : 11.5f));
    g.drawText (name, b.removeFromTop (small ? 13.0f : 16.0f), Justification::centred, false);

    g.setColour (slider.isMouseButtonDown() ? Palette::accent : Palette::taupe);
    g.setFont (lf.valueFont (small ? 9.5f : 11.0f));
    g.drawText (slider.getTextFromValue (slider.getValue()), b.removeFromTop (small ? 12.0f : 15.0f), Justification::centred, false);
}

void Knob::paintOverChildren (Graphics& g)
{
    drawLearnState (g, getLocalBounds().toFloat(), host, paramID);
}

//==============================================================================
// ParamControl and friends
//==============================================================================
ParamControl::ParamControl (AudioProcessorValueTreeState& state, LearnHost& h, const String& id)
    : param (*state.getParameter (id)), host (h), paramID (id)
{
    attachment = std::make_unique<ParameterAttachment> (param, [this] (float v) { current = v; repaint(); }, nullptr);
    attachment->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void ParamControl::mouseDown (const MouseEvent& e)
{
    if (! interceptLearnClick (e, host, paramID, *this))
        clicked (e);
}

void ParamControl::paintOverChildren (Graphics& g)
{
    drawLearnState (g, getLocalBounds().toFloat(), host, paramID);
}

//------------------------------------------------------------------------------
Segmented::Segmented (AudioProcessorValueTreeState& s, LearnHost& h, const String& id, StringArray l)
    : ParamControl (s, h, id), labels (std::move (l)) {}

void Segmented::clicked (const MouseEvent& e)
{
    const int n = labels.size();
    set ((float) jlimit (0, n - 1, (int) ((float) e.x / (float) getWidth() * (float) n)));
}

void Segmented::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    const auto b = getLocalBounds().toFloat();
    const int n = labels.size();
    const int sel = roundToInt (value());
    const float w = b.getWidth() / (float) n;

    g.setColour (wellFill);
    g.fillRoundedRectangle (b, 6.0f);

    for (int i = 0; i < n; ++i)
    {
        auto r = Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight());
        if (i == sel)
        {
            g.setGradientFill (ColourGradient (Palette::accent.brighter (0.1f), r.getX(), r.getY(),
                                               Palette::accent.darker (0.25f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r.reduced (2.5f), 4.5f);
            g.setColour (Colour (0x40ffffff));
            g.drawRoundedRectangle (r.reduced (2.5f), 4.5f, 0.8f);
            g.setColour (Palette::ink);
        }
        else
        {
            if (i > 0)
            {
                g.setColour (Colour (0x16ffffff));
                g.fillRect (r.getX(), r.getY() + 9.0f, 1.0f, r.getHeight() - 18.0f);
            }
            g.setColour (textDim);
        }
        g.setFont (lf.labelFont (10.5f));
        g.drawFittedText (labels[i].toUpperCase(), r.reduced (4.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.8f);
    }

    g.setColour (Colour (0x66000000));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
}

//------------------------------------------------------------------------------
ChoiceBox::ChoiceBox (AudioProcessorValueTreeState& s, LearnHost& h, const String& id, String pre)
    : ParamControl (s, h, id), prefix (std::move (pre)) {}

void ChoiceBox::clicked (const MouseEvent&)
{
    auto* choice = dynamic_cast<AudioParameterChoice*> (&param);
    if (choice == nullptr) return;

    PopupMenu m;
    for (int i = 0; i < choice->choices.size(); ++i)
        m.addItem (i + 1, choice->choices[i], true, i == roundToInt (value()));

    SafePointer<ChoiceBox> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                     [safe] (int r) { if (safe != nullptr && r > 0) safe->set ((float) (r - 1)); });
}

void ChoiceBox::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    auto b = getLocalBounds().toFloat();
    g.setColour (wellFill);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (Colour (0x66000000));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    auto* choice = dynamic_cast<AudioParameterChoice*> (&param);
    const String text = choice != nullptr ? choice->choices[roundToInt (value())] : String();

    auto t = b.reduced (12.0f, 0.0f).withTrimmedRight (18.0f);
    if (prefix.isNotEmpty())
    {
        g.setColour (textDim);
        g.setFont (lf.labelFont (10.0f));
        const float pw = GlyphArrangement::getStringWidth (lf.labelFont (10.0f), prefix) + 8.0f;
        g.drawText (prefix, t.removeFromLeft (pw), Justification::centredLeft, false);
    }
    g.setColour (Palette::cashmere);
    g.setFont (lf.valueFont (12.5f));
    g.drawFittedText (text, t.toNearestInt(), Justification::centredLeft, 1, 0.85f);

    const float cx = b.getRight() - 15.0f, cy = b.getCentreY();
    Path p;
    p.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
    g.setColour (Palette::accent);
    g.fillPath (p);
}

//------------------------------------------------------------------------------
ToggleSwitch::ToggleSwitch (AudioProcessorValueTreeState& s, LearnHost& h, const String& id, String off, String on)
    : ParamControl (s, h, id), offLabel (std::move (off)), onLabel (std::move (on)) {}

void ToggleSwitch::clicked (const MouseEvent&) { set (value() > 0.5f ? 0.0f : 1.0f); }

void ToggleSwitch::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    const auto b = getLocalBounds().toFloat();
    const bool on = value() > 0.5f;
    const auto c = b.getCentre();
    const float r = jmin (b.getHeight() * 0.5f, 17.0f);

    // labels: the active side is lit
    g.setFont (lf.labelFont (10.5f));
    g.setColour (on ? textDim.withAlpha (0.6f) : Colours::white);
    g.drawText (offLabel, Rectangle<float> (b.getX(), b.getY(), c.x - r * 2.1f - b.getX(), b.getHeight()), Justification::centredRight);
    g.setColour (on ? Colours::white : textDim.withAlpha (0.6f));
    g.drawText (onLabel, Rectangle<float> (c.x + r * 2.1f, b.getY(), b.getRight() - c.x - r * 2.1f, b.getHeight()), Justification::centredLeft);

    // hex nut + threaded bushing
    Path hex;
    hex.addPolygon (c, 6, r * 0.72f, 0.0f);
    g.setColour (Colour (0x66000000));
    g.fillPath (hex, AffineTransform::translation (0.0f, 1.5f));
    g.setGradientFill (ColourGradient (Colour (0xffc9ccd0), c.x, c.y - r * 0.7f, Colour (0xff5a5e63), c.x, c.y + r * 0.7f, false));
    g.fillPath (hex);
    g.setGradientFill (ColourGradient (Colour (0xff8d9196), c.x, c.y - r * 0.4f, Colour (0xff3d4044), c.x, c.y + r * 0.4f, false));
    g.fillEllipse (c.x - r * 0.42f, c.y - r * 0.42f, r * 0.84f, r * 0.84f);

    // bat lever pointing at the active side
    const float dir = on ? 1.0f : -1.0f;
    const Point<float> tip (c.x + dir * r * 1.25f, c.y - r * 0.12f);
    g.setColour (Colour (0x70000000));
    g.drawLine ({ c.translated (1.5f, 2.0f), tip.translated (1.5f, 2.0f) }, r * 0.26f);
    g.setGradientFill (ColourGradient (Colour (0xfff1f2f4), c.x, c.y - r * 0.2f, Colour (0xff7c8085), c.x, c.y + r * 0.2f, false));
    g.drawLine ({ c, tip }, r * 0.24f);
    g.fillEllipse (tip.x - r * 0.21f, tip.y - r * 0.21f, r * 0.42f, r * 0.42f);
}

//------------------------------------------------------------------------------
PillSwitch::PillSwitch (AudioProcessorValueTreeState& s, LearnHost& h, const String& id, String l)
    : ParamControl (s, h, id), label (std::move (l)) {}

void PillSwitch::clicked (const MouseEvent&) { set (value() > 0.5f ? 0.0f : 1.0f); }

void PillSwitch::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = value() > 0.5f;

    g.setColour (Colour (0x80000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.2f), b.getHeight() * 0.5f);
    g.setGradientFill (ColourGradient (Colour (0xff2e3134), b.getX(), b.getY(), Colour (0xff141517), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (on ? Palette::accent.withAlpha (0.7f) : Colour (0x30ffffff));
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 0.9f);

    const float lr = b.getHeight() * 0.17f;
    drawLedLens (g, { b.getX() + b.getHeight() * 0.5f + 2.0f, b.getCentreY() }, lr, Palette::accent, on ? 1.0f : 0.0f);

    g.setColour (on ? Colours::white : textDim);
    g.setFont (lf.labelFont (9.5f));
    g.drawFittedText (label, b.withTrimmedLeft (b.getHeight() + 2.0f).withTrimmedRight (8.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
}

//------------------------------------------------------------------------------
FootSwitch::FootSwitch (AudioProcessorValueTreeState& s, LearnHost& h, const String& id, String l, Colour c, bool inv, bool mom)
    : ParamControl (s, h, id), label (std::move (l)), led (c), inverted (inv), momentary (mom) {}

void FootSwitch::clicked (const MouseEvent&)
{
    pressed = true;
    if (momentary) set (1.0f);
    else           set (value() > 0.5f ? 0.0f : 1.0f);
    repaint();
}

void FootSwitch::mouseUp (const MouseEvent&)
{
    if (pressed && momentary) set (0.0f);
    pressed = false;
    repaint();
}

void FootSwitch::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    const auto b = getLocalBounds().toFloat();
    const bool on = (value() > 0.5f) != inverted;

    drawLedLens (g, { b.getCentreX(), b.getY() + 22.0f }, 7.0f, led, on ? 1.0f : 0.0f);

    // stomp switch: hex nut, threaded collar, domed cap
    const Point<float> c (b.getCentreX(), b.getY() + 104.0f);
    const float r = 48.0f;
    Path hex;
    hex.addPolygon (c, 6, r, MathConstants<float>::pi / 6.0f);
    DropShadow (Colour (0x99000000), 14, { 0, 5 }).drawForPath (g, hex);
    g.setGradientFill (ColourGradient (Colour (0xffbec2c6), c.x, c.y - r, Colour (0xff4f5358), c.x, c.y + r, false));
    g.fillPath (hex);
    g.setColour (Colour (0x55000000));
    g.strokePath (hex, PathStrokeType (1.0f));

    const float rc = r * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff6d7176), c.x, c.y - rc, Colour (0xff2b2d30), c.x, c.y + rc, false));
    g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
    g.setColour (Colour (0x22ffffff));
    for (float k = 0.86f; k < 0.99f; k += 0.04f)
        g.drawEllipse (c.x - rc * k, c.y - rc * k, rc * 2 * k, rc * 2 * k, 0.6f);

    const float rd = rc * (pressed ? 0.80f : 0.84f);
    ColourGradient dome (Colour (0xfff4f5f7), c.x - rd * 0.35f, c.y - rd * 0.45f, Colour (0xff6c7076), c.x + rd * 0.6f, c.y + rd * 0.9f, true);
    if (pressed) dome.multiplyOpacity (0.85f);
    g.setGradientFill (dome);
    g.fillEllipse (c.x - rd, c.y - rd, rd * 2, rd * 2);
    g.setColour (Colour (0x40000000));
    g.drawEllipse (c.x - rd, c.y - rd, rd * 2, rd * 2, 1.0f);

    g.setColour (on ? Colours::white : Palette::cashmere.withAlpha (0.85f));
    g.setFont (lf.brandSemi (14.0f));
    const String shown = inverted && ! on ? String ("BYPASS") : label;
    g.drawText (shown, Rectangle<float> (b.getX(), c.y + r + 12.0f, b.getWidth(), 20.0f), Justification::centred, false);
}

//------------------------------------------------------------------------------
void Led::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawLedLens (g, b.getCentre(), jmin (b.getWidth(), b.getHeight()) * 0.2f, colour, level);
}

void MetalButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto& lf = lafOf (*this);
    auto b = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (Colour (0x80000000));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f), 5.0f);
    const auto top = down ? Colour (0xff6f7378) : Colour (highlighted ? 0xffa9adb2 : 0xff979ba0);
    const auto bot = down ? Colour (0xff45484c) : Colour (0xff585c61);
    g.setGradientFill (ColourGradient (top, b.getX(), b.getY(), bot, b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (Colour (0x50ffffff));
    g.drawLine (b.getX() + 4.0f, b.getY() + 1.0f, b.getRight() - 4.0f, b.getY() + 1.0f, 1.0f);
    g.setColour (Colour (0x99000000));
    g.drawRoundedRectangle (b, 5.0f, 1.0f);

    g.setColour (Colour (0xff17181a));
    g.setFont (lf.labelFont (getButtonText().length() <= 1 ? 13.0f : 10.0f));
    g.drawText (getButtonText(), b, Justification::centred, false);
}

void LearnButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f - 2.0f;

    const float lvl = active ? jmax (0.35f, glow) : glow * 0.6f;
    if (lvl > 0.01f)
    {
        g.setGradientFill (ColourGradient (Palette::accent.withAlpha (0.5f * lvl), c.x, c.y, Palette::accent.withAlpha (0.0f), c.x + r * 1.5f, c.y, true));
        g.fillEllipse (c.x - r * 1.5f, c.y - r * 1.5f, r * 3.0f, r * 3.0f);
    }
    g.setColour (Colour (0xff0b0c0d));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (lvl > 0.01f ? Palette::accent.interpolatedWith (Colours::white, 0.25f * lvl) : Palette::accent.darker (2.5f));
    g.drawEllipse (c.x - r * 0.86f, c.y - r * 0.86f, r * 1.72f, r * 1.72f, r * 0.14f);

    const float rc = r * (down ? 0.62f : 0.66f);
    g.setGradientFill (ColourGradient (Colour (highlighted ? 0xfff4f5f7 : 0xffdfe1e4), c.x - rc * 0.3f, c.y - rc * 0.5f,
                                       Colour (0xff60646a), c.x + rc * 0.5f, c.y + rc, true));
    g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
    g.setColour (Colour (0x50000000));
    g.drawEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2, 1.0f);
}

//==============================================================================
// Step view
//==============================================================================
StepView::StepView (RadiatorProcessor& p, LearnHost& h) : host (h)
{
    for (int i = 0; i < 8; ++i)
    {
        atts[(size_t) i] = std::make_unique<ParameterAttachment> (*p.apvts.getParameter (ID::step (i)),
                                                                  [this, i] (float v) { values[(size_t) i] = v * 0.01f; repaint(); }, nullptr);
        atts[(size_t) i]->sendInitialUpdate();
    }
    numAtt = std::make_unique<ParameterAttachment> (*p.apvts.getParameter (ID::numSteps),
                                                    [this] (float v) { numSteps = jlimit (1, 8, roundToInt (v)); repaint(); }, nullptr);
    numAtt->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Rectangle<float> StepView::plotArea() const { return getLocalBounds().toFloat().reduced (4.0f, 4.0f); }

int StepView::stepAt (float x) const
{
    const auto r = plotArea();
    return jlimit (0, 7, (int) ((x - r.getX()) / (r.getWidth() / 8.0f)));
}

void StepView::setFromMouse (const MouseEvent& e)
{
    const int s = stepAt ((float) e.x);
    if (s != dragStep)
    {
        if (dragStep >= 0) atts[(size_t) dragStep]->endGesture();
        dragStep = s;
        atts[(size_t) s]->beginGesture();
    }
    const auto r = plotArea();
    const float v = jlimit (-1.0f, 1.0f, 1.0f - 2.0f * ((float) e.y - r.getY()) / r.getHeight());
    // snaps to 1/8 steps; hold SHIFT for fine values
    atts[(size_t) s]->setValueAsPartOfGesture (e.mods.isShiftDown() ? v * 100.0f : std::round (v * 8.0f) * 12.5f);
}

void StepView::mouseDown (const MouseEvent& e)
{
    dragStep = -1;
    if (interceptLearnClick (e, host, ID::step (stepAt ((float) e.x)), *this)) return;
    setFromMouse (e);
}

void StepView::mouseDrag (const MouseEvent& e) { if (dragStep >= 0) setFromMouse (e); }

void StepView::mouseUp (const MouseEvent&)
{
    if (dragStep >= 0) atts[(size_t) dragStep]->endGesture();
    dragStep = -1;
}

void StepView::paint (Graphics& g)
{
    auto& lf = lafOf (*this);
    const auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff081a1d));
    g.fillRoundedRectangle (b, 5.0f);

    const auto r = plotArea();
    const float mid = r.getCentreY();
    g.setColour (Colour (0x22e8dcc8));
    g.fillRect (r.getX(), mid, r.getWidth(), 1.0f);

    const float w = r.getWidth() / 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        auto col = Rectangle<float> (r.getX() + (float) i * w, r.getY(), w, r.getHeight()).reduced (5.0f, 10.0f);
        const bool active = i < numSteps;
        const float y = mid - values[(size_t) i] * (col.getHeight() * 0.5f);
        auto bar = Rectangle<float>::leftTopRightBottom (col.getX(), jmin (y, mid), col.getRight(), jmax (y, mid));
        if (bar.getHeight() < 2.0f) bar = bar.withSizeKeepingCentre (bar.getWidth(), 2.0f);
        Colour c = active ? Palette::accent : Palette::taupeDark.withAlpha (0.45f);
        if (i == current && active) c = Colours::white;
        g.setColour (c.withAlpha (active ? 0.92f : 0.5f));
        g.fillRoundedRectangle (bar, 2.0f);

        g.setColour (Palette::cashmereDim);
        g.setFont (lf.labelFont (8.5f));
        g.drawText (String (i + 1), Rectangle<float> (col.getX(), r.getY() - 2.0f, col.getWidth(), 10.0f), Justification::centred);
        if (host.isMapped (ID::step (i)))
        {
            g.setColour (Palette::accent);
            g.fillEllipse (col.getCentreX() - 2.5f, r.getBottom() - 6.0f, 5.0f, 5.0f);
        }
    }
}

void StepView::paintOverChildren (Graphics& g)
{
    for (int i = 0; i < 8; ++i)
        if (host.isLearning (ID::step (i)))
        {
            const auto r = plotArea();
            const float w = r.getWidth() / 8.0f;
            const float a = 0.45f + 0.45f * std::sin ((float) host.pulsePhase() * 0.35f);
            g.setColour (Palette::accent.withAlpha (a));
            g.drawRoundedRectangle (Rectangle<float> (r.getX() + (float) i * w, r.getY(), w, r.getHeight()).reduced (1.0f), 4.0f, 1.6f);
        }
    if (host.isLearnMode())
    {
        g.setColour (Palette::accent.withAlpha (0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.0f);
    }
}

//==============================================================================
// Preset display
//==============================================================================
PresetBar::PresetBar (RadiatorProcessor& p, PedalLookAndFeel& l) : proc (p), lnf (l)
{
    for (auto* b : { &bank, &prev, &next, &save }) addAndMakeVisible (b);
    userBank = proc.presets->isUser (proc.presets->getCurrent());
    lastSaved = proc.presets->savedCounter.load();

    prev.onClick = [this] { if (! proc.presets->stepInBank (userBank, -1)) flash ("USER BANK IS EMPTY"); };
    next.onClick = [this] { if (! proc.presets->stepInBank (userBank, +1)) flash ("USER BANK IS EMPTY"); };
    save.onClick = [this] { quickSave(); };
    bank.onClick = [this]
    {
        auto& pm = *proc.presets;
        pm.refresh();
        if (! userBank && pm.numUser() == 0) { flash ("USER BANK IS EMPTY - SAVE A PRESET"); return; }
        userBank = ! userBank;
        pm.load (userBank ? PresetManager::numFactory() : 0);
        repaint();
    };
}

void PresetBar::resized()
{
    auto b = getLocalBounds();
    bank.setBounds (b.removeFromLeft (70).reduced (0, 7));
    save.setBounds (b.removeFromRight (70).reduced (0, 7));
    b.removeFromLeft (10); b.removeFromRight (10);
    prev.setBounds (b.removeFromLeft (34).reduced (0, 7));
    next.setBounds (b.removeFromRight (34).reduced (0, 7));
    b.removeFromLeft (8); b.removeFromRight (8);
    display = b.reduced (0, 3);
}

void PresetBar::flash (const String& message)
{
    flashText = message;
    flashFrames = 45;   // ~1.5 s at 30 fps
    repaint();
}

void PresetBar::tick()
{
    auto& pm = *proc.presets;
    if (pm.savedCounter.load() != lastSaved) { lastSaved = pm.savedCounter.load(); flash ("SAVED"); }
    if (pm.getCurrent() != lastPreset)
    {
        lastPreset = pm.getCurrent();
        userBank = pm.isUser (lastPreset);
        loadFlash = 12;
    }
    if (flashFrames > 0) --flashFrames;
    if (loadFlash > 0) --loadFlash;
    repaint (display.expanded (4));
}

void PresetBar::paint (Graphics& g)
{
    auto r = display.toFloat();

    // bezel + glass
    g.setColour (Colour (0xff060707));
    g.fillRoundedRectangle (r.expanded (3.0f), 7.0f);
    g.setGradientFill (ColourGradient (Colour (0xff7a8186), r.getX(), r.getY() - 3.0f, Colour (0xff23292c), r.getX(), r.getBottom() + 3.0f, false));
    g.drawRoundedRectangle (r.expanded (3.0f), 7.0f, 1.2f);
    g.setGradientFill (ColourGradient (Colour (0xff101315), r.getX(), r.getY(), Colour (0xff07090a), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 5.0f);

    auto& pm = *proc.presets;
    const int idx = pm.getCurrent();
    const auto glow = Colour (0xffeedcbf);     // warm cashmere display
    const float boost = (float) loadFlash / 12.0f;
    auto text = r.reduced (14.0f, 0.0f);

    auto glowText = [&] (const String& t, Rectangle<float> area, const Font& f, Justification j, float alpha)
    {
        g.setFont (f);
        g.setColour (glow.withAlpha (0.14f * alpha));
        for (auto o : { Point<float> (-1, 0), Point<float> (1, 0), Point<float> (0, -1), Point<float> (0, 1) })
            g.drawText (t, area.translated (o.x, o.y), j, false);
        g.setColour (glow.interpolatedWith (Colours::white, 0.35f * boost).withAlpha (alpha));
        g.drawText (t, area, j, false);
    };

    const String tag = pm.isUser (idx) ? String ("USER ") + String (idx - PresetManager::numFactory() + 1).paddedLeft ('0', 2)
                                       : String ("FACT ") + String (idx + 1).paddedLeft ('0', 2);
    glowText (tag, text.removeFromLeft (70.0f), lnf.labelFont (10.5f), Justification::centredLeft, 0.85f);

    String status = pm.isDirty() ? String ("EDITED") : String();
    if (flashFrames > 0 && flashText == "SAVED") status = "SAVED";
    glowText (status, text.removeFromRight (60.0f), lnf.labelFont (10.0f), Justification::centredRight, 0.8f);

    const String main = (flashFrames > 0 && flashText != "SAVED") ? flashText : pm.getCurrentName().toUpperCase();
    glowText (main, text, lnf.brandSemi (main.length() > 22 ? 13.0f : 16.0f), Justification::centred, 1.0f);

    g.setColour (Colour (0x0d000000));
    for (float y = r.getY() + 1.0f; y < r.getBottom(); y += 2.0f)
        g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
    g.setGradientFill (ColourGradient (Colour (0x12ffffff), r.getX(), r.getY(), Colour (0x00ffffff), r.getX(), r.getCentreY(), false));
    g.fillRoundedRectangle (r.reduced (1.0f), 5.0f);
}

void PresetBar::mouseDown (const MouseEvent& e)
{
    if (display.contains (e.getPosition()))
        showMenu();
}

void PresetBar::showMenu()
{
    auto& pm = *proc.presets;
    pm.refresh();
    const int cur = pm.getCurrent();

    PopupMenu factory, user;
    String lastCat;
    for (int i = 0; i < PresetManager::numFactory(); ++i)
    {
        const String cat (PresetManager::factory()[(size_t) i].category);
        if (cat != lastCat) { factory.addSectionHeader (cat == "Classic" ? String ("CLASSIC PEDAL SOUNDS") : String ("RADIATOR ORIGINALS")); lastCat = cat; }
        factory.addItem (i + 1, String (i + 1).paddedLeft ('0', 2) + "   " + pm.getName (i), true, i == cur);
    }
    if (pm.numUser() == 0)
        user.addItem (-1, "(no user presets yet)", false);
    for (int i = PresetManager::numFactory(); i < pm.numTotal(); ++i)
        user.addItem (i + 1, String (i - PresetManager::numFactory() + 1).paddedLeft ('0', 2) + "   " + pm.getName (i), true, i == cur);

    PopupMenu m;
    m.addSectionHeader ("PRESETS");
    m.addSubMenu ("Factory bank", factory, true, nullptr, cur < PresetManager::numFactory());
    m.addSubMenu ("User bank", user, true, nullptr, pm.isUser (cur));
    m.addSeparator();
    m.addItem (10001, pm.isUser (cur) ? "Save (overwrite \"" + pm.getCurrentName() + "\")" : String ("Save..."));
    m.addItem (10002, "Save As...");
    m.addItem (10005, "Rename \"" + pm.getCurrentName() + "\"...", pm.isUser (cur));
    m.addItem (10003, "Delete \"" + pm.getCurrentName() + "\"", pm.isUser (cur));
    m.addSeparator();
    m.addItem (10004, "Open user presets folder");

    SafePointer<PresetBar> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = *safe->proc.presets;
        if (r > 0 && r <= p.numTotal()) p.load (r - 1);
        else if (r == 10001) safe->quickSave();
        else if (r == 10002) safe->saveAs();
        else if (r == 10005) safe->rename (p.getCurrent());
        else if (r == 10003) safe->confirmDelete (p.getCurrent());
        else if (r == 10004) PresetManager::getUserFolder().startAsProcess();
        safe->repaint();
    });
}

void PresetBar::quickSave()
{
    auto& pm = *proc.presets;
    if (pm.isUser (pm.getCurrent())) pm.saveUser (pm.getCurrentName());
    else saveAs();   // factory presets are read-only: SAVE always asks for a new name
}

void PresetBar::saveAs()
{
    auto* w = new AlertWindow ("Save preset", "Name for your preset (it goes to the USER bank):", MessageBoxIconType::NoIcon);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("name", proc.presets->isUser (proc.presets->getCurrent()) ? proc.presets->getCurrentName() : String(), {});
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    SafePointer<PresetBar> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int result)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (safe == nullptr || result != 1 || name.isEmpty()) return;
        auto& pm = *safe->proc.presets;

        auto doSave = [safe, name]
        {
            if (safe == nullptr) return;
            if (! safe->proc.presets->saveUser (name))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Save preset", "The preset could not be saved.");
        };

        if (pm.userPresetExists (name) && name != pm.getCurrentName())
            AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Save preset",
                                          "\"" + name + "\" already exists. Overwrite it?", "Overwrite", "Cancel", nullptr,
                                          ModalCallbackFunction::create ([doSave] (int ok) { if (ok == 1) doSave(); }));
        else
            doSave();
    }), true);
}

void PresetBar::rename (int index)
{
    auto& pm = *proc.presets;
    if (! pm.isUser (index)) return;
    auto* w = new AlertWindow ("Rename preset", "New name:", MessageBoxIconType::NoIcon);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("name", pm.getName (index), {});
    w->addButton ("Rename", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    SafePointer<PresetBar> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w, index] (int result)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (safe == nullptr || result != 1 || name.isEmpty()) return;
        if (safe->proc.presets->renameUser (index, name)) safe->flash ("RENAMED");
        else AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Rename preset",
                                               "A preset called \"" + name + "\" already exists, or the file could not be renamed.");
    }), true);
}

void PresetBar::confirmDelete (int index)
{
    auto& pm = *proc.presets;
    if (! pm.isUser (index)) return;
    SafePointer<PresetBar> safe (this);
    AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Delete preset",
                                  "Delete \"" + pm.getName (index) + "\"?", "Delete", "Cancel", nullptr,
                                  ModalCallbackFunction::create ([safe, index] (int ok)
                                  {
                                      if (safe != nullptr && ok == 1 && safe->proc.presets->deleteUser (index))
                                          safe->flash ("DELETED");
                                  }));
}

//==============================================================================
// Centre display
//==============================================================================
namespace { String pageName (int i) { return i == 0 ? String ("MOD STEPS") : i == 1 ? String ("EXPRESSION") : utf8 ("I/O \xc2\xb7 MIDI"); } }

CentreDisplay::CentreDisplay (RadiatorProcessor& p, PedalLookAndFeel& l, LearnHost& h)
    : proc (p), lnf (l),
      steps (p, h),
      numSteps (p.apvts, h, ID::numSteps, "STEPS", true),
      envTrig (p.apvts, h, ID::envTrig, "ENV TRIG"),
      expr (p.apvts, h, ID::expr, "EXP PEDAL", true),
      exFreq (p.apvts, h, ID::exFreq, "> FREQ", true),     exBlend (p.apvts, h, ID::exBlend, "> RING/SH", true),
      exTrack (p.apvts, h, ID::exTrack, "> TRACK", true),  exMix (p.apvts, h, ID::exMix, "> MIX", true),
      exRate (p.apvts, h, ID::exRate, "> RATE", true),     exAmount (p.apvts, h, ID::exAmount, "> AMOUNT", true),
      exFeedback (p.apvts, h, ID::exFeedback, "> FDBK", true),
      inGain (p.apvts, h, ID::inGain, "INPUT", true),      outGain (p.apvts, h, ID::outGain, "OUTPUT", true),
      glide (p.apvts, h, ID::glide, "GLIDE", true),
      midiCarrier (p.apvts, h, ID::midiCarrier, "MIDI CARRIER"),
      pitchToMidi (p.apvts, h, ID::pitchToMidi, "PITCH > MIDI OUT"),
      midiThru (p.apvts, h, ID::midiThru, "MIDI THRU")
{
    for (Component* c : std::initializer_list<Component*> { &steps, &numSteps, &envTrig, &tap, &expr, &exFreq, &exBlend, &exTrack,
                                                           &exMix, &exRate, &exAmount, &exFeedback, &inGain, &outGain, &glide,
                                                           &midiCarrier, &pitchToMidi, &midiThru })
        addChildComponent (c);
    tap.onClick = [this] { proc.tapTempo(); };
    setPage (0);
}

Rectangle<float> CentreDisplay::tabArea (int i) const
{
    return { 12.0f + (float) i * 92.0f, 4.0f, 88.0f, 20.0f };
}

void CentreDisplay::setPage (int p)
{
    page = jlimit (0, 2, p);
    for (auto* c : { (Component*) &steps, (Component*) &numSteps, (Component*) &envTrig, (Component*) &tap })
        c->setVisible (page == 0);
    for (auto* c : { &expr, &exFreq, &exBlend, &exTrack, &exMix, &exRate, &exAmount, &exFeedback })
        c->setVisible (page == 1);
    for (auto* c : { (Component*) &inGain, (Component*) &outGain, (Component*) &glide, (Component*) &midiCarrier,
                     (Component*) &pitchToMidi, (Component*) &midiThru })
        c->setVisible (page == 2);
    repaint();
}

void CentreDisplay::resized()
{
    // MOD STEPS
    steps.setBounds (12, 30, 300, 112);
    numSteps.setBounds (318, 34, 60, 78);
    envTrig.setBounds (386, 40, 104, 26);
    tap.setBounds (386, 76, 104, 28);
    // EXPRESSION
    expr.setBounds (8, 34, 62, 78);
    Knob* ex[] = { &exFreq, &exBlend, &exTrack, &exMix, &exRate, &exAmount, &exFeedback };
    for (int i = 0; i < 7; ++i)
        ex[i]->setBounds (76 + i * 59, 34, 59, 78);
    // I/O - MIDI
    inGain.setBounds (12, 34, 66, 78);
    outGain.setBounds (82, 34, 66, 78);
    glide.setBounds (152, 34, 66, 78);
    midiCarrier.setBounds (240, 34, 140, 26);
    pitchToMidi.setBounds (240, 66, 140, 26);
    midiThru.setBounds (240, 98, 140, 26);
}

void CentreDisplay::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
        if (tabArea (i).contains (e.position)) { setPage (i); return; }
}

void CentreDisplay::tick()
{
    steps.setCurrentStep (proc.currentStep.load());
    const float c = proc.carrierHz.load(), d = proc.detectedHz.load();
    const auto t = "CARRIER " + formatHz (c) + "  " + noteName (c) + utf8 ("   \xc2\xb7   IN ") + (d > 0.0f ? noteName (d) : String ("--"));
    if (t != readout) { readout = t; repaint (getLocalBounds().removeFromTop (28)); }
}

void CentreDisplay::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (wellFill);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (Colour (0x66000000));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    for (int i = 0; i < 3; ++i)
    {
        const auto r = tabArea (i);
        g.setColour (i == page ? Palette::cashmere : textDim.withAlpha (0.65f));
        g.setFont (lnf.labelFont (9.0f));
        g.drawText (pageName (i), r, Justification::centredLeft, false);
        if (i == page)
        {
            g.setColour (Palette::accent);
            g.fillRect (r.getX(), r.getBottom() - 2.0f, GlyphArrangement::getStringWidth (lnf.labelFont (9.0f), pageName (i)), 1.5f);
        }
    }
    g.setColour (Palette::taupe);
    g.setFont (lnf.valueFont (10.0f));
    g.drawText (readout, Rectangle<float> (b.getRight() - 230.0f, 4.0f, 218.0f, 20.0f), Justification::centredRight, false);
    g.setColour (Colour (0x14ffffff));
    g.fillRect (12.0f, 26.0f, b.getWidth() - 24.0f, 1.0f);
}

//==============================================================================
// Main panel
//==============================================================================
MainPanel::MainPanel (RadiatorProcessor& p, PedalLookAndFeel& l)
    : proc (p), lnf (l),
      freq     (p.apvts, *this, ID::freq,     "FREQ"),
      blend    (p.apvts, *this, ID::blend,    "RING / SHIFT"),
      track    (p.apvts, *this, ID::track,    "TRACK"),
      rate     (p.apvts, *this, ID::rate,     "RATE"),
      division (p.apvts, *this, ID::syncDiv,  "RATE"),
      amount   (p.apvts, *this, ID::amount,   "AMOUNT"),
      envSens  (p.apvts, *this, ID::envSens,  "ENV SENS"),
      feedback (p.apvts, *this, ID::feedback, "FEEDBACK"),
      fbTime   (p.apvts, *this, ID::fbTime,   "FB TIME"),
      loCut    (p.apvts, *this, ID::loCut,    "LO CUT"),
      hiCut    (p.apvts, *this, ID::hiCut,    "HI CUT"),
      mix      (p.apvts, *this, ID::mix,      "MIX"),
      spread   (p.apvts, *this, ID::stereo,   "SPREAD"),
      wave     (p.apvts, *this, ID::wave, Choices::wave),
      range    (p.apvts, *this, ID::range, Choices::range),
      shift2x  (p.apvts, *this, ID::shift2x, "SHIFT 2X"),
      oversample (p.apvts, *this, ID::oversample, "OS"),
      sync     (p.apvts, *this, ID::sync, "FREE", "SYNC"),
      stereoMode (p.apvts, *this, ID::stereoMode, "MONO", "STEREO"),
      tuneSwitch (p.apvts, *this, ID::tune, "TUNE", Palette::ledTune, false, true),
      onSwitch   (p.apvts, *this, ID::bypass, "ON", Palette::ledOn, true, false),
      presetBar (p, l), centre (p, l, *this)
{
    for (Component* c : std::initializer_list<Component*> { &freq, &blend, &track, &rate, &division, &amount, &envSens, &feedback,
                                                           &fbTime, &loCut, &hiCut, &mix, &spread, &wave, &range, &shift2x,
                                                           &oversample, &sync, &stereoMode, &tuneSwitch, &onSwitch, &presetBar,
                                                           &centre, &midiInLed, &midiOutLed, &learnButton, &midiButton,
                                                           &zoomButton, &randomButton })
        addAndMakeVisible (c);

    midiButton.onClick   = [this] { showMidiMenu(); };
    learnButton.onClick  = [this] { setLearnMode (! learnMode); };
    zoomButton.onClick   = [this] { showZoomMenu(); };
    randomButton.onClick = [this] { proc.presets->randomise(); presetBar.flash ("RANDOM"); };

    // FREQ shows what the carrier really does in each RANGE
    freq.slider.textFromValueFunction = [this] (double v)
    {
        const int rg = (int) proc.apvts.getRawParameterValue (ID::range)->load();
        if (rg == 0) return formatHz ((float) v * 0.01f);
        if (rg == 2) return noteName (rad::midiToHz (std::round (rad::hzToMidi (v))));
        return formatHz ((float) v);
    };

    logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    // fine powder-coat texture with a faint brushed grain, generated once
    texture = Image (Image::ARGB, baseW, baseH, true);
    {
        Random rnd (0x2454);
        Image::BitmapData bd (texture, Image::BitmapData::writeOnly);
        std::vector<int> streak ((size_t) baseH);
        for (auto& s : streak) s = rnd.nextInt (9);
        for (int y = 0; y < baseH; ++y)
            for (int x = 0; x < baseW; ++x)
            {
                const auto v = (uint8) rnd.nextInt (256);
                bd.setPixelColour (x, y, Colour (v, v, v, (uint8) (10 + streak[(size_t) y])));
            }
    }

    setSize (baseW, baseH);
    tick();
}

void MainPanel::resized()
{
    // ---- header
    learnButton.setBounds (44, 28, 54, 54);
    midiInLed.setBounds  (108, 58, 20, 20);
    midiOutLed.setBounds (160, 58, 20, 20);
    midiButton.setBounds (936, 30, 122, 28);
    zoomButton.setBounds (936, 64, 122, 28);
    presetBar.setBounds (238, 98, 624, 46);
    oversample.setBounds (42, 105, 152, 32);
    randomButton.setBounds (936, 105, 122, 32);

    // ---- modulation wave
    wave.setBounds (40, 190, 1020, 36);

    // ---- knob sections: CARRIER (3) | MODULATION (3) | SHIFTER (2) | FILTER (2) | OUTPUT (2)
    const float x0 = 40.0f, col = 1020.0f / 12.0f, top = 252.0f, h = 196.0f;
    carrierSec = { x0,                    top, col * 3.0f, h };
    modSec     = { carrierSec.getRight(), top, col * 3.0f, h };
    shiftSec   = { modSec.getRight(),     top, col * 2.0f, h };
    filterSec  = { shiftSec.getRight(),   top, col * 2.0f, h };
    outSec     = { filterSec.getRight(),  top, col * 2.0f, h };

    auto placeKnob = [&] (Knob& k, const Rectangle<float>& sec, int i)
    {
        k.setBounds (Rectangle<float> (sec.getX() + col * (float) i, top + 20.0f, col, 118.0f).toNearestInt());
    };
    placeKnob (freq, carrierSec, 0);  placeKnob (blend, carrierSec, 1);  placeKnob (track, carrierSec, 2);
    placeKnob (rate, modSec, 0);      placeKnob (division, modSec, 0);
    placeKnob (amount, modSec, 1);    placeKnob (envSens, modSec, 2);
    placeKnob (feedback, shiftSec, 0); placeKnob (fbTime, shiftSec, 1);
    placeKnob (loCut, filterSec, 0);  placeKnob (hiCut, filterSec, 1);
    placeKnob (mix, outSec, 0);       placeKnob (spread, outSec, 1);

    auto selector = [&] (const Rectangle<float>& sec, float width)
    {
        return Rectangle<float> (sec.getCentreX() - width * 0.5f, top + 152.0f, width, 32.0f).toNearestInt();
    };
    range.setBounds      (selector (carrierSec, 232.0f));
    sync.setBounds       (selector (modSec, 200.0f));
    shift2x.setBounds    (selector (shiftSec, 156.0f));
    stereoMode.setBounds (selector (outSec, 168.0f));

    // ---- bottom: footswitches, centre display, logo
    tuneSwitch.setBounds (96, 478, 150, 196);
    onSwitch.setBounds (854, 478, 150, 196);
    centre.setBounds (300, 486, 500, 146);
}

void MainPanel::drawSectionTitle (Graphics& g, Rectangle<float> sec, const String& title)
{
    g.setColour (Palette::cashmere);
    g.setFont (lnf.labelFont (10.5f));
    g.drawText (title, Rectangle<float> (sec.getX(), sec.getY() - 8.0f, sec.getWidth(), 16.0f), Justification::centred);
}

void MainPanel::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    // ---- petrol aluminium enclosure
    g.setGradientFill (ColourGradient (Palette::bodyTop, 0, 0, Palette::bodyBottom, 0, b.getBottom(), false));
    g.fillRect (b);
    g.drawImageAt (texture, 0, 0);
    g.setGradientFill (ColourGradient (Colour (0x14ffffff), 0, 0, Colour (0x00ffffff), b.getCentreX(), b.getCentreY(), false));
    g.fillRect (b);
    g.setColour (Colour (0x30ffffff));
    g.drawRoundedRectangle (b.reduced (6.5f), 14.0f, 1.0f);
    g.setColour (Colour (0x80000000));
    g.drawRoundedRectangle (b.reduced (7.5f), 14.0f, 1.0f);
    drawScrew (g, { 24.0f, 24.0f }, 6.0f, 0.3f);
    drawScrew (g, { b.getRight() - 24.0f, 24.0f }, 6.0f, 1.1f);
    drawScrew (g, { 24.0f, b.getBottom() - 24.0f }, 6.0f, 0.7f);
    drawScrew (g, { b.getRight() - 24.0f, b.getBottom() - 24.0f }, 6.0f, 1.4f);

    // ---- title: white RADIATOR... ; subtitle in black print
    const auto titleArea = Rectangle<float> (0.0f, 16.0f, b.getWidth(), 54.0f);
    const auto subArea   = Rectangle<float> (0.0f, 68.0f, b.getWidth(), 22.0f);
    g.setFont (lnf.brandBold (46.0f).withExtraKerningFactor (-0.02f));
    g.setColour (Colour (0x59000000));                       // printed white with a soft shadow
    g.drawText ("RADIATOR...", titleArea.translated (0.0f, 1.5f), Justification::centred, false);
    g.setColour (Colours::white);
    g.drawText ("RADIATOR...", titleArea, Justification::centred, false);
    g.setFont (lnf.brandRegular (14.5f).withExtraKerningFactor (0.04f));
    g.setColour (Colour (0x22ffffff));
    g.drawText ("Ring modulator", subArea.translated (0.0f, 1.0f), Justification::centred, false);
    g.setColour (Palette::ink);
    g.drawText ("Ring modulator", subArea, Justification::centred, false);

    // ---- header side labels
    g.setColour (Palette::cashmere);
    g.setFont (lnf.labelFont (10.5f));
    g.drawText ("MIDI LEARN", Rectangle<float> (108.0f, 32.0f, 120.0f, 16.0f), Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (lnf.labelFont (9.0f));
    g.drawText ("IN",  Rectangle<float> (128.0f, 61.0f, 30.0f, 14.0f), Justification::centredLeft);
    g.drawText ("OUT", Rectangle<float> (180.0f, 61.0f, 30.0f, 14.0f), Justification::centredLeft);
    g.drawText ("OVERSAMPLING", Rectangle<float> (44.0f, 89.0f, 150.0f, 14.0f), Justification::centredLeft);

    // ---- dividers: cashmere hairlines with a short taupe mark in the middle
    auto hLine = [&] (float y)
    {
        g.setColour (divider);
        g.fillRect (40.0f, y, b.getWidth() - 80.0f, 1.0f);
        g.setColour (Colour (0x55000000));
        g.fillRect (40.0f, y + 1.0f, b.getWidth() - 80.0f, 1.0f);
        g.setColour (Palette::taupe);
        g.fillRect (b.getCentreX() - 22.0f, y, 44.0f, 1.0f);
    };
    hLine (162.0f);
    hLine (466.0f);

    g.setColour (Palette::cashmere);
    g.setFont (lnf.labelFont (10.5f));
    g.drawText ("MODULATION WAVE", Rectangle<float> (40.0f, 172.0f, 300.0f, 14.0f), Justification::centredLeft);

    for (auto* sec : { &modSec, &shiftSec, &filterSec, &outSec })
    {
        g.setColour (sectionLn);
        g.fillRect (sec->getX(), sec->getY() + 2.0f, 1.0f, sec->getHeight() - 10.0f);
        g.setColour (Colour (0x14e8dcc8));
        g.fillRect (sec->getX() + 1.0f, sec->getY() + 2.0f, 1.0f, sec->getHeight() - 10.0f);
    }
    drawSectionTitle (g, carrierSec, "CARRIER");
    drawSectionTitle (g, modSec,     "MODULATION");
    drawSectionTitle (g, shiftSec,   "SHIFTER");
    drawSectionTitle (g, filterSec,  "FILTER");
    drawSectionTitle (g, outSec,     "OUTPUT");

    g.setColour (textDim);
    g.setFont (lnf.labelFont (9.0f));
    g.drawText ("ON THE WET SIGNAL", Rectangle<float> (filterSec.getX(), filterSec.getY() + 152.0f, filterSec.getWidth(), 32.0f), Justification::centred);

    // ---- black logo + brand, bottom centre
    const float cx = b.getCentreX();
    const float baseline = 716.0f;
    if (logo.isValid())
    {
        const float lh = 50.0f, lw = lh * (float) logo.getWidth() / (float) logo.getHeight();
        Graphics::ScopedSaveState ss (g);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (logo, Rectangle<float> (cx - lw * 0.5f, baseline - 20.0f - lh, lw, lh), RectanglePlacement::centred);
    }
    {
        const auto fR = lnf.brandRegular (15.0f), fB = lnf.brandBold (15.0f), fC = lnf.brandBold (9.5f);
        const float wa = GlyphArrangement::getStringWidth (fR, "fifty");
        const float wb = GlyphArrangement::getStringWidth (fB, "ONE");
        const float wc = GlyphArrangement::getStringWidth (fC, "3");
        float x = cx - (wa + wb + 1.5f + wc) * 0.5f;
        g.setColour (Palette::ink);
        g.setFont (fR); g.drawSingleLineText ("fifty", roundToInt (x), roundToInt (baseline)); x += wa;
        g.setFont (fB); g.drawSingleLineText ("ONE", roundToInt (x), roundToInt (baseline)); x += wb + 1.5f;
        g.setFont (fC); g.drawSingleLineText ("3", roundToInt (x), roundToInt (baseline - 6.5f));
    }

    g.setColour (learnMode ? Palette::accent : Colour (0x66e8dcc8));
    g.setFont (lnf.labelFont (8.5f));
    g.drawText (learnMode ? String ("MIDI LEARN: CLICK A CONTROL, THEN MOVE A KNOB OR PRESS A BUTTON ON YOUR CONTROLLER")
                          : utf8 ("RIGHT-CLICK ANY CONTROL FOR MIDI LEARN   \xc2\xb7   DOUBLE-CLICK A KNOB FOR ITS DEFAULT"),
                Rectangle<float> (0.0f, 734.0f, b.getWidth(), 12.0f), Justification::centred);
    g.setColour (Colour (0x66e8dcc8));
    g.drawText ("v" JucePlugin_VersionString, Rectangle<float> (b.getRight() - 150.0f, 734.0f, 106.0f, 12.0f), Justification::centredRight);
}

void MainPanel::tick()
{
    auto& s = proc.apvts;
    const bool syncOn = s.getRawParameterValue (ID::sync)->load() > 0.5f;
    if (rate.isVisible() == syncOn || division.isVisible() != syncOn)
    {
        rate.setVisible (! syncOn);
        division.setVisible (syncOn);
    }

    const int rg = (int) s.getRawParameterValue (ID::range)->load();
    if (rg != lastRange) { lastRange = rg; freq.repaint(); }

    const auto in = proc.midi.inCount.load(), out = proc.midi.outCount.load();
    midiInLed.setLevel (in != lastIn ? 1.0f : midiInLed.getLevel() * 0.7f);
    midiOutLed.setLevel (out != lastOut ? 1.0f : midiOutLed.getLevel() * 0.7f);
    lastIn = in; lastOut = out;

    presetBar.tick();
    centre.tick();

    const auto zoomText = "SIZE " + String (roundToInt (proc.zoom.load() * 100.0f)) + "%";
    if (zoomButton.getButtonText() != zoomText) zoomButton.setButtonText (zoomText);

    // learn feedback: pulse the waiting control; flash the LEARN ring when an assignment lands
    const int learnNow = proc.midi.learnIndex.load();
    const bool assigned = lastLearn >= 0 && learnNow < 0;
    if (learnNow >= 0 || learnNow != lastLearn || learnMode)
    {
        ++pulse;
        std::function<void (Component&)> repaintControls = [&] (Component& parent)
        {
            for (auto* c : parent.getChildren())
            {
                if (dynamic_cast<Knob*> (c) != nullptr || dynamic_cast<ParamControl*> (c) != nullptr || dynamic_cast<StepView*> (c) != nullptr)
                    c->repaint();
                else
                    repaintControls (*c);
            }
        };
        repaintControls (*this);
    }
    lastLearn = learnNow;
    const float gl = learnNow >= 0 ? 0.55f + 0.45f * std::sin ((float) pulse * 0.35f)
                                   : (assigned ? 1.0f : learnButton.glow * 0.85f);
    if (std::abs (gl - learnButton.glow) > 0.005f) { learnButton.glow = gl; learnButton.repaint(); }
}

//------------------------------------------------------------------------------
void MainPanel::setLearnMode (bool shouldLearn)
{
    learnMode = shouldLearn;
    learnButton.active = learnMode;
    learnButton.repaint();
    if (! learnMode) proc.midi.learnIndex = -1;
    repaint();
}

void MainPanel::learnClicked (const String& paramID)
{
    const int i = proc.learnIndexOf (paramID);
    proc.midi.learnIndex = (proc.midi.learnIndex.load() == i) ? -1 : i;
}

bool MainPanel::isLearning (const String& paramID) const
{
    const int i = proc.learnIndexOf (paramID);
    return i >= 0 && proc.midi.learnIndex.load() == i;
}

bool MainPanel::isMapped (const String& paramID) const
{
    const int i = proc.learnIndexOf (paramID);
    return i >= 0 && proc.midi.map[(size_t) i].load() >= 0;
}

void MainPanel::showControlMenu (const String& paramID, Component& source)
{
    const int i = proc.learnIndexOf (paramID);
    if (i < 0) return;
    auto* param = proc.apvts.getParameter (paramID);
    const int mapped = proc.midi.map[(size_t) i].load();

    PopupMenu m;
    m.addSectionHeader (param != nullptr ? param->getName (40).toUpperCase() : paramID);
    m.addItem (1, isLearning (paramID) ? "Cancel MIDI Learn" : "MIDI Learn");
    m.addItem (2, mapped >= 0 ? "Forget MIDI  (" + MidiControl::describe (mapped) + ")" : String ("Forget MIDI"), mapped >= 0);
    m.addSeparator();
    m.addItem (3, "Reset to default", param != nullptr);

    SafePointer<MainPanel> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&source), [safe, i, paramID] (int r)
    {
        if (safe == nullptr) return;
        auto& midi = safe->proc.midi;
        if (r == 1) midi.learnIndex = (midi.learnIndex.load() == i) ? -1 : i;
        if (r == 2) midi.clear (i);
        if (r == 3)
            if (auto* p = safe->proc.apvts.getParameter (paramID))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getDefaultValue());
                p->endChangeGesture();
            }
        safe->repaint();
    });
}

void MainPanel::showMidiMenu()
{
    auto& midi = proc.midi;
    auto* thru = proc.apvts.getParameter (ID::midiThru);
    PopupMenu m;
    m.addItem (1, "MIDI Learn mode", true, learnMode);
    m.addSeparator();
    m.addItem (2, "MIDI Thru (pass input to MIDI out)", true, thru->getValue() > 0.5f);
    m.addItem (3, "Send CC when a learned control moves", true, midi.sendFeedback.load());
    m.addItem (4, "Program Change selects preset", true, midi.receiveProgram.load());
    m.addItem (5, "Send Program Change on preset load", true, midi.sendProgram.load());

    PopupMenu ch;
    ch.addItem (100, "Omni (all channels)", true, midi.programChannel.load() == 0);
    for (int c = 1; c <= 16; ++c)
        ch.addItem (100 + c, "Channel " + String (c), true, midi.programChannel.load() == c);
    m.addSubMenu ("Program Change channel", ch);

    PopupMenu assigned;
    bool any = false;
    for (int i = 0; i < RadiatorProcessor::learnableIDs().size(); ++i)
        if (const int a = midi.map[(size_t) i].load(); a >= 0)
        {
            auto* p = proc.apvts.getParameter (RadiatorProcessor::learnableIDs()[i]);
            assigned.addItem (200 + i, (p != nullptr ? p->getName (30) : String()) + "   " + MidiControl::describe (a), false);
            any = true;
        }
    if (! any) assigned.addItem (199, "(none)", false);
    m.addSubMenu ("Assignments", assigned);
    m.addSeparator();
    m.addItem (6, "Clear all MIDI assignments", any);

    SafePointer<MainPanel> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&midiButton), [safe, thru] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& md = safe->proc.midi;
        switch (r)
        {
            case 1: safe->setLearnMode (! safe->learnMode); break;
            case 2: thru->beginChangeGesture(); thru->setValueNotifyingHost (thru->getValue() > 0.5f ? 0.0f : 1.0f); thru->endChangeGesture(); break;
            case 3: md.sendFeedback = ! md.sendFeedback.load(); break;
            case 4: md.receiveProgram = ! md.receiveProgram.load(); break;
            case 5: md.sendProgram = ! md.sendProgram.load(); break;
            case 6: md.clearAll(); break;
            default: if (r >= 100 && r <= 116) md.programChannel = r - 100; break;
        }
        md.mapChanged = true;   // persist the options too
        safe->repaint();
    });
}

void MainPanel::showZoomMenu()
{
    PopupMenu m;
    const int current = roundToInt (proc.zoom.load() * 100.0f);
    for (int z = 50; z <= 150; z += 10)
        m.addItem (z, String (z) + " %", true, z == current);

    SafePointer<MainPanel> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&zoomButton), [safe] (int r)
    {
        if (safe != nullptr && r > 0 && safe->onZoom)
            safe->onZoom ((float) r / 100.0f);
    });
}

//==============================================================================
// Editor
//==============================================================================
RadiatorEditor::RadiatorEditor (RadiatorProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.onZoom = [this] (float z) { applyZoom (z); };
    setResizable (false, false);   // exact zoom steps from the SIZE menu (50 % .. 150 %)
    applyZoom (proc.zoom.load());
    startTimerHz (30);
}

RadiatorEditor::~RadiatorEditor()
{
    stopTimer();
    proc.saveGlobalSettings();   // remember the last zoom for new instances
    setLookAndFeel (nullptr);
}

void RadiatorEditor::applyZoom (float z)
{
    z = jlimit (0.5f, 1.5f, std::round (z * 10.0f) / 10.0f);
    proc.setZoom (z);
    setSize (roundToInt ((float) MainPanel::baseW * z), roundToInt ((float) MainPanel::baseH * z));
}

void RadiatorEditor::paint (Graphics& g)
{
    g.fillAll (Palette::bodyBottom);
}

void RadiatorEditor::resized()
{
    // every element lives on one fixed 1100 x 760 panel that is scaled as a whole,
    // so proportions, hit areas and text stay exactly in step at every zoom level
    const float scale = (float) getWidth() / (float) MainPanel::baseW;
    panel.setTransform (AffineTransform::scale (scale));
    panel.setBounds (0, 0, MainPanel::baseW, MainPanel::baseH);
}
