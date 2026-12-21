// Theme.h
// All colours, fonts and the base size of the GUI live here - change them in this one file.
//
// Look: near-black, 3D (bevelled panels, glossy knobs, pill switches with a sphere thumb)
// with a blue accent - in the spirit of the Neural Amp Modeler plugin.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace gui::theme
{
// surfaces
inline const juce::Colour window      { 0xff0e0f11 };   // window background (bottom)
inline const juce::Colour windowTop   { 0xff1a1c1f };   // window background (top)
inline const juce::Colour toolbar     { 0xff1f2226 };   // toolbar strip (top)
inline const juce::Colour toolbarLow  { 0xff15171a };   // toolbar strip (bottom)
inline const juce::Colour panel       { 0xff1f2226 };   // group box (top)
inline const juce::Colour panelLow    { 0xff121417 };   // group box (bottom)
inline const juce::Colour captionBar  { 0xff0b0c0e };   // darker strip with the group caption
inline const juce::Colour outline     { 0xff343940 };   // light bevel edge
inline const juce::Colour outlineDark { 0xff050506 };   // dark bevel edge
inline const juce::Colour field       { 0xff2c3036 };   // buttons
inline const juce::Colour fieldHover  { 0xff3a3f47 };
inline const juce::Colour inset       { 0xff060607 };   // black inset fields

// knobs and switches
inline const juce::Colour knobLight   { 0xff5d626b };   // bevel ring, lit side
inline const juce::Colour knobDark    { 0xff08090a };   // bevel ring, shadow side
inline const juce::Colour knobFaceHi  { 0xff3b3e45 };   // face centre (lit)
inline const juce::Colour knobFaceLo  { 0xff0c0d0f };   // face edge
inline const juce::Colour track       { 0xff23262b };   // inactive arc / switch track
inline const juce::Colour accent      { 0xff3d8bff };   // active arc, selected button, caret
inline const juce::Colour accentDark  { 0xff1f56c4 };
inline const juce::Colour accentLight { 0xff7db2ff };

// text
inline const juce::Colour text        { 0xfff2f4f7 };
inline const juce::Colour textDim     { 0xffc3c9d2 };
inline const juce::Colour textFaint   { 0xff7e8691 };

// font sizes (logical pixels)
inline constexpr float fontLabel   = 17.0f;     // parameter names and values
inline constexpr float fontCaption = 16.0f;     // group captions
inline constexpr float fontButton  = 17.0f;     // toolbar buttons, preset field, menus
inline constexpr float fontTitle   = 23.0f;     // plugin name in the toolbar
inline constexpr float fontLogo    = 50.0f;     // manufacturer text

// size of the GUI in logical pixels; the whole GUI is scaled when the window is resized
inline constexpr int baseWidth     = 980;
inline constexpr int baseHeight    = 440;
inline constexpr int toolbarHeight = 52;

inline constexpr const char* typeface = "Segoe UI";     // falls back to the system default if missing

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (typeface, height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace gui::theme
