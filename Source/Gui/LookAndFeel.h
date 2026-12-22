// LookAndFeel.h
// 3D dark look for buttons, popup menus, text editors and windows (the knobs draw themselves).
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
        using namespace theme;

        const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
        constexpr float corner = 7.0f;

        const bool on = button.getToggleState();
        auto top = on ? accentLight.withMultipliedBrightness (0.85f) : juce::Colour (0xff283848);
        auto bot = on ? accentDark : juce::Colour (0xff182838);

        if (isMouseOver && ! on)  { top = top.brighter (0.15f); bot = bot.brighter (0.15f); }
        if (isButtonDown)         { std::swap (top, bot); }

        const bool cl = button.isConnectedOnLeft(),  cr = button.isConnectedOnRight();
        const bool ct = button.isConnectedOnTop(),   cb = button.isConnectedOnBottom();

        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner,
                               ! (cl || ct), ! (cr || ct), ! (cl || cb), ! (cr || cb));

        // soft drop shadow
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (p, juce::AffineTransform::translation (0.0f, 1.5f));

        g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
        g.fillPath (p);

        // bevel: light edge on top, dark edge below
        g.saveState();
        g.reduceClipRegion (button.getLocalBounds().removeFromTop (button.getHeight() / 2));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.35f : 0.16f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.restoreState();

        g.saveState();
        g.reduceClipRegion (button.getLocalBounds().removeFromBottom (button.getHeight() / 2));
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.restoreState();
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (theme::fontButton); }
    juce::Font getPopupMenuFont() override                         { return theme::font (theme::fontButton); }
};
} // namespace gui
