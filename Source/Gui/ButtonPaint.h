// ButtonPaint.h
// The look of a toolbar button (also used for the on/off buttons of the parameters):
// flat face, outer corner radius 8 (inner 6), raised 2 px edge (light from the top left: light edge on the
// top and left, dark edge on the bottom and right - the opposite of the recessed group frames).
#pragma once

#include "Theme.h"
#include <utility>

namespace gui
{
inline void drawGatewayButton (juce::Graphics& g, juce::Rectangle<int> bounds, bool on, bool isMouseOver, bool isButtonDown,
                               bool cl = false, bool cr = false, bool ct = false, bool cb = false)
{
    using namespace theme;

    constexpr float corner = 7.0f;                               // centre line of the edge: outer radius 8, inner radius 6
    const auto r = bounds.toFloat().reduced (1.0f);                 // the 2 px edge lies inside the bounds

    // Off: the face is theme::knob (like the knobs) and the edge is knobLight / knobDark (like the knobs).
    // On: flat amber (mean of the former amber gradient) with a lighter / darker amber edge.
    auto face = on ? juce::Colour (0xffc59d2c) : knob;
    auto lightEdge = on ? face.brighter (0.7f) : knobLight;
    auto darkEdge  = on ? face.darker (0.8f)   : knobDark;

    if (isMouseOver && ! on)  face = face.brighter (0.15f);
    if (isButtonDown)         { face = face.darker (0.15f); std::swap (lightEdge, darkEdge); }

    juce::Path p;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner,
                           ! (cl || ct), ! (cr || ct), ! (cl || cb), ! (cr || cb));

    g.setColour (face);
    g.fillPath (p);

    // edge: light on the top and left, dark on the bottom and right. In the rounded corners at the top right
    // and bottom left the colour changes smoothly along the arc (no hard cut at 45 degrees).
    const auto b = bounds.toFloat();
    const float R = 8.0f;                                            // outer corner radius
    const float w = 2.0f;                                            // edge width
    const float rTL = (cl || ct) ? w : R, rTR = (cr || ct) ? w : R;  // size of the corner zones (flat corner: just the joint)
    const float rBL = (cl || cb) ? w : R, rBR = (cr || cb) ? w : R;

    auto strokeIn = [&] (juce::Rectangle<float> area, juce::FillType fill)
    {
        g.saveState();
        g.reduceClipRegion (area.getSmallestIntegerContainer());
        g.setFillType (fill);
        g.strokePath (p, juce::PathStrokeType (2.0f));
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
} // namespace gui
