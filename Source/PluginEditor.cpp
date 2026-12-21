#include "PluginEditor.h"

namespace
{
    using gui::ParamControl;
    using IDs = TwdDlxAudioProcessor::IDs;

    constexpr int kFirstPresetId = 100;
    constexpr int kMinWidth = 600, kMaxWidth = 1800;
}

//==============================================================================
void TwdDlxEditor::Content::paint (juce::Graphics& g)
{
    using namespace gui::theme;

    g.fillAll (window);
    g.setColour (toolbar);
    g.fillRect (0, 0, getWidth(), toolbarHeight);
    g.setColour (outline);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);
}

//==============================================================================
TwdDlxEditor::TwdDlxEditor (TwdDlxAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (content);

    buildToolbar();
    buildMainPage();
    buildOptionsPage();
    showPage (0);

    proc.apvts.state.addListener (this);

    setResizable (true, true);
    setResizeLimits (kMinWidth, kMinWidth * gui::theme::baseHeight / gui::theme::baseWidth,
                     kMaxWidth, kMaxWidth * gui::theme::baseHeight / gui::theme::baseWidth);
    getConstrainer()->setFixedAspectRatio ((double) gui::theme::baseWidth / (double) gui::theme::baseHeight);

    const int storedWidth = juce::jlimit (kMinWidth, kMaxWidth, (int) proc.apvts.state.getProperty ("uiWidth", gui::theme::baseWidth));
    setSize (storedWidth, juce::roundToInt ((double) storedWidth * gui::theme::baseHeight / gui::theme::baseWidth));

    constructing = false;
}

TwdDlxEditor::~TwdDlxEditor()
{
    proc.apvts.state.removeListener (this);
    cancelPendingUpdate();
    aboutWindow.reset();
    setLookAndFeel (nullptr);
}

void TwdDlxEditor::paint (juce::Graphics& g)
{
    g.fillAll (gui::theme::window);
}

void TwdDlxEditor::resized()
{
    using namespace gui::theme;

    const float scale = (float) getWidth() / (float) baseWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, baseWidth, baseHeight);

    if (! constructing)
        proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}

//==============================================================================
gui::ParamControl& TwdDlxEditor::addControl (gui::GroupBox& group, const char* paramID, const char* label,
                                             ParamControl::Style style, gui::ParamFormat format)
{
    auto* parameter = proc.apvts.getParameter (paramID);
    jassert (parameter != nullptr);

    auto& control = group.add (std::make_unique<ParamControl> (*parameter, label, style, std::move (format)));
    controls.push_back (&control);
    return control;
}

gui::ParamControl* TwdDlxEditor::findControl (const juce::String& paramID) const
{
    for (auto* c : controls)
        if (c->getParameterID() == paramID)
            return c;

    return nullptr;
}

//==============================================================================
void TwdDlxEditor::buildToolbar()
{
    using namespace gui::theme;

    content.addAndMakeVisible (nameLabel);
    nameLabel.setText (plugininfo::name, juce::dontSendNotification);
    nameLabel.setFont (font (19.0f, true));
    nameLabel.setColour (juce::Label::textColourId, text);
    nameLabel.setInterceptsMouseClicks (false, false);

    content.addAndMakeVisible (presetSelector);
    presetSelector.onClick = [this] { showPresetMenu(); };

    for (auto* b : { &mainButton, &optionsButton })
    {
        content.addAndMakeVisible (*b);
        b->setRadioGroupId (1);
        b->setClickingTogglesState (true);
    }

    mainButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    optionsButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    mainButton.onClick    = [this] { showPage (0); };
    optionsButton.onClick = [this] { showPage (1); };

    content.addAndMakeVisible (aboutButton);
    aboutButton.onClick = [this] { showAbout(); };

    // left to right: name | preset selector | Main Options | ... | About
    constexpr int y = 9, h = 28, buttonW = 78;
    int x = 18;
    nameLabel.setBounds (x, 0, 140, toolbarHeight);          x += 150;
    presetSelector.setBounds (x, y, 250, h);                 x += 250 + 28;
    mainButton.setBounds (x, y, buttonW, h);
    optionsButton.setBounds (x + buttonW, y, buttonW, h);
    aboutButton.setBounds (baseWidth - 18 - buttonW, y, buttonW, h);

    updatePresetText();
}

void TwdDlxEditor::buildMainPage()
{
    using Style = ParamControl::Style;

    content.addAndMakeVisible (mainPage);
    mainPage.setBounds (0, gui::theme::toolbarHeight, gui::theme::baseWidth, gui::theme::baseHeight - gui::theme::toolbarHeight);

    auto& input = mainPage.addGroup ("Input");
    addControl (input, IDs::gin, "Gain", Style::knob, gui::numberFormat (" dB"));

    auto& logo = mainPage.addLogo (plugininfo::vendor);

    auto& output = mainPage.addGroup ("Output");
    addControl (output, IDs::gout, "Gain", Style::knob, gui::numberFormat (" dB"));

    auto& preamp = mainPage.addGroup ("Pre Amp");
    addControl (preamp, IDs::tube1,  "Tube 1",  Style::toggle);
    addControl (preamp, IDs::vol,    "Volume",  Style::knob, gui::numberFormat (" %"));
    addControl (preamp, IDs::bass,   "Bass",    Style::knob, gui::numberFormat (" %"));
    addControl (preamp, IDs::mid,    "Mid",     Style::knob, gui::numberFormat (" %"));
    addControl (preamp, IDs::treble, "Treble",  Style::knob, gui::numberFormat (" %"));
    addControl (preamp, IDs::fm,     "Freq",    Style::knob, gui::frequencyFormat());
    addControl (preamp, IDs::qm,     "Q",       Style::knob, gui::qFormat());

    auto& splitter = mainPage.addGroup ("Phase Splitter");
    addControl (splitter, IDs::master, "LTP Master", Style::knob, gui::numberFormat (" %"));
    addControl (splitter, IDs::mode,   "Circuit",    Style::knob);

    mainPage.setRow (0, { { &input,  input.getPreferredWidth() },
                          { &logo,   0 },
                          { &output, output.getPreferredWidth() } });
    mainPage.setRow (1, { { &preamp,   preamp.getPreferredWidth() },
                          { nullptr,   0 },
                          { &splitter, splitter.getPreferredWidth() } });
}

void TwdDlxEditor::buildOptionsPage()
{
    using Style = ParamControl::Style;

    content.addAndMakeVisible (optionsPage);
    optionsPage.setBounds (0, gui::theme::toolbarHeight, gui::theme::baseWidth, gui::theme::baseHeight - gui::theme::toolbarHeight);

    auto& power = optionsPage.addGroup ("Power");
    addControl (power, IDs::sag, "Sag", Style::knob, gui::numberFormat (" %"));

    auto& resonance = optionsPage.addGroup ("Speaker Resonance");
    addControl (resonance, IDs::gpPre,  "Pre Gain",  Style::knob, gui::numberFormat (" dB"));
    addControl (resonance, IDs::gpPost, "Post Gain", Style::knob, gui::numberFormat (" dB"));
    addControl (resonance, IDs::fp,     "Freq",      Style::knob, gui::frequencyFormat());
    addControl (resonance, IDs::qp,     "Qts",       Style::knob, gui::qFormat());

    auto& inductance = optionsPage.addGroup ("Speaker Inductance");
    addControl (inductance, IDs::gsPre,  "Pre Gain",  Style::knob, gui::numberFormat (" dB"));
    addControl (inductance, IDs::gsPost, "Post Gain", Style::knob, gui::numberFormat (" dB"));
    addControl (inductance, IDs::fs,     "Freq",      Style::knob, gui::frequencyFormat());

    // first row stays empty, as in the original GUI
    optionsPage.setRow (1, { { &power,      power.getPreferredWidth() },
                             { nullptr,     0 },
                             { &resonance,  resonance.getPreferredWidth() },
                             { &inductance, inductance.getPreferredWidth() } });
}

void TwdDlxEditor::showPage (int index)
{
    currentPage = index == 1 ? 1 : 0;
    mainPage.setVisible (currentPage == 0);
    optionsPage.setVisible (currentPage == 1);
    mainButton.setToggleState (currentPage == 0, juce::dontSendNotification);
    optionsButton.setToggleState (currentPage == 1, juce::dontSendNotification);
}

//==============================================================================
// presets
void TwdDlxEditor::updatePresetText()
{
    presetSelector.setText (proc.getPresetName());
}

void TwdDlxEditor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    // (the listener also hears every parameter change in the sub trees: only react to the name)
    if (tree == proc.apvts.state && property == juce::Identifier ("presetName"))
        triggerAsyncUpdate();
}

void TwdDlxEditor::handleAsyncUpdate()
{
    updatePresetText();
}

void TwdDlxEditor::showPresetMenu()
{
    presetFiles = TwdDlxAudioProcessor::getPresetDirectory()
                      .findChildFiles (juce::File::findFiles, false, juce::String ("*") + TwdDlxAudioProcessor::presetExtension);
    presetFiles.sort();

    const auto current = proc.getPresetName();

    juce::PopupMenu menu;

    for (int i = 0; i < presetFiles.size(); ++i)
    {
        const auto name = presetFiles[i].getFileNameWithoutExtension();
        menu.addItem (kFirstPresetId + i, name, true, name == current);
    }

    if (! presetFiles.isEmpty())
        menu.addSeparator();

    menu.addItem (1, "Load preset file...");
    menu.addItem (2, "Save preset as...");
    menu.addSeparator();
    menu.addItem (3, "Open preset folder");

    juce::Component::SafePointer<TwdDlxEditor> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetComponent (presetSelector)
                            .withMinimumWidth (presetSelector.getWidth()),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result != 0)
                                safe->handlePresetMenu (result);
                        });
}

void TwdDlxEditor::handlePresetMenu (int result)
{
    juce::Component::SafePointer<TwdDlxEditor> safe (this);

    if (result >= kFirstPresetId)
    {
        const int index = result - kFirstPresetId;

        if (juce::isPositiveAndBelow (index, presetFiles.size()))
            loadPresetFile (presetFiles[index]);
    }
    else if (result == 1)
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Load preset", TwdDlxAudioProcessor::getPresetDirectory(),
                                                           juce::String ("*") + TwdDlxAudioProcessor::presetExtension + ";*.xml");

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe] (const juce::FileChooser& chooser)
                                  {
                                      const auto file = chooser.getResult();

                                      if (safe != nullptr && file.existsAsFile())
                                          safe->loadPresetFile (file);
                                  });
    }
    else if (result == 2)
    {
        const auto suggestion = TwdDlxAudioProcessor::getPresetDirectory()
                                    .getChildFile (proc.getPresetName() + TwdDlxAudioProcessor::presetExtension);

        fileChooser = std::make_unique<juce::FileChooser> ("Save preset", suggestion,
                                                           juce::String ("*") + TwdDlxAudioProcessor::presetExtension);

        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [safe] (const juce::FileChooser& chooser)
                                  {
                                      auto file = chooser.getResult();

                                      if (safe == nullptr || file == juce::File())
                                          return;

                                      if (! file.hasFileExtension (TwdDlxAudioProcessor::presetExtension))
                                          file = file.getParentDirectory().getChildFile (file.getFileName() + TwdDlxAudioProcessor::presetExtension);

                                      if (! safe->proc.savePreset (file))
                                          juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                                                                                  "The preset could not be saved:\n" + file.getFullPathName());
                                  });
    }
    else if (result == 3)
    {
        TwdDlxAudioProcessor::getPresetDirectory().startAsProcess();
    }
}

void TwdDlxEditor::loadPresetFile (const juce::File& file)
{
    if (! proc.loadPreset (file))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load preset",
                                                "This is not a valid preset file:\n" + file.getFullPathName());
}

//==============================================================================
void TwdDlxEditor::showAbout()
{
    if (aboutWindow == nullptr)
        aboutWindow = std::make_unique<gui::AboutWindow> (plugininfo::name, plugininfo::version, plugininfo::vendor);

    aboutWindow->centreAroundComponent (this, aboutWindow->getWidth(), aboutWindow->getHeight());
    aboutWindow->setVisible (true);
    aboutWindow->toFront (true);
}
