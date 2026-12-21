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
    auto b = getLocalBounds();
    nameRect    = b.removeFromTop (20);
    valueRect   = b.removeFromBottom (22);
    graphicRect = b.reduced (0, 2);

    if (editor != nullptr)
        editor->setBounds (valueRect.reduced (8, 1));
}

void ParamControl::paint (juce::Graphics& g)
{
    g.setColour (theme::textDim);
    g.setFont (theme::font (14.0f));
    g.drawText (label, nameRect, juce::Justification::centred, true);

    if (style == Style::knob)
        paintKnob (g);
    else
        paintToggle (g);

    if (editor == nullptr)
    {
        g.setColour (theme::text);
        g.setFont (theme::font (14.0f));
        g.drawText (format.toText (value), valueRect, juce::Justification::centred, true);
    }
}

void ParamControl::paintKnob (juce::Graphics& g) const
{
    constexpr float startAngle = -2.35619449f;      // -135 degrees (0 = 12 o'clock, clockwise)
    constexpr float endAngle   =  2.35619449f;

    const auto area   = graphicRect.toFloat();
    const auto centre = area.getCentre();
    const float radius = juce::jmin (area.getWidth() - 14.0f, area.getHeight()) * 0.5f;

    const float norm  = param.convertTo0to1 (value);
    const float angle = startAngle + norm * (endAngle - startAngle);
    const float trackRadius = radius - 3.0f;

    const int numChoices = choiceParam != nullptr ? choiceParam->choices.size() : 0;

    if (numChoices > 1)
    {
        // stepped knob: one dot per position
        const int current = (int) std::lround (value);

        for (int i = 0; i < numChoices; ++i)
        {
            const float a = startAngle + (float) i / (float) (numChoices - 1) * (endAngle - startAngle);
            const float x = centre.x + std::sin (a) * trackRadius;
            const float y = centre.y - std::cos (a) * trackRadius;
            g.setColour (i == current ? theme::accent : theme::knobRim);
            g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
        }
    }
    else
    {
        const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, trackRadius, trackRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (theme::track);
        g.strokePath (track, stroke);

        if (norm > 0.001f)
        {
            juce::Path active;
            active.addCentredArc (centre.x, centre.y, trackRadius, trackRadius, 0.0f, startAngle, angle, true);
            g.setColour (theme::accent);
            g.strokePath (active, stroke);
        }
    }

    const float bodyRadius = radius - 10.0f;
    const auto body = juce::Rectangle<float> (2.0f * bodyRadius, 2.0f * bodyRadius).withCentre (centre);

    g.setColour (theme::knobBody);
    g.fillEllipse (body);
    g.setColour (hover ? theme::knobRim.brighter (0.35f) : theme::knobRim);
    g.drawEllipse (body, 1.5f);

    juce::Path pointer;
    pointer.startNewSubPath (0.0f, -bodyRadius * 0.30f);
    pointer.lineTo (0.0f, -bodyRadius * 0.88f);
    g.setColour (theme::text);
    g.strokePath (pointer, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (angle).translated (centre));
}

void ParamControl::paintToggle (juce::Graphics& g) const
{
    constexpr float w = 46.0f, h = 24.0f;
    const auto centre = graphicRect.toFloat().getCentre();
    const auto track = juce::Rectangle<float> (w, h).withCentre (centre);
    const bool on = param.convertTo0to1 (value) > 0.5f;

    g.setColour (on ? theme::accent.withAlpha (0.35f) : theme::track);
    g.fillRoundedRectangle (track, h * 0.5f);
    g.setColour (hover ? theme::knobRim.brighter (0.35f) : theme::knobRim);
    g.drawRoundedRectangle (track, h * 0.5f, 1.5f);

    const float thumb = h - 8.0f;
    const float x = on ? track.getRight() - 4.0f - thumb : track.getX() + 4.0f;
    g.setColour (on ? theme::accent : theme::textDim);
    g.fillEllipse (x, track.getY() + 4.0f, thumb, thumb);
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
    editor->setFont (theme::font (14.0f));
    editor->setJustification (juce::Justification::centred);
    editor->setSelectAllWhenFocused (true);
    editor->setText (format.toText (value), false);
    editor->onReturnKey = [this] { finishTextEntry (true); };
    editor->onEscapeKey = [this] { finishTextEntry (false); };
    editor->onFocusLost = [this] { finishTextEntry (true); };

    addAndMakeVisible (*editor);
    editor->setBounds (valueRect.reduced (8, 1));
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

void GroupBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (r, 9.0f, 1.0f);

    const float lineY = r.getBottom() - (float) captionHeight;
    g.drawLine (r.getX(), lineY, r.getRight(), lineY, 1.0f);

    g.setColour (theme::textDim);
    g.setFont (theme::font (14.0f));
    g.drawText (caption, juce::Rectangle<float> (r.getX(), lineY, r.getWidth(), (float) captionHeight),
                juce::Justification::centred, true);
}

void GroupBox::resized()
{
    if (controls.empty())
        return;

    auto inner = getLocalBounds().reduced (paddingX, 0);
    inner.removeFromBottom (captionHeight);
    inner.removeFromTop (6);
    inner.removeFromBottom (4);

    const int cellW = inner.getWidth() / (int) controls.size();

    for (auto& c : controls)
        c->setBounds (inner.removeFromLeft (cellW));
}

//==============================================================================
void LogoText::paint (juce::Graphics& g)
{
    g.setColour (theme::textDim.withAlpha (0.8f));
    g.setFont (theme::font (44.0f));
    g.drawText (text, getLocalBounds(), juce::Justification::centred, true);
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
    const auto r = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (isButtonDown || isMouseOver ? theme::fieldHover : theme::field);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (theme::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    auto textArea = getLocalBounds().reduced (10, 0);
    const auto arrowArea = textArea.removeFromRight (16).toFloat();

    g.setColour (theme::text);
    g.setFont (theme::font (14.0f));
    g.drawText (text, textArea, juce::Justification::centredLeft, true);

    juce::Path arrow;
    const auto c = arrowArea.getCentre();
    arrow.addTriangle (c.x - 4.5f, c.y - 2.0f, c.x + 4.5f, c.y - 2.0f, c.x, c.y + 3.0f);
    g.setColour (theme::textDim);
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
            setSize (340, 170);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::window);

            auto area = getLocalBounds().reduced (20);
            area.removeFromTop (14);

            g.setColour (theme::text);
            g.setFont (theme::font (26.0f, true));
            g.drawText (name, area.removeFromTop (38), juce::Justification::centred);

            g.setColour (theme::accent);
            g.setFont (theme::font (15.0f));
            g.drawText ("Version " + version, area.removeFromTop (28), juce::Justification::centred);

            g.setColour (theme::textDim);
            g.setFont (theme::font (15.0f));
            g.drawText (vendor, area.removeFromTop (28), juce::Justification::centred);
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
}

} // namespace gui
