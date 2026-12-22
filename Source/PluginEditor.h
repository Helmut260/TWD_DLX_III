#pragma once

#include "PluginProcessor.h"
#include "Gui/LookAndFeel.h"
#include "Gui/Widgets.h"
#include "Gui/WinUtil.h"

//==============================================================================
/** Editor: toolbar on top (name, preset selector, Main / Options, About), two parameter pages below.

    The GUI is laid out in a fixed number of logical pixels and scaled when the window is resized
    (fixed aspect ratio); the window width is stored in the plugin state. */
class TwdDlxEditor : public juce::AudioProcessorEditor,
                     private juce::ValueTree::Listener,
                     private juce::AsyncUpdater
{
public:
    explicit TwdDlxEditor (TwdDlxAudioProcessor&);
    ~TwdDlxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void showPage (int index);                                   // 0 = Main, 1 = Options
    int getCurrentPage() const noexcept   { return currentPage; }

    /** the control of a parameter (nullptr if there is none); used by the tests */
    gui::ParamControl* findControl (const juce::String& paramID) const;

    /** the text shown in the preset field; used by the tests */
    juce::String getPresetText() const   { return presetSelector.getText(); }

private:
    struct Content : juce::Component
    {
        void paint (juce::Graphics&) override;
    };

    gui::ParamControl& addControl (gui::GroupBox&, const char* paramID, const char* label,
                                   gui::ParamControl::Style, gui::ParamFormat = {});
    void buildToolbar();
    void buildMainPage();
    void buildOptionsPage();

    void showPresetMenu();
    void handlePresetMenu (int result);
    void loadPresetFile (const juce::File&);
    void showAbout();
    void updatePresetText();

    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override;
    void handleAsyncUpdate() override;

    /** After "Open preset folder": the Explorer window can open behind a host window that is always on top;
        this timer looks for it for a few seconds and brings it to the front. */
    struct ExplorerRaiser : juce::Timer
    {
        void start (juce::String windowTitle) { title = std::move (windowTitle); attempts = 0; startTimer (150); }
        void timerCallback() override
        {
            if (winutil::raiseExplorerWindow (title.toWideCharPointer()) || ++attempts > 30)
                stopTimer();
        }

        juce::String title;
        int attempts = 0;
    };

    gui::GatewayLookAndFeel laf;
    TwdDlxAudioProcessor& proc;

    Content content;
    juce::Label nameLabel;
    gui::PresetSelector presetSelector;
    juce::TextButton mainButton { "Main" }, optionsButton { "Options" }, aboutButton { "About" };
    gui::ParamPage mainPage, optionsPage;

    std::vector<gui::ParamControl*> controls;
    gui::ParamControl* masterControl = nullptr;                   // greyed out unless the circuit is LTP
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    ExplorerRaiser explorerRaiser;
    juce::Array<juce::File> presetFiles;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<gui::AboutWindow> aboutWindow;

    int currentPage = 0;
    bool constructing = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwdDlxEditor)
};
