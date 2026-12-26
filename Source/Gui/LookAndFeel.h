// LookAndFeel.h
// 3D dark look for buttons, popup menus, text editors and windows (the knobs draw themselves).
#pragma once

#include "Theme.h"
#include "ButtonPaint.h"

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

        setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff203040));
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId,  juce::Colours::white);
        setColour (juce::TextButton::textColourOnId,   juce::Colours::black);

        setColour (juce::PopupMenu::backgroundColourId,            toolbarLow);
        setColour (juce::PopupMenu::textColourId,                  text);
        setColour (juce::PopupMenu::headerTextColourId,            textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDark);
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);

        setColour (juce::TextEditor::backgroundColourId,      inset);
        setColour (juce::TextEditor::textColourId,            text);
        setColour (juce::TextEditor::outlineColourId,         outline);
        setColour (juce::TextEditor::focusedOutlineColourId,  accent);
        setColour (juce::TextEditor::highlightColourId,       accent.withAlpha (0.45f));
        setColour (juce::TextEditor::highlightedTextColourId, text);
        setColour (juce::CaretComponent::caretColourId,       accentLight);

        setColour (juce::AlertWindow::backgroundColourId, toolbarLow);
        setColour (juce::AlertWindow::textColourId,       text);
        setColour (juce::AlertWindow::outlineColourId,    outline);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool isMouseOver, bool isButtonDown) override
    {
        drawGatewayButton (g, button.getLocalBounds(), button.getToggleState(), isMouseOver, isButtonDown,
                           button.isConnectedOnLeft(), button.isConnectedOnRight(),
                           button.isConnectedOnTop(),  button.isConnectedOnBottom());
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (theme::fontButton); }
    juce::Font getPopupMenuFont() override                         { return theme::font (theme::fontButton); }
};
} // namespace gui
