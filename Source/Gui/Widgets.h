// Widgets.h
// GUI building blocks: ParamControl (knob / switch with value text), GroupBox, ParamPage,
// PresetSelector, IconButton, AboutOverlay.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <vector>
#include "Theme.h"

namespace gui
{
/** keyboard shortcut for the screenshot (the keypad lets it through to the editor) */
inline const int screenshotKeyCode = juce::KeyPress::F12Key;

//==============================================================================
/** How a parameter value is shown and how typed text is turned back into a value. */
struct ParamFormat
{
    /** value (in parameter units) -> text with unit */
    std::function<juce::String (float value)> toText;

    /** typed text -> parameter value (not yet rounded to the parameter resolution).
        Returns false if the text cannot be understood. Empty: no text entry. */
    std::function<bool (const juce::String& text, float& value)> fromText;
};

ParamFormat numberFormat (const juce::String& unit);   // "12.5 dB", "50 %"
ParamFormat frequencyFormat();                          // parameter in dBHz, shown as "630 Hz" / "1.25 kHz"
ParamFormat qFormat();                                  // parameter in dB, shown as the ISO 266 Q value

class KeypadOverlay;

//==============================================================================
/** One parameter: name on top, knob (or switch) in the middle, value text below.

    Mouse:  drag vertically (or horizontally) = change, Shift = fine
            wheel         = exactly one parameter step per notch
            double click  = default value
            click on the value text = on-screen keypad (also works with pen / touch; the keyboard
            works too; a tap outside cancels) or, for choice parameters, pick from a menu */
class ParamControl : public juce::Component
{
public:
    enum class Style { knob, toggle };

    // name, graphic and value form one block; the control is exactly as high as this block
    static constexpr int nameHeight = 28, graphicHeight = 64, valueHeight = 28, blockGap = 2;
    static constexpr int preferredHeight = nameHeight + blockGap + graphicHeight + blockGap + valueHeight;   // 124

    ParamControl (juce::RangedAudioParameter& parameter, const juce::String& label,
                  Style style, ParamFormat format = {});
    ~ParamControl() override;

    const juce::String& getParameterID() const noexcept   { return param.paramID; }
    float getValue() const noexcept                       { return value; }

    /** An inactive control is greyed out and ignores the mouse (the parameter keeps its value). */
    void setActive (bool shouldBeActive);
    bool isActive() const noexcept                        { return active; }

    /** applies typed text (rounded to the parameter step, clamped to the range) */
    bool commitText (const juce::String& text);
    /** the open on-screen keypad (nullptr if none) - used by the tests */
    juce::Component* getKeypad() const noexcept;

    void showChoiceMenu();                          // the menu of a choice parameter (also used by the preview tool)

    /** moves by exactly `numSteps` parameter steps */
    void stepBy (int numSteps);
    void resetToDefault();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void paintKnob (juce::Graphics&) const;
    void paintToggle (juce::Graphics&) const;
    float snap (float v) const;
    bool hasValueAction() const noexcept   { return choiceParam != nullptr || format.fromText != nullptr; }
    void showKeypad();
    void closeKeypad (bool commit, const juce::String& text);

    juce::RangedAudioParameter& param;
    juce::AudioParameterChoice* choiceParam;
    juce::String label;
    Style style;
    ParamFormat format;
    std::unique_ptr<juce::ParameterAttachment> attachment;

    float value = 0.0f;                         // parameter units
    float dragNorm = 0.0f;                      // un-rounded normalised position while dragging
    int lastDragDistance = 0;
    float wheelAccumulator = 0.0f;
    bool dragging = false, pressedOnValue = false, hover = false, active = true;

    juce::Rectangle<int> nameRect, graphicRect, valueRect;
    std::unique_ptr<KeypadOverlay> keypad;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamControl)
};

//==============================================================================
/** Controls in a rounded pocket (a little lower than the page, bevelled walls) with the caption below it. */
class GroupBox : public juce::Component
{
public:
    static constexpr int cellWidth     = 86;   // width of one control
    static constexpr int outerGap      = 6;    // free space between the group edge and the 3D frame (pocket)
    static constexpr int wallWidth     = 2;    // thickness of the bevelled walls (they lie inside the pocket)
    static constexpr int innerGap      = 6;    // free space between the pocket edge and the controls, on all sides
    static constexpr int captionHeight = 28;   // strip below the pocket for the caption
    static constexpr int captionLift   = 2;    // the caption text sits this much higher in that strip

    static constexpr int framePad = outerGap + innerGap;
    static constexpr int preferredHeight = ParamControl::preferredHeight + 2 * framePad + captionHeight;   // 172

    explicit GroupBox (const juce::String& captionText) : caption (captionText) {}

    ParamControl& add (std::unique_ptr<ParamControl> control);
    int getPreferredWidth() const noexcept   { return (int) controls.size() * cellWidth + 2 * framePad; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<float> getPocketBounds() const;

    juce::String caption;
    std::vector<std::unique_ptr<ParamControl>> controls;
};

//==============================================================================
/** Large manufacturer text in the middle of the first row (as in the original JSFX GUI). */
class LogoText : public juce::Component
{
public:
    explicit LogoText (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
};

//==============================================================================
/** A page of parameters: two rows, each a list of groups / spacers. */
class ParamPage : public juce::Component
{
public:
    static constexpr int margin = 8, topMargin = 12, bottomMargin = 6, hGap = 0, vGap = 0;

    /** width > 0: fixed width in pixels; width <= 0 (or no component): flexible, shares the free space */
    struct Item { juce::Component* component = nullptr; int width = 0; };

    GroupBox& addGroup (const juce::String& caption);
    LogoText& addLogo (const juce::String& text);
    void setRow (int row, std::vector<Item> items)   { rows[row] = std::move (items); resized(); }

    void resized() override;

private:
    static void layoutRow (juce::Rectangle<int> area, const std::vector<Item>& items);

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Item> rows[2];
};

//==============================================================================
/** Black inset field like a drop-down: shows the preset name, click opens the preset menu. */
class PresetSelector : public juce::Button
{
public:
    PresetSelector() : juce::Button ("preset") {}

    void setText (const juce::String& newText)
    {
        if (newText != text) { text = newText; repaint(); }
    }

    const juce::String& getText() const noexcept   { return text; }

    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    juce::String text { "Default" };
};

//==============================================================================
/** Options for popup menus: the menu becomes a child of the scaled content component. It therefore stays inside
    the plugin window (it opens in the direction that fits), is scaled with the window, has the same text size as
    the rest of the GUI and is part of a screenshot. */
juce::PopupMenu::Options menuOptions (juce::Component& from);

/** Square button with a symbol instead of text (menu symbol or close symbol). */
class IconButton : public juce::Button
{
public:
    enum class Icon { menu, close };

    explicit IconButton (Icon i) : juce::Button ({}), icon (i)   { setWantsKeyboardFocus (false); }
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    Icon icon;
};

/** The About "window": drawn inside the plugin window like the keypad. The plugin is dimmed, the panel is always
    in the centre and has a title bar with a close button and a frame like the plugin window. A click outside the
    panel, Escape or the close button close it. */
class AboutOverlay : public juce::Component
{
public:
    // panel layout (logical pixels)
    static constexpr int panelWidth = 360, titleHeight = 42, bodyPadTop = 22, bodyPadBottom = 26;
    static constexpr int nameRow = 44, textRow = 36, linkRow = 32;
    static constexpr int panelHeight = titleHeight + bodyPadTop + bodyPadBottom + nameRow + 2 * textRow + linkRow;

    AboutOverlay (const juce::String& pluginName, const juce::String& version, const juce::String& vendor,
                  const juce::String& websiteUrl, std::function<void()> onClose);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::Rectangle<int> getPanel() const   { return panel; }

private:
    juce::String name, version, vendor;
    std::function<void()> close;
    IconButton closeButton { IconButton::Icon::close };
    juce::HyperlinkButton link;
    juce::Rectangle<int> panel;
};
} // namespace gui
