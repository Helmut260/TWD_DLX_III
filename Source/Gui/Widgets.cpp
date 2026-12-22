#include "Widgets.h"
#include "../dsp/HkCommon.h"

namespace gui
{
//==============================================================================
// value <-> text
namespace
{
    // "12.50000" -> "12.5", "630.000" -> "630"
    juce::String trimmedNumber (double v, int decimals)
    {
        auto s = juce::String (v, decimals);

        if (s.containsChar ('.'))
        {
            s = s.trimCharactersAtEnd ("0");
            if (s.endsWithChar ('.'))
                s = s.dropLastCharacters (1);
        }

        return s == "-0" ? juce::String ("0") : s;
    }

    struct Parsed { double number = 0.0; bool kilo = false; bool hertz = false; };

    /** "2,5", "-3 dB", "1.25 kHz", "630hz" ... (decimal comma allowed) */
    bool parseNumber (const juce::String& text, Parsed& out)
    {
        const auto t = text.trim().replaceCharacter (',', '.');
        const auto digits = t.retainCharacters ("+-.0123456789");

        if (! digits.containsAnyOf ("0123456789"))
            return false;

        out.number = digits.getDoubleValue();
        out.kilo   = t.containsIgnoreCase ("k");
        out.hertz  = t.containsIgnoreCase ("hz");
        return true;
    }

    bool toDbHz (const Parsed& p, bool frequencyInput, float& value)
    {
        double f = p.number;

        // a frequency typed without unit that is below 20 can only mean kHz (the lowest frequency is 20 Hz)
        if (frequencyInput && (p.kilo || (! p.hertz && f < 20.0)))
            f *= 1000.0;

        if (! (f > 0.0))
            return false;

        value = (float) (20.0 * std::log10 (f));
        return true;
    }

    //--------------------------------------------------------------------------
    // drawing helpers
    juce::ColourGradient vertical (juce::Colour top, juce::Colour bottom, juce::Rectangle<float> r)
    {
        return juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false);
    }

    /** soft drop shadow made of a few translucent shapes (cheap, no image filter needed) */
    void dropShadowEllipse (juce::Graphics& g, juce::Rectangle<float> body, float offsetY, float spread, float strength)
    {
        constexpr int layers = 6;

        for (int i = 0; i < layers; ++i)
        {
            const float t = (float) i / (float) (layers - 1);
            g.setColour (juce::Colours::black.withAlpha (strength / (float) layers * (1.0f - 0.5f * t)));
            g.fillEllipse (body.translated (offsetY * 0.8f, offsetY).expanded (spread * (1.0f - t)));   // light from the top left: shadow to the bottom right
        }
    }
}

ParamFormat numberFormat (const juce::String& unit)
{
    return { [unit] (float v) { return trimmedNumber (v, 2) + unit; },
             [] (const juce::String& t, float& v)
             {
                 Parsed p;
                 if (! parseNumber (t, p))
                     return false;
                 v = (float) p.number;
                 return true;
             } };
}

ParamFormat frequencyFormat()
{
    return { [] (float dbHz)
             {
                 const double f = hk::iso266 (dbHz);
                 return f >= 1000.0 ? trimmedNumber (f / 1000.0, 3) + " kHz"
                                    : trimmedNumber (f, 3) + " Hz";
             },
             [] (const juce::String& t, float& v)
             {
                 Parsed p;
                 return parseNumber (t, p) && toDbHz (p, true, v);
             } };
}

ParamFormat qFormat()
{
    return { [] (float dB) { return trimmedNumber (hk::iso266 (dB), 3); },
             [] (const juce::String& t, float& v)
             {
                 Parsed p;
                 return parseNumber (t, p) && toDbHz (p, false, v);
             } };
}

//==============================================================================
// ParamControl
ParamControl::ParamControl (juce::RangedAudioParameter& p, const juce::String& l, Style s, ParamFormat f)
    : param (p),
      choiceParam (dynamic_cast<juce::AudioParameterChoice*> (&p)),
      label (l),
      style (s),
      format (std::move (f))
{
    if (choiceParam != nullptr && ! format.toText)
    {
        format.toText = [this] (float v)
        {
            return choiceParam->choices[juce::jlimit (0, choiceParam->choices.size() - 1, (int) std::lround (v))];
        };
    }

    if (! format.toText)
        format.toText = [] (float v) { return trimmedNumber (v, 2); };

    attachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float v)
    {
        value = v;
        repaint();
    });

    attachment->sendInitialUpdate();
}

ParamControl::~ParamControl() = default;

void ParamControl::setActive (bool shouldBeActive)
{
    if (active == shouldBeActive)
        return;

    active = shouldBeActive;

    if (! active && editor != nullptr)
        finishTextEntry (false);

    setEnabled (active);
    setInterceptsMouseClicks (active, active);
    setMouseCursor (juce::MouseCursor::NormalCursor);
    setAlpha (active ? 1.0f : 0.38f);
    hover = false;
    repaint();
}

float ParamControl::snap (float v) const
{
    return param.getNormalisableRange().snapToLegalValue (v);
}

void ParamControl::stepBy (int numSteps)
{
    const auto& range = param.getNormalisableRange();
    const float step = range.interval > 0.0f ? range.interval : (range.end - range.start) / 100.0f;
    const float newValue = snap (value + (float) numSteps * step);

    if (! juce::exactlyEqual (newValue, value))
    {
        value = newValue;
        attachment->setValueAsCompleteGesture (newValue);
        repaint();
    }
}

void ParamControl::resetToDefault()
{
    const float def = param.convertFrom0to1 (param.getDefaultValue());
    value = def;
    attachment->setValueAsCompleteGesture (def);
    repaint();
}

bool ParamControl::commitText (const juce::String& text)
{
    float parsed = 0.0f;

    if (! format.fromText || ! format.fromText (text, parsed))
        return false;

    const float newValue = snap (parsed);          // rounds to the parameter resolution and clamps to the range
    value = newValue;
    attachment->setValueAsCompleteGesture (newValue);
    repaint();
    return true;
}

//------------------------------------------------------------------------------
void ParamControl::resized()
{
    // name, knob and value form one block that is centred vertically in the widget
    constexpr int nameH = 24, valueH = 26, graphicH = 62, gap = 3;
    const auto b = getLocalBounds();
    const int total = nameH + gap + graphicH + gap + valueH;
    const int top = juce::jmax (0, (b.getHeight() - total) / 2);

    nameRect    = { 0, top, b.getWidth(), nameH };
    graphicRect = { 0, top + nameH + gap, b.getWidth(), graphicH };
    valueRect   = { 0, top + nameH + gap + graphicH + gap, b.getWidth(), valueH };

    if (editor != nullptr)
        editor->setBounds (valueRect.reduced (4, 1));
}

void ParamControl::paint (juce::Graphics& g)
{
    g.setColour (juce::Colours::white);
    g.setFont (theme::font (theme::fontLabel));
    g.drawText (label, nameRect, juce::Justification::centred, true);

    if (style == Style::knob)
        paintKnob (g);
    else
        paintToggle (g);

    if (editor == nullptr)
    {
        g.setColour (juce::Colours::white);
        g.setFont (theme::font (theme::fontLabel));
        g.drawText (format.toText (value), valueRect, juce::Justification::centred, true);
    }
}

void ParamControl::paintKnob (juce::Graphics& g) const
{
    using namespace theme;

    constexpr float startAngle = -2.35619449f;      // -135 degrees (0 = 12 o'clock, clockwise)
    constexpr float endAngle   =  2.35619449f;

    const auto area   = graphicRect.toFloat();
    const auto centre = area.getCentre();
    const float radius = juce::jmin (area.getWidth() - 10.0f, area.getHeight(), 62.0f) * 0.5f;

    const float norm  = param.convertTo0to1 (value);
    const float angle = startAngle + norm * (endAngle - startAngle);
    const float trackRadius = radius - 2.0f;

    const int numChoices = choiceParam != nullptr ? choiceParam->choices.size() : 0;

    // no scale ring around the knobs: the pointer shows the value

    // ---- knob body ---------------------------------------------------------------
    // stepped knobs keep the ring of dots around them; the others use the whole space
    const float bodyRadius = radius - 2.5f;
    const auto body = juce::Rectangle<float> (2.0f * bodyRadius, 2.0f * bodyRadius).withCentre (centre);

    dropShadowEllipse (g, body, 3.5f, 4.0f, 0.75f);

    // bevel ring: lit from the top left
    g.setGradientFill (juce::ColourGradient (knobLight, body.getX(), body.getY(),
                                             knobDark, body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);

    // face: radial gradient with the light source at the top left
    const auto face = body.reduced (2.6f);
    g.setGradientFill (juce::ColourGradient (hover ? knobFaceHi.brighter (0.15f) : knobFaceHi,
                                             face.getX() + face.getWidth() * 0.32f, face.getY() + face.getHeight() * 0.25f,
                                             knobFaceLo,
                                             face.getRight(), face.getBottom(), true));
    g.fillEllipse (face);

    // specular highlight at the top left (light comes from the top left)
    {
        juce::Path clip;
        clip.addEllipse (face);
        g.saveState();
        g.reduceClipRegion (clip, {});

        const auto gloss = juce::Rectangle<float> (face.getWidth() * 0.78f, face.getHeight() * 0.62f)
                               .withCentre ({ face.getX() + face.getWidth() * 0.36f, face.getY() + face.getHeight() * 0.30f });
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), gloss.getCentreX(), gloss.getCentreY() - gloss.getHeight() * 0.1f,
                                                 juce::Colours::white.withAlpha (0.0f), gloss.getRight(), gloss.getBottom(), true));
        g.fillEllipse (gloss);
        g.restoreState();
    }

    // thin dark edge of the face
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (face, 1.0f);

    const float faceR = face.getWidth() * 0.5f;

    if (numChoices > 1)
    {
        // stepped knob: glowing dot near the rim
        const float dotDist = faceR * 0.70f;
        const float dx = centre.x + std::sin (angle) * dotDist;
        const float dy = centre.y - std::cos (angle) * dotDist;

        g.setColour (accent.withAlpha (0.30f));
        g.fillEllipse (dx - 5.5f, dy - 5.5f, 11.0f, 11.0f);
        g.setColour (accentLight);
        g.fillEllipse (dx - 3.0f, dy - 3.0f, 6.0f, 6.0f);
    }
    else
    {
        // continuous knob: short glowing line from near the rim towards the centre
        const float s = std::sin (angle), c = -std::cos (angle);
        const juce::Point<float> p0 (centre.x + s * faceR * 0.40f, centre.y + c * faceR * 0.40f);
        const juce::Point<float> p1 (centre.x + s * faceR * 0.86f, centre.y + c * faceR * 0.86f);

        g.setColour (accent.withAlpha (0.28f));
        g.drawLine (juce::Line<float> (p0, p1), 7.5f);
        g.setColour (accentLight);
        g.drawLine (juce::Line<float> (p0, p1), 3.6f);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillEllipse (p1.x - 1.2f, p1.y - 1.2f, 2.4f, 2.4f);
    }
}

void ParamControl::paintToggle (juce::Graphics& g) const
{
    using namespace theme;

    constexpr float w = 44.0f, h = 24.0f;
    const auto centre = graphicRect.toFloat().getCentre();
    const auto trackR = juce::Rectangle<float> (w, h).withCentre (centre);
    const bool on = param.convertTo0to1 (value) > 0.5f;

    // outer rim (light below, as for an inset)
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (trackR.translated (0.0f, 1.0f).expanded (0.5f), h * 0.5f);

    // inset track
    if (on)
        g.setGradientFill (vertical (accentDark.darker (0.25f), accent, trackR));
    else
        g.setGradientFill (vertical (juce::Colour (0xff050506), juce::Colour (0xff1c1f23), trackR));
    g.fillRoundedRectangle (trackR, h * 0.5f);

    // inner shadow at the top
    g.setGradientFill (vertical (juce::Colours::black.withAlpha (0.55f), juce::Colours::black.withAlpha (0.0f),
                                 trackR.withHeight (h * 0.55f)));
    g.fillRoundedRectangle (trackR.reduced (1.0f, 0.0f).withHeight (h * 0.55f), h * 0.3f);

    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (trackR, h * 0.5f, 1.0f);

    // sphere thumb
    const float d = h - 5.0f;
    const float x = on ? trackR.getRight() - 2.5f - d : trackR.getX() + 2.5f;
    const auto thumb = juce::Rectangle<float> (x, trackR.getY() + 2.5f, d, d);

    dropShadowEllipse (g, thumb, 1.8f, 1.8f, 0.6f);
    g.setGradientFill (juce::ColourGradient (hover ? juce::Colour (0xff6a6f78) : juce::Colour (0xff565b64),
                                             thumb.getX() + d * 0.33f, thumb.getY() + d * 0.25f,
                                             juce::Colour (0xff0b0c0e), thumb.getRight(), thumb.getBottom(), true));
    g.fillEllipse (thumb);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.fillEllipse (thumb.reduced (d * 0.22f, d * 0.22f).withHeight (d * 0.28f).translated (0.0f, -d * 0.12f));
}

//------------------------------------------------------------------------------
void ParamControl::mouseEnter (const juce::MouseEvent&)  { hover = true;  repaint(); }
void ParamControl::mouseExit (const juce::MouseEvent&)   { hover = false; repaint(); }

void ParamControl::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (valueRect.contains (e.getPosition()) && hasValueAction()
                        ? juce::MouseCursor::PointingHandCursor
                        : juce::MouseCursor::NormalCursor);
}

void ParamControl::mouseDown (const juce::MouseEvent& e)
{
    pressedOnValue = valueRect.contains (e.getPosition()) && hasValueAction();
    dragging = false;
}

void ParamControl::mouseDrag (const juce::MouseEvent& e)
{
    if (style == Style::toggle || pressedOnValue)
        return;

    // the gesture starts with the first drag event, so that a plain (double) click never opens one
    if (! dragging)
    {
        dragging = true;
        dragNorm = param.convertTo0to1 (value);
        lastDragDistance = 0;
        attachment->beginGesture();
    }

    const int distance = e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY();
    const float perPixel = e.mods.isShiftDown() ? 1.0f / 1500.0f : 1.0f / 220.0f;

    dragNorm = juce::jlimit (0.0f, 1.0f, dragNorm + (float) (distance - lastDragDistance) * perPixel);
    lastDragDistance = distance;

    const float newValue = snap (param.convertFrom0to1 (dragNorm));

    if (! juce::exactlyEqual (newValue, value))
    {
        value = newValue;
        attachment->setValueAsPartOfGesture (newValue);
        repaint();
    }
}

void ParamControl::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
    {
        dragging = false;
        attachment->endGesture();
        return;
    }

    if (e.mouseWasDraggedSinceMouseDown() || e.getNumberOfClicks() > 1)
        return;

    if (pressedOnValue)
    {
        pressedOnValue = false;

        if (choiceParam != nullptr)
            showChoiceMenu();
        else
            beginTextEntry();

        return;
    }

    if (style == Style::toggle && graphicRect.contains (e.getPosition()))
        stepBy (param.convertTo0to1 (value) > 0.5f ? -1 : 1);       // two states: flip
}

void ParamControl::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! valueRect.contains (e.getPosition()) || ! hasValueAction())
        resetToDefault();
}

void ParamControl::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    float delta = ! juce::exactlyEqual (wheel.deltaY, 0.0f) ? wheel.deltaY : wheel.deltaX;

    if (wheel.isReversed)
        delta = -delta;

    if ((wheelAccumulator > 0.0f) != (delta > 0.0f))
        wheelAccumulator = 0.0f;                        // direction changed

    wheelAccumulator += delta;

    // A mouse wheel notch is well above this threshold and always gives exactly one step; touch pads send
    // many small deltas, which add up to one step per threshold.
    if (std::abs (wheelAccumulator) < 0.08f)
        return;

    const int direction = wheelAccumulator > 0.0f ? 1 : -1;
    wheelAccumulator = 0.0f;
    stepBy (direction);
}

//------------------------------------------------------------------------------
void ParamControl::beginTextEntry()
{
    if (editor != nullptr || ! format.fromText)
        return;

    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (theme::font (theme::fontLabel));
    editor->setJustification (juce::Justification::centred);
    editor->setSelectAllWhenFocused (true);
    editor->setText (format.toText (value), false);
    editor->onReturnKey = [this] { finishTextEntry (true); };
    editor->onEscapeKey = [this] { finishTextEntry (false); };
    editor->onFocusLost = [this] { finishTextEntry (true); };

    addAndMakeVisible (*editor);
    editor->setBounds (valueRect.reduced (4, 1));
    editor->grabKeyboardFocus();
    editor->selectAll();
    repaint();
}

void ParamControl::finishTextEntry (bool commit)
{
    if (editor == nullptr)
        return;

    const auto text = editor->getText();

    editor->onReturnKey = nullptr;
    editor->onEscapeKey = nullptr;
    editor->onFocusLost = nullptr;
    removeChildComponent (editor.get());

    // the editor may still be executing one of its own callbacks: delete it a moment later
    auto holder = std::make_shared<std::unique_ptr<juce::TextEditor>> (std::move (editor));
    juce::MessageManager::callAsync ([holder] { holder->reset(); });

    if (commit)
        commitText (text);

    repaint();
}

void ParamControl::showChoiceMenu()
{
    if (choiceParam == nullptr)
        return;

    const int current = juce::jlimit (0, choiceParam->choices.size() - 1, (int) std::lround (value));

    juce::PopupMenu menu;
    for (int i = 0; i < choiceParam->choices.size(); ++i)
        menu.addItem (i + 1, choiceParam->choices[i], true, i == current);

    juce::Component::SafePointer<ParamControl> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result > 0)
                            {
                                safe->value = (float) (result - 1);
                                safe->attachment->setValueAsCompleteGesture ((float) (result - 1));
                                safe->repaint();
                            }
                        });
}

//==============================================================================
// GroupBox
ParamControl& GroupBox::add (std::unique_ptr<ParamControl> control)
{
    auto& ref = *control;
    addAndMakeVisible (ref);
    controls.push_back (std::move (control));
    resized();
    return ref;
}

juce::Rectangle<float> GroupBox::getPocketBounds() const
{
    return getLocalBounds().toFloat().withTrimmedBottom ((float) captionHeight).reduced (2.0f);
}

void GroupBox::paint (juce::Graphics& g)
{
    using namespace theme;

    // The controls sit in a pocket that is a little lower than the page. Nothing is filled: the floor of the
    // pocket has exactly the colour of the page. Light comes from the top left at 45 degrees, so the walls on
    // the top and left side lie in shadow and the walls on the bottom and right side are lit.
    const auto r = getPocketBounds();
    constexpr float corner = 9.0f;
    constexpr float wall = 3.0f;

    juce::Path pocket;
    pocket.addRoundedRectangle (r, corner);

    // shadow that the top and left walls throw on the floor
    {
        g.saveState();
        g.reduceClipRegion (pocket);

        for (int i = 0; i < 5; ++i)
        {
            const float o = 1.5f + 1.1f * (float) i;
            g.setColour (juce::Colours::black.withAlpha (0.16f - 0.025f * (float) i));
            g.strokePath (pocket, juce::PathStrokeType (3.0f), juce::AffineTransform::translation (o, o));
        }

        g.restoreState();
    }

    // the walls: dark on the top and left side, bright on the bottom and right side
    {
        juce::Path ring;
        ring.addRoundedRectangle (r.reduced (wall * 0.5f), corner - wall * 0.5f);

        const auto outer = r;
        const auto in    = r.reduced (wall);

        auto quad = [] (juce::Point<float> a, juce::Point<float> b, juce::Point<float> c, juce::Point<float> d)
        {
            juce::Path q;
            q.startNewSubPath (a); q.lineTo (b); q.lineTo (c); q.lineTo (d); q.closeSubPath();
            return q;
        };

        const auto dark  = juce::Colour (0xff04070a);
        const auto light = juce::Colour (0xff38424e);

        struct Wall { juce::Path area; juce::Colour colour; };
        const Wall walls[] =
        {
            { quad (outer.getTopLeft(),    outer.getTopRight(),    in.getTopRight(),    in.getTopLeft()),    dark  },   // top
            { quad (outer.getTopLeft(),    in.getTopLeft(),        in.getBottomLeft(),  outer.getBottomLeft()), dark },   // left
            { quad (outer.getBottomLeft(), in.getBottomLeft(),     in.getBottomRight(), outer.getBottomRight()), light }, // bottom
            { quad (outer.getTopRight(),   outer.getBottomRight(), in.getBottomRight(), in.getTopRight()),   light }    // right
        };

        for (const auto& w : walls)
        {
            g.saveState();
            g.reduceClipRegion (w.area, {});      // not an image clip: only the region of this wall
            g.setColour (w.colour);
            g.strokePath (ring, juce::PathStrokeType (wall));
            g.restoreState();
        }
    }

    // caption below the pocket, outside of it
    g.setColour (textDim.withMultipliedBrightness (0.80f));      // same colour as the logo text
    g.setFont (font (fontCaption));
    g.drawText (caption,
                juce::Rectangle<float> (0.0f, (float) (getHeight() - captionHeight), (float) getWidth(), (float) captionHeight),
                juce::Justification::centred, true);
}

void GroupBox::resized()
{
    if (controls.empty())
        return;

    auto inner = getPocketBounds().toNearestInt().reduced (paddingX - 2, 0);
    inner.removeFromTop (6);
    inner.removeFromBottom (4);

    const int cellW = inner.getWidth() / (int) controls.size();

    for (auto& c : controls)
        c->setBounds (inner.removeFromLeft (cellW));
}

//==============================================================================
void LogoText::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();

    g.setFont (theme::font (theme::fontLogo));

    // embossed: dark shadow below, light edge above, text in between
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText (text, r.translated (0.0f, 2.0f), juce::Justification::centred, true);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawText (text, r.translated (0.0f, -1.0f), juce::Justification::centred, true);
    g.setColour (theme::textDim.withMultipliedBrightness (0.80f));
    g.drawText (text, r, juce::Justification::centred, true);
}

//==============================================================================
// ParamPage
GroupBox& ParamPage::addGroup (const juce::String& caption)
{
    auto group = std::make_unique<GroupBox> (caption);
    auto& ref = *group;
    addAndMakeVisible (ref);
    owned.push_back (std::move (group));
    return ref;
}

LogoText& ParamPage::addLogo (const juce::String& text)
{
    auto logo = std::make_unique<LogoText> (text);
    auto& ref = *logo;
    addAndMakeVisible (ref);
    owned.push_back (std::move (logo));
    return ref;
}

void ParamPage::layoutRow (juce::Rectangle<int> area, const std::vector<Item>& items)
{
    int fixedTotal = 0, flexCount = 0;

    for (auto& item : items)
    {
        if (item.component != nullptr && item.width > 0)  fixedTotal += item.width;
        else                                              ++flexCount;
    }

    const int gaps  = juce::jmax (0, (int) items.size() - 1) * gap;
    const int flexW = flexCount > 0 ? juce::jmax (0, (area.getWidth() - fixedTotal - gaps) / flexCount) : 0;

    int x = area.getX();

    for (auto& item : items)
    {
        const int w = (item.component != nullptr && item.width > 0) ? item.width : flexW;

        if (item.component != nullptr)
            item.component->setBounds (x, area.getY(), w, area.getHeight());

        x += w + gap;
    }
}

void ParamPage::resized()
{
    auto area = getLocalBounds().reduced (margin);
    const int rowHeight = (area.getHeight() - gap) / 2;

    layoutRow (area.removeFromTop (rowHeight), rows[0]);
    area.removeFromTop (gap);
    layoutRow (area.removeFromTop (rowHeight), rows[1]);
}

//==============================================================================
void PresetSelector::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    using namespace theme;

    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    constexpr float corner = 7.0f;

    // light lower edge, black inset field
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), corner);

    g.setGradientFill (vertical (juce::Colour (0xff020203), isMouseOver || isButtonDown ? juce::Colour (0xff1a1d21)
                                                                                         : juce::Colour (0xff111316), r));
    g.fillRoundedRectangle (r, corner);

    g.setColour (juce::Colours::black.withAlpha (0.9f));
    g.drawRoundedRectangle (r, corner, 1.0f);

    auto textArea = getLocalBounds().reduced (12, 0);
    const auto arrowArea = textArea.removeFromRight (18).toFloat();

    g.setColour (theme::text);
    g.setFont (font (fontButton));
    g.drawText (text, textArea, juce::Justification::centredLeft, true);

    juce::Path arrow;
    const auto c = arrowArea.getCentre();
    arrow.addTriangle (c.x - 5.0f, c.y - 2.5f, c.x + 5.0f, c.y - 2.5f, c.x, c.y + 3.5f);
    g.setColour (accentLight);
    g.fillPath (arrow);
}

//==============================================================================
namespace
{
    class AboutContent : public juce::Component
    {
    public:
        AboutContent (const juce::String& n, const juce::String& v, const juce::String& m)
            : name (n), version (v), vendor (m)
        {
            setSize (440, 220);
        }

        void paint (juce::Graphics& g) override
        {
            g.setGradientFill (vertical (theme::windowTop, theme::window, getLocalBounds().toFloat()));
            g.fillAll();

            auto area = getLocalBounds().reduced (24);
            area.removeFromTop (18);

            g.setColour (theme::text);
            g.setFont (theme::font (32.0f, true));
            g.drawText (name, area.removeFromTop (46), juce::Justification::centred);

            g.setColour (theme::accentLight);
            g.setFont (theme::font (20.0f));
            g.drawText ("Version " + version, area.removeFromTop (36), juce::Justification::centred);

            g.setColour (theme::textDim);
            g.setFont (theme::font (20.0f));
            g.drawText (vendor, area.removeFromTop (36), juce::Justification::centred);
        }

    private:
        juce::String name, version, vendor;
    };
}

AboutWindow::AboutWindow (const juce::String& pluginName, const juce::String& version, const juce::String& vendor)
    : juce::DocumentWindow ("About " + pluginName, theme::window, juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new AboutContent (pluginName, version, vendor), true);
    setResizable (false, false);

    // A plugin window belongs to the host. The host's window may be "always on top", and then a normal
    // window would open behind it - so this one is always on top as well.
    setAlwaysOnTop (true);
}

} // namespace gui
