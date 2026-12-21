// Theme.h
// All colours, fonts and the base size of the GUI live here - change them in this one file.
//
// Look: flat, dark, minimal (inspired by modern amp plugins): neutral charcoal surfaces,
// thin outlines, one accent colour for values and selected states.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace gui::theme
{
// surfaces
inline const juce::Colour window      { 0xff16181b };   // window background
inline const juce::Colour toolbar     { 0xff1d2024 };   // toolbar strip
inline const juce::Colour panel       { 0xff1b1e22 };   // inside of a parameter group
inline const juce::Colour outline     { 0xff30353c };   // group / field outlines
inline const juce::Colour field       { 0xff262a30 };   // buttons, selector
inline const juce::Colour fieldHover  { 0xff2f343b };

// knobs and switches
inline const juce::Colour knobBody    { 0xff2b3037 };
inline const juce::Colour knobRim     { 0xff434a54 };
inline const juce::Colour track       { 0xff353a42 };   // inactive arc / switch track
inline const juce::Colour accent      { 0xfff2a93b };   // active arc, selected button, caret

// text
inline const juce::Colour text        { 0xffe9ebee };
inline const juce::Colour textDim     { 0xff9ba3ae };
inline const juce::Colour textFaint   { 0xff6b727c };

// size of the GUI in logical pixels; the whole GUI is scaled when the window is resized
inline constexpr int baseWidth     = 900;
inline constexpr int baseHeight    = 400;
inline constexpr int toolbarHeight = 46;

inline constexpr const char* typeface = "Segoe UI";     // falls back to the system default if missing

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (typeface, height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace gui::theme
