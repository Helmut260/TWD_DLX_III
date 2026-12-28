#include "Widgets.h"
#include "../dsp/HkCommon.h"
#include "LookAndFeel.h"

namespace gui
{
// the scaled content component: the top-most component below the editor
static juce::Component* findContentHost (juce::Component& from)
{
    juce::Component* host = &from;
    while (host->getParentComponent() != nullptr
           && dynamic_cast<juce::AudioProcessorEditor*> (host->getParentComponent()) == nullptr)
        host = host->getParentComponent();
    return host;
}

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

    if (! active && keypad != nullptr)
        closeKeypad (false, {});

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
    constexpr int nameH = nameHeight, valueH = valueHeight, graphicH = graphicHeight, gap = blockGap;
    const auto b = getLocalBounds();
    const int total = nameH + gap + graphicH + gap + valueH;
    const int top = juce::jmax (0, (b.getHeight() - total) / 2);

    nameRect    = { 0, top, b.getWidth(), nameH };
    graphicRect = { 0, top + nameH + gap, b.getWidth(), graphicH };
    valueRect   = { 0, top + nameH + gap + graphicH + gap, b.getWidth(), valueH };
}

void ParamControl::paint (juce::Graphics& g)
{
    g.setColour (theme::text);
    g.setFont (theme::font (theme::fontLabel));
    g.drawText (label, nameRect, juce::Justification::centred, true);

    if (style == Style::knob)
        paintKnob (g);
    else
        paintToggle (g);

    g.setColour (theme::text);
    g.setFont (theme::font (theme::fontLabel));
    g.drawText (format.toText (value), valueRect, juce::Justification::centred, true);
}

void ParamControl::paintKnob (juce::Graphics& g) const
{
    using namespace theme;

    constexpr float startAngle = -2.35619449f;      // -135 degrees (0 = 12 o'clock, clockwise)
    constexpr float endAngle   =  2.35619449f;

    const auto area   = graphicRect.toFloat();
    const auto centre = area.getCentre();
    const float radius = juce::jmin (area.getWidth() - 10.0f, area.getHeight(), 64.0f) * 0.5f;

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

    // bevel ring (knobLight / knobDark): raised, so lit on the top left and shaded on the bottom right
    g.setGradientFill (juce::ColourGradient (knobLight, body.getX(), body.getY(),
                                             knobDark, body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);

    // face: completely flat, one solid colour (theme::knob); it does not change under the mouse
    const auto face = body.reduced (2.6f);
    g.setColour (knob);
    g.fillEllipse (face);

    // thin dark edge of the face
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (face, 1.0f);

    const float faceR = face.getWidth() * 0.5f;

    if (numChoices > 1)
    {
        // stepped knob: dot near the rim, one colour (theme::buttonOnLight)
        const float dotDist = faceR * 0.70f;
        const float dx = centre.x + std::sin (angle) * dotDist;
        const float dy = centre.y - std::cos (angle) * dotDist;

        g.setColour (buttonOnLight);
        g.fillEllipse (dx - 3.0f, dy - 3.0f, 6.0f, 6.0f);
    }
    else
    {
        // continuous knob: short line from near the rim towards the centre, one colour (theme::buttonOnLight)
        const float s = std::sin (angle), c = -std::cos (angle);
        const juce::Point<float> p0 (centre.x + s * faceR * 0.40f, centre.y + c * faceR * 0.40f);
        const juce::Point<float> p1 (centre.x + s * faceR * 0.86f, centre.y + c * faceR * 0.86f);

        g.setColour (buttonOnLight);
        g.drawLine (juce::Line<float> (p0, p1), 3.6f);
    }
}

void ParamControl::paintToggle (juce::Graphics& g) const
{
    // a button without text: 48 x 32, the same look as the buttons in the toolbar
    const auto button = juce::Rectangle<int> (48, 32).withCentre (graphicRect.getCentre());
    const bool on = param.convertTo0to1 (value) > 0.5f;
    const bool down = hover && isMouseButtonDown();

    GatewayLookAndFeel::drawGatewayButton (g, button, on, down);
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
    repaint();                                                       // pressed look of the on/off button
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
            showKeypad();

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

//==============================================================================
// KeypadOverlay: modal on-screen number pad (mouse, pen, touch and keyboard)
namespace
{
class KeypadKey : public juce::Component
{
public:
    enum class Kind { text, ok, cancel, erase };

    KeypadKey (Kind k, const juce::String& l, std::function<void()> click)
        : kind (k), label (l), onClick (std::move (click))
    {
        setWantsKeyboardFocus (false);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat().reduced (1.5f);   // area for the symbol
        const bool ok = kind == Kind::ok;

        // the same look as the buttons in the toolbar; the OK key is an ON button
        GatewayLookAndFeel::drawGatewayButton (g, getLocalBounds(), ok, down);

        g.setColour (ok ? textDark : text);
        const auto c = r.getCentre();
        const float s = r.getHeight() * 0.17f;                  // half size of the symbols

        if (kind == Kind::text)
        {
            g.setFont (font (r.getHeight() * 0.50f));
            g.drawText (label, r, juce::Justification::centred, false);
        }
        else
        {
            juce::Path p;
            if (kind == Kind::ok)
            {
                p.startNewSubPath (c.x - s * 1.1f, c.y);
                p.lineTo (c.x - s * 0.3f, c.y + s * 0.8f);
                p.lineTo (c.x + s * 1.2f, c.y - s * 0.9f);
            }
            else if (kind == Kind::cancel)
            {
                p.startNewSubPath (c.x - s, c.y - s);  p.lineTo (c.x + s, c.y + s);
                p.startNewSubPath (c.x + s, c.y - s);  p.lineTo (c.x - s, c.y + s);
            }
            else   // erase: arrow to the left
            {
                p.startNewSubPath (c.x + s * 1.3f, c.y);  p.lineTo (c.x - s * 1.3f, c.y);
                p.startNewSubPath (c.x - s * 0.2f, c.y - s);  p.lineTo (c.x - s * 1.3f, c.y);  p.lineTo (c.x - s * 0.2f, c.y + s);
            }
            g.strokePath (p, juce::PathStrokeType (r.getHeight() * 0.065f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void mouseDown (const juce::MouseEvent&) override  { down = true;  repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool inside = getLocalBounds().contains (e.getPosition());
        down = false;
        repaint();
        if (inside && onClick)
            onClick();
    }

private:
    Kind kind;
    juce::String label;
    std::function<void()> onClick;
    bool down = false;
};
} // namespace

class KeypadOverlay : public juce::Component
{
public:
    using Done = std::function<void (bool commit, const juce::String& text)>;

    KeypadOverlay (const juce::String& title, const juce::String& currentText, bool withK,
                   juce::Rectangle<int> anchorArea, std::function<juce::String (const juce::String&)> previewFn, Done doneFn)
        : caption (title), text (currentText), anchor (anchorArea), preview (std::move (previewFn)), done (std::move (doneFn))
    {
        setWantsKeyboardFocus (true);
        using K = KeypadKey::Kind;

        auto addKey = [this] (K kind, const juce::String& label, std::function<void()> fn)
        {
            keys.push_back (std::make_unique<KeypadKey> (kind, label, std::move (fn)));
            addAndMakeVisible (*keys.back());
            return keys.back().get();
        };

        for (auto d : { "7", "8", "9" })  addKey (K::text, d, [this, d] { typeChar (d[0]); });
        addKey (K::erase, {}, [this] { backspace(); });
        for (auto d : { "4", "5", "6" })  addKey (K::text, d, [this, d] { typeChar (d[0]); });
        addKey (K::text, juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")), [this] { typeChar ('-'); });
        for (auto d : { "1", "2", "3" })  addKey (K::text, d, [this, d] { typeChar (d[0]); });
        addKey (K::text, ".", [this] { typeChar ('.'); });
        addKey (K::cancel, {}, [this] { done (false, {}); });
        addKey (K::text, "0", [this] { typeChar ('0'); });
        if (withK)
            addKey (K::text, "k", [this] { typeChar ('k'); });
        addKey (K::ok, {}, [this] { done (true, text); });
        okSpansTwo = ! withK;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;

        g.fillAll (juce::Colours::black.withAlpha (0.45f));     // dims the plugin; a tap here cancels

        const auto p = panel.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (p.translated (0.0f, 4.0f).expanded (2.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient (windowTop, 0.0f, p.getY(), windowLow, 0.0f, p.getBottom(), false));
        g.fillRoundedRectangle (p, 8.0f);
        g.setColour (knobLight);
        g.drawRoundedRectangle (p.reduced (0.5f), 8.0f, 1.0f);

        // title and display
        g.setColour (warm);
        g.setFont (font (21.0f));
        g.drawText (caption, titleRect, juce::Justification::centred, true);

        g.setColour (inset);
        g.fillRoundedRectangle (displayRect.toFloat(), 8.0f);
        g.setColour (knobLight);
        g.drawRoundedRectangle (displayRect.toFloat().reduced (0.5f), 8.0f, 1.0f);

        auto textArea = displayRect.reduced (10, 4);
        auto previewArea = textArea.removeFromBottom (textArea.getHeight() * 38 / 100);

        g.setFont (font (26.0f));
        if (fresh)
        {
            const int w = juce::jmin (textArea.getWidth(), juce::GlyphArrangement::getStringWidthInt (font (26.0f), text) + 12);
            g.setColour (buttonOn.withAlpha (0.40f));
            g.fillRect (textArea.withSizeKeepingCentre (w, textArea.getHeight() - 4));
        }
        g.setColour (theme::text);   // (the member `text` is the typed string)
        g.drawText (text.isEmpty() ? juce::String ("0") : text, textArea, juce::Justification::centred, true);

        if (! fresh && text.isNotEmpty())
        {
            g.setColour (buttonOnLight);
            g.setFont (font (23.0f));
            g.drawText (preview (text), previewArea, juce::Justification::centred, true);
        }
    }

    void resized() override
    {
        const int u = unit();
        const int w = 4 * 52 * u / 10 + 3 * 6 * u / 10 + 2 * 8 * u / 10;      // unit() = 10 * scale
        const int keyW = 52 * u / 10, keyH = 44 * u / 10, gap = 6 * u / 10, pad = 8 * u / 10;
        const int titleH = 24 * u / 10, dispH = 62 * u / 10;
        const int h = pad + titleH + dispH + gap + 4 * keyH + 3 * gap + pad;

        auto b = getLocalBounds();
        panel = juce::Rectangle<int> (w, h).withCentre ({ juce::jlimit (w / 2 + 6, juce::jmax (w / 2 + 6, b.getWidth() - w / 2 - 6), anchor.getCentreX()),
                                                         juce::jlimit (h / 2 + 6, juce::jmax (h / 2 + 6, b.getHeight() - h / 2 - 6), anchor.getCentreY()) });

        auto r = panel.reduced (pad);
        titleRect = r.removeFromTop (titleH);
        displayRect = r.removeFromTop (dispH);
        r.removeFromTop (gap);

        for (int row = 0; row < 4; ++row)
        {
            auto line = r.removeFromTop (keyH);
            r.removeFromTop (row < 3 ? gap : 0);

            for (int col = 0; col < 4; ++col)
            {
                const int idx = row * 4 + col;
                if (idx >= (int) keys.size())
                    break;

                auto cell = line.removeFromLeft (keyW);
                line.removeFromLeft (col < 3 ? gap : 0);

                if (okSpansTwo && idx == (int) keys.size() - 1)
                    cell = cell.withWidth (cell.getWidth() + gap + keyW);     // OK takes the free slot, too

                keys[(size_t) idx]->setBounds (cell);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! panel.contains (e.getPosition()))
            done (false, {});                          // tap outside the keypad = cancel
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getKeyCode() == screenshotKeyCode)  return false;      // the editor takes the screenshot (keypad included)

        if (k == juce::KeyPress::returnKey)     { done (true, text); return true; }
        if (k == juce::KeyPress::escapeKey)     { done (false, {});  return true; }
        if (k == juce::KeyPress::backspaceKey)  { backspace();       return true; }

        const auto c = k.getTextCharacter();
        if (juce::CharacterFunctions::isDigit (c) || c == '.' || c == ',' || c == '-' || c == 'k' || c == 'K')
        {
            typeChar ((juce::juce_wchar) c);
            return true;
        }
        return true;                                   // modal: swallow everything else
    }

private:
    int unit() const
    {
        // 10 = one logical pixel; never smaller than 1.0 so the keys stay big enough for a finger
        return 10;
    }

    void typeChar (juce::juce_wchar c)
    {
        if (fresh) { text.clear(); fresh = false; }

        if (c == ',') c = '.';
        if (c == 'K') c = 'k';

        if (c == '-')
        {
            text = text.startsWithChar ('-') ? text.substring (1) : "-" + text;
        }
        else if (c == '.')
        {
            if (! text.containsChar ('.') && ! text.containsChar ('k'))
                text << (text.isEmpty() || text == "-" ? "0." : ".");
        }
        else if (c == 'k')
        {
            if (text.isNotEmpty() && text != "-" && ! text.containsChar ('k'))
                text << 'k';
        }
        else if (juce::CharacterFunctions::isDigit (c) && ! text.containsChar ('k') && text.length() < 9)
        {
            text << juce::String::charToString (c);
        }
        repaint();
    }

    void backspace()
    {
        if (fresh) { text.clear(); fresh = false; }
        else       { text = text.dropLastCharacters (1); }
        repaint();
    }

    juce::String caption, text;
    juce::Rectangle<int> anchor, panel, titleRect, displayRect;
    std::function<juce::String (const juce::String&)> preview;
    Done done;
    std::vector<std::unique_ptr<KeypadKey>> keys;
    bool fresh = true, okSpansTwo = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeypadOverlay)
};

//------------------------------------------------------------------------------
juce::PopupMenu::Options menuOptions (juce::Component& from)
{
    return juce::PopupMenu::Options().withParentComponent (findContentHost (from));
}

juce::Component* ParamControl::getKeypad() const noexcept   { return keypad.get(); }

void ParamControl::showKeypad()
{
    if (keypad != nullptr || ! format.fromText)
        return;

    // the overlay goes into the scaled content component (the top-most component below the editor)
    juce::Component* host = findContentHost (*this);

    const auto anchor = host->getLocalArea (this, valueRect);
    const auto current = format.toText (value);
    const bool hz = current.endsWithIgnoreCase ("Hz");

    juce::Component::SafePointer<ParamControl> safe (this);

    auto preview = [safe] (const juce::String& typed) -> juce::String
    {
        float v = 0.0f;

        if (safe == nullptr || ! safe->format.fromText (typed, v))
            return "?";

        return juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92 ")) + safe->format.toText (safe->snap (v));
    };

    keypad = std::make_unique<KeypadOverlay> (label, current, hz, anchor, preview,
                                              [safe] (bool commit, const juce::String& text)
                                              {
                                                  if (safe != nullptr)
                                                      safe->closeKeypad (commit, text);
                                              });
    host->addAndMakeVisible (*keypad);
    keypad->setBounds (host->getLocalBounds());
    keypad->toFront (true);
    keypad->grabKeyboardFocus();
    repaint();
}

void ParamControl::closeKeypad (bool commit, const juce::String& text)
{
    if (keypad == nullptr)
        return;

    if (auto* parent = keypad->getParentComponent())
        parent->removeChildComponent (keypad.get());

    // the overlay may still be executing one of its own callbacks: delete it a moment later
    auto holder = std::make_shared<std::unique_ptr<KeypadOverlay>> (std::move (keypad));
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

    menu.showMenuAsync (menuOptions (*this).withTargetComponent (this),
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
    return getLocalBounds().toFloat().reduced ((float) outerGap).withTrimmedBottom ((float) captionHeight);
}

void GroupBox::paint (juce::Graphics& g)
{
    using namespace theme;

    // The controls sit in a pocket that is a little lower than the page. Nothing is filled: the floor of the
    // pocket has exactly the colour of the page. Light comes from the top left at 45 degrees, so the walls on
    // the top and left side lie in shadow and the walls on the bottom and right side are lit.
    const auto r = getPocketBounds();
    constexpr float corner = 8.0f;
    constexpr float wall = (float) wallWidth;

    juce::Path pocket;
    pocket.addRoundedRectangle (r, corner);

    // shadow that the top and left walls throw on the floor
    {
        g.saveState();
        g.reduceClipRegion (pocket);

        for (int i = 0; i < 5; ++i)
        {
            const float o = wall - 1.5f + 1.1f * (float) i;      // the shadow starts at the inner edge of the walls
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

        const auto dark  = knobDark;       // the frame is a pocket: shaded on the top and left,
        const auto light = knobLight;      // lit on the bottom and right (the other way round than a raised knob)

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
    g.setColour (warm);                                           // same colour as the logo and the plugin name
    g.setFont (font (fontCaption));
    g.drawText (caption,
                juce::Rectangle<float> (0.0f, (float) (getHeight() - outerGap - captionHeight - captionLift), (float) getWidth(), (float) captionHeight),
                juce::Justification::centred, true);
}

void GroupBox::resized()
{
    if (controls.empty())
        return;

    auto inner = getPocketBounds().toNearestInt().reduced (innerGap);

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
    g.setColour (theme::warm);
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

    const int gaps  = juce::jmax (0, (int) items.size() - 1) * hGap;
    const int flexW = flexCount > 0 ? juce::jmax (0, (area.getWidth() - fixedTotal - gaps) / flexCount) : 0;

    int x = area.getX();

    for (auto& item : items)
    {
        const int w = (item.component != nullptr && item.width > 0) ? item.width : flexW;

        if (item.component != nullptr)
            item.component->setBounds (x, area.getY(), w, area.getHeight());

        x += w + hGap;
    }
}

void ParamPage::resized()
{
    auto area = getLocalBounds().reduced (margin, 0).withTrimmedTop (topMargin).withTrimmedBottom (bottomMargin);
    const int rowHeight = (area.getHeight() - vGap) / 2;

    layoutRow (area.removeFromTop (rowHeight), rows[0]);
    area.removeFromTop (vGap);
    layoutRow (area.removeFromTop (rowHeight), rows[1]);
}

//==============================================================================
void PresetSelector::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    using namespace theme;

    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    constexpr float corner = 8.0f;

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
    g.setColour (buttonOnLight);
    g.fillPath (arrow);
}

//==============================================================================
// IconButton
void IconButton::paintButton (juce::Graphics& g, bool, bool isButtonDown)
{
    GatewayLookAndFeel::drawGatewayButton (g, getLocalBounds(), false, isButtonDown);

    const auto c = getLocalBounds().toFloat().getCentre();
    g.setColour (theme::text);

    if (icon == Icon::menu)                                  // three bars
    {
        for (int i = -1; i <= 1; ++i)
            g.fillRoundedRectangle (c.x - 7.0f, c.y + (float) i * 5.0f - 1.0f, 14.0f, 2.0f, 1.0f);
    }
    else                                                     // X
    {
        const float r = 6.0f;
        const juce::PathStrokeType stroke (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path x;
        x.startNewSubPath (c.x - r, c.y - r);   x.lineTo (c.x + r, c.y + r);
        x.startNewSubPath (c.x - r, c.y + r);   x.lineTo (c.x + r, c.y - r);
        g.strokePath (x, stroke);
    }
}

//==============================================================================
// AboutOverlay
AboutOverlay::AboutOverlay (const juce::String& n, const juce::String& v, const juce::String& m,
                            const juce::String& url, std::function<void()> onClose)
    : name (n), version (v), vendor (m), close (std::move (onClose)), link (url, juce::URL (url))
{
    link.setFont (theme::font (20.0f), false, juce::Justification::centred);
    link.setColour (juce::HyperlinkButton::textColourId, theme::buttonOnLight);
    link.setTooltip ({});
    addAndMakeVisible (link);

    closeButton.onClick = [this] { if (close) close(); };
    addAndMakeVisible (closeButton);

    setWantsKeyboardFocus (true);
}

void AboutOverlay::resized()
{
    panel = juce::Rectangle<int> (panelWidth, panelHeight).withCentre (getLocalBounds().getCentre());

    // the button is centred in the title bar; 14 to the right border like in the toolbar of the plugin window
    closeButton.setBounds (panel.getRight() - 14 - 32, panel.getY() + (titleHeight - 32) / 2, 32, 32);
    link.setBounds (panel.getX(), panel.getY() + titleHeight + bodyPadTop + nameRow + 2 * textRow, panelWidth, linkRow);
}

void AboutOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! panel.contains (e.getPosition()) && close)
        close();                                             // a click outside the panel closes it
}

bool AboutOverlay::keyPressed (const juce::KeyPress& key)
{
    if (key.getKeyCode() == screenshotKeyCode)
        return false;                                        // the editor takes the screenshot

    if (key == juce::KeyPress::escapeKey && close)
        close();

    return true;                                             // modal: swallow everything else
}

void AboutOverlay::paint (juce::Graphics& g)
{
    using namespace theme;

    g.fillAll (juce::Colours::black.withAlpha (0.45f));      // dims the plugin

    const auto p = panel;
    const auto pf = p.toFloat();

    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRect (pf.translated (0.0f, 4.0f).expanded (2.0f));

    // the same surface as the plugin window: gradient, toolbar, bevelled frame
    g.setGradientFill (juce::ColourGradient (windowTop, 0.0f, pf.getY(), windowLow, 0.0f, pf.getBottom(), false));
    g.fillRect (pf);

    const auto bar = p.withHeight (titleHeight);
    g.setColour (windowTop);
    g.fillRect (bar);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.fillRect (bar.getX(), bar.getBottom() - 1, bar.getWidth(), 1);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (bar.getX(), bar.getBottom(), bar.getWidth(), 1);
    g.fillRect (bar.getX(), bar.getY(), bar.getWidth(), 1);

    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, (float) bar.getBottom() + 1.0f,
                                             juce::Colours::transparentBlack, 0.0f, (float) bar.getBottom() + 9.0f, false));
    g.fillRect (bar.getX(), bar.getBottom() + 1, bar.getWidth(), 8);

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRect (p.withTrimmedBottom (1), 1);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRect (p.reduced (1).withTrimmedTop (1), 1);

    // title bar
    g.setColour (warm);
    g.setFont (font (fontTitle, true));
    g.drawText ("About", bar.withTrimmedLeft (22).withTrimmedRight (60), juce::Justification::centredLeft, false);

    // text
    auto area = p.withTrimmedTop (titleHeight).withTrimmedTop (bodyPadTop).withTrimmedBottom (bodyPadBottom);

    g.setColour (theme::text);
    g.setFont (font (fontTitle, true));
    g.drawText (name, area.removeFromTop (nameRow), juce::Justification::centred);

    g.setColour (warm);
    g.setFont (font (24.0f));
    g.drawText ("Version " + version, area.removeFromTop (textRow), juce::Justification::centred);

    g.setColour (textDim);
    g.drawText (vendor, area.removeFromTop (textRow), juce::Justification::centred);
}

} // namespace gui
