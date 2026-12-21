// LookAndFeel.h
// Flat dark look for buttons, popup menus, text editors and windows (the knobs draw themselves).
#pragma once

#include "Theme.h"

namespace gui
{
class GatewayLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GatewayLookAndFeel()
    {
        using namespace theme;

        setColour (juce::ResizableWindow::backgroundColourId, window);
        setColour (juce::DocumentWindow::textColourId, text);

        setColour (juce::TextButton::buttonColourId,   field);
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId,  text);
        setColour (juce::TextButton::textColourOnId,   window);

        setColour (juce::PopupMenu::backgroundColourId,            toolbar);
        setColour (juce::PopupMenu::textColourId,                  text);
        setColour (juce::PopupMenu::headerTextColourId,            textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour (juce::PopupMenu::highlightedTextColourId,       window);

        setColour (juce::TextEditor::backgroundColourId,      window);
        setColour (juce::TextEditor::textColourId,            text);
        setColour (juce::TextEditor::outlineColourId,         outline);
        setColour (juce::TextEditor::focusedOutlineColourId,  accent);
        setColour (juce::TextEditor::highlightColourId,       accent.withAlpha (0.45f));
        setColour (juce::TextEditor::highlightedTextColourId, text);
        setColour (juce::CaretComponent::caretColourId,       accent);

        setColour (juce::AlertWindow::backgroundColourId, toolbar);
        setColour (juce::AlertWindow::textColourId,       text);
        setColour (juce::AlertWindow::outlineColourId,    outline);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool isMouseOver, bool isButtonDown) override
    {
        using namespace theme;

        const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
        constexpr float corner = 6.0f;

        auto fill = button.getToggleState() ? accent : field;

        if (isButtonDown)        fill = fill.darker (0.2f);
        else if (isMouseOver)    fill = button.getToggleState() ? fill.brighter (0.08f) : fieldHover;

        const bool cl = button.isConnectedOnLeft(),  cr = button.isConnectedOnRight();
        const bool ct = button.isConnectedOnTop(),   cb = button.isConnectedOnBottom();

        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner,
                               ! (cl || ct), ! (cr || ct), ! (cl || cb), ! (cr || cb));

        g.setColour (fill);
        g.fillPath (p);
        g.setColour (button.getToggleState() ? accent : outline);
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (14.0f); }
    juce::Font getPopupMenuFont() override                         { return theme::font (14.0f); }
};
} // namespace gui
