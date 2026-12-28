// Theme.h
// All colours, fonts and the base size of the GUI live here - change them in this one file.
//
// Look: dark blue-grey, flat surfaces with a 3D edge (knobs, buttons and group frames), with a yellow
// accent for everything that is active (buttonOn, buttonOnLight, buttonOnDark).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace gui::theme
{
// surfaces
inline const juce::Colour windowTop   { 0xff303840 };   // RGB (48, 56, 64): window background (top) and toolbar
inline const juce::Colour windowLow   { 0xff202830 };   // RGB (32, 40, 48): window background (bottom)
inline const juce::Colour outline     { 0xff343940 };   // light bevel edge
inline const juce::Colour warm        { 0xffffe0c0 };   // RGB (255, 224, 192): logo, plugin name, group captions
inline const juce::Colour inset       { 0xff060607 };   // black inset fields

// knobs, buttons and group frames
// knob: the flat surface of the knobs and of the buttons in the off state
// knobLight / knobDark: the 3D edge (bevel) of the knobs, of the buttons in the off state and of the group frames.
//   Light comes from the top left. Raised parts (knobs, buttons) are lit on the top and left and shaded on the
//   bottom and right; the group frames are pockets, so it is the other way round: shaded on the top and left,
//   lit on the bottom and right.
inline const juce::Colour knob        { 0xff283038 };   // RGB (40, 48, 56)
inline const juce::Colour knobLight   { 0xff485058 };   // RGB (72, 80, 88): bevel, lit side
inline const juce::Colour knobDark    { 0xff081018 };   // RGB (8, 16, 24): bevel, shadow side
// the accent colour: buttons in the ON state, knob pointers, selections, highlights, the arrow of the preset field
// buttonOn:      flat face of the buttons in the ON state
// buttonOnLight: 3D edge of the ON buttons on the lit side (top and left); also the colour of the knob pointers
// buttonOnDark:  3D edge of the ON buttons on the shadow side (bottom and right)
inline const juce::Colour buttonOn      { 0xffc0a000 };   // RGB (192, 160, 0)
inline const juce::Colour buttonOnLight { 0xffe0c000 };   // RGB (224, 192, 0)
inline const juce::Colour buttonOnDark  { 0xff806000 };   // RGB (128, 96, 0)


// text
inline const juce::Colour text        { 0xffffe0c0 };   // RGB (255, 224, 192) = warm (trial): preset field, parameter names and values, buttons (off), menus, About title and version, keypad title
inline const juce::Colour textDim     { 0xffc0c0c0 };   // RGB (192, 192, 192): secondary text (menu headers)
inline const juce::Colour url         { 0xffc0e0ff };   // RGB (192, 224, 255): link to the website (About overlay)
inline const juce::Colour textDark    { 0xff000000 };   // RGB (0, 0, 0): text on the buttons in the ON state

// font sizes (logical pixels)
inline constexpr float fontLabel   = 24.0f;     // parameter names and values
inline constexpr float fontCaption = 24.0f;     // group captions
inline constexpr float fontButton  = 24.0f;     // toolbar buttons, preset field, menus
inline constexpr float fontTitle   = 32.0f;     // plugin name in the toolbar
inline constexpr float fontLogo    = 70.0f;     // manufacturer text
inline constexpr float fontUrl     = 20.0f;     // link to the website (About overlay)

// size of the GUI in logical pixels; the whole GUI is scaled when the window is resized
inline constexpr int baseWidth     = 838;
inline constexpr int baseHeight    = 418;
inline constexpr int toolbarHeight = 48;

inline constexpr const char* typeface = "Segoe UI";     // falls back to the system default if missing

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (typeface, height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace gui::theme
