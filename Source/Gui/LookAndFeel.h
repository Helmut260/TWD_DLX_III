// LookAndFeel.h
// 3D dark look for buttons, popup menus, text editors and windows (the knobs draw themselves).
#pragma once

#include "Theme.h"
#include <utility>

namespace gui
{
class GatewayLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GatewayLookAndFeel()
    {
        using namespace theme;

        setColour (juce::ResizableWindow::backgroundColourId, windowLow);
        setColour (juce::DocumentWindow::textColourId, text);

        setColour (juce::TextButton::buttonColourId,   knob);
        setColour (juce::TextButton::buttonOnColourId, buttonOn);
        setColour (juce::TextButton::textColourOffId,  text);
        setColour (juce::TextButton::textColourOnId,   textDark);

        setColour (juce::PopupMenu::backgroundColourId,            windowTop);
        setColour (juce::PopupMenu::textColourId,                  text);
        setColour (juce::PopupMenu::headerTextColourId,            textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, buttonOnDark);
        setColour (juce::PopupMenu::highlightedTextColourId,       text);

        setColour (juce::TextEditor::backgroundColourId,      textDark);
        setColour (juce::TextEditor::textColourId,            text);
        setColour (juce::TextEditor::outlineColourId,         outline);
        setColour (juce::TextEditor::focusedOutlineColourId,  buttonOn);
        setColour (juce::TextEditor::highlightColourId,       buttonOn.withAlpha (0.45f));
        setColour (juce::TextEditor::highlightedTextColourId, text);
        setColour (juce::CaretComponent::caretColourId,       buttonOnLight);

        setColour (juce::AlertWindow::backgroundColourId, windowTop);
        setColour (juce::AlertWindow::textColourId,       text);
        setColour (juce::AlertWindow::outlineColourId,    outline);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool /*isMouseOver*/, bool isButtonDown) override
    {
        drawGatewayButton (g, button.getLocalBounds(), button.getToggleState(), isButtonDown,
                           button.isConnectedOnLeft(), button.isConnectedOnRight(),
                           button.isConnectedOnTop(),  button.isConnectedOnBottom());
    }

    /** The look of a button (toolbar buttons and the on/off buttons of the parameters): flat face, corner radius 8 at the
        outside, 2 px edge, raised (light from the top left: light edge on the top and left, dark edge on the bottom and
        right - the opposite of the recessed group frames). */
    static void drawGatewayButton (juce::Graphics& g, juce::Rectangle<int> bounds, bool on, bool isButtonDown,
                                   bool cl = false, bool cr = false, bool ct = false, bool cb = false,
                                   bool field = false)
    {
        using namespace theme;

        constexpr float outerRadius = 8.0f;                          // corner radius at the outside of the edge (inner radius: 6)
        constexpr float edgeWidth   = 2.0f;
        constexpr float corner = outerRadius - 0.5f * edgeWidth;     // the path runs along the centre line of the edge
        const auto r = bounds.toFloat().reduced (0.5f * edgeWidth);  // the edge lies inside the bounds

        // Off: the face is theme::knob (like the knobs) and the edge is knobLight / knobDark (like the knobs).
        // On: flat theme::buttonOn and the edge buttonOnLight / buttonOnDark. No change under the mouse.
        auto face = on ? buttonOn : knob;
        auto lightEdge = on ? buttonOnLight : knobLight;
        auto darkEdge  = on ? buttonOnDark  : knobDark;

        if (isButtonDown)  { face = face.darker (0.15f); std::swap (lightEdge, darkEdge); }

        // field (preset selector): sunken, i.e. textDark face and the edge colours the other way round
        if (field)  { face = textDark; std::swap (lightEdge, darkEdge); }

        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner,
                               ! (cl || ct), ! (cr || ct), ! (cl || cb), ! (cr || cb));

        g.setColour (face);
        g.fillPath (p);

        // edge: light on the top and left, dark on the bottom and right. In the rounded corners at the top right
        // and bottom left the colour changes smoothly along the arc (no hard cut at 45 degrees).
        const auto b = bounds.toFloat();
        const float R = outerRadius, w = edgeWidth;
        const float rTL = (cl || ct) ? w : R, rTR = (cr || ct) ? w : R;  // size of the corner zones (flat corner: just the joint)
        const float rBL = (cl || cb) ? w : R, rBR = (cr || cb) ? w : R;

        auto strokeIn = [&] (juce::Rectangle<float> area, juce::FillType fill)
        {
            g.saveState();
            g.reduceClipRegion (area.getSmallestIntegerContainer());
            g.setFillType (fill);
            g.strokePath (p, juce::PathStrokeType (edgeWidth));
            g.restoreState();
        };

        auto lit    = juce::FillType (lightEdge);
        auto shaded = juce::FillType (darkEdge);

        // straight parts and the two corners that are completely lit / shaded
        strokeIn ({ b.getX(), b.getY(), rTL, rTL }, lit);                                                        // top left corner
        strokeIn ({ b.getX() + rTL, b.getY(), b.getWidth() - rTL - rTR, w }, lit);                               // top edge
        strokeIn ({ b.getX(), b.getY() + rTL, w, b.getHeight() - rTL - rBL }, lit);                              // left edge
        strokeIn ({ b.getRight() - rBR, b.getBottom() - rBR, rBR, rBR }, shaded);                                // bottom right corner
        strokeIn ({ b.getX() + rBL, b.getBottom() - w, b.getWidth() - rBL - rBR, w }, shaded);                   // bottom edge
        strokeIn ({ b.getRight() - w, b.getY() + rTR, w, b.getHeight() - rTR - rBR }, shaded);                   // right edge

        // top right and bottom left corner: gradient from the lit end of the arc to the shaded end
        const juce::Rectangle<float> trc (b.getRight() - rTR, b.getY(), rTR, rTR);
        const juce::Rectangle<float> blc (b.getX(), b.getBottom() - rBL, rBL, rBL);

        strokeIn (trc, juce::FillType (juce::ColourGradient (lightEdge, trc.getX(), trc.getY(),
                                                             darkEdge,  trc.getRight(), trc.getBottom(), false)));
        strokeIn (blc, juce::FillType (juce::ColourGradient (lightEdge, blc.getX(), blc.getY(),
                                                             darkEdge,  blc.getRight(), blc.getBottom(), false)));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (theme::fontButton); }
    juce::Font getPopupMenuFont() override                         { return theme::font (theme::fontButton); }
};
} // namespace gui
