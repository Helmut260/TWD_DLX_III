#include "PluginEditor.h"
#include "Gui/WinUtil.h"
#include "PluginInfo.h"

namespace
{
    using gui::ParamControl;
    using IDs = TwdDlxAudioProcessor::IDs;

    constexpr int kFirstPresetId = 100;
    // window size: 50 % ... 200 % of the base size (100 % = 838 x 418)
    constexpr int kMinWidth = gui::theme::baseWidth / 2, kMaxWidth = gui::theme::baseWidth * 2;
}

//==============================================================================
void TwdDlxEditor::Content::paint (juce::Graphics& g)
{
    using namespace gui::theme;

    const auto all = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (windowTop, 0.0f, 0.0f, windowLow, 0.0f, all.getBottom(), false));
    g.fillAll();

    // faint noise-like texture: fine horizontal lines
    g.setColour (juce::Colours::white.withAlpha (0.012f));
    for (int y = toolbarHeight; y < getHeight(); y += 3)
        g.fillRect (0, y, getWidth(), 1);

    // toolbar
    const auto bar = juce::Rectangle<float> (0.0f, 0.0f, all.getWidth(), (float) toolbarHeight);
    g.setColour (windowTop);
    g.fillRect (bar);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (0, toolbarHeight, getWidth(), 1);
    g.fillRect (0, 0, getWidth(), 1);

    // shadow below the toolbar
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, (float) toolbarHeight + 1.0f,
                                             juce::Colours::transparentBlack, 0.0f, (float) toolbarHeight + 9.0f, false));
    g.fillRect (0, toolbarHeight + 1, getWidth(), 8);

    // bevelled frame around the whole plugin
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRect (getLocalBounds().withTrimmedBottom (1), 1);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRect (getLocalBounds().reduced (1).withTrimmedTop (1), 1);
}

//==============================================================================
// the window size follows from the layout: two rows of groups, the main page has 7 + 2 controls in its lower row
static_assert (gui::theme::baseHeight == gui::theme::toolbarHeight + gui::ParamPage::topMargin
                                         + 2 * gui::GroupBox::preferredHeight + gui::ParamPage::bottomMargin,
               "baseHeight does not match the layout");
static_assert (gui::theme::baseWidth == 2 * gui::ParamPage::margin + 9 * gui::GroupBox::cellWidth + 4 * gui::GroupBox::framePad,
               "baseWidth does not match the layout");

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

    setWantsKeyboardFocus (true);        // F12 = screenshot
    setResizable (true, false);          // the host may resize the window; there is no resize corner (size: menu button)
    setResizeLimits (kMinWidth, kMinWidth * gui::theme::baseHeight / gui::theme::baseWidth,
                     kMaxWidth, kMaxWidth * gui::theme::baseHeight / gui::theme::baseWidth);
    getConstrainer()->setFixedAspectRatio ((double) gui::theme::baseWidth / (double) gui::theme::baseHeight);

    for (auto* parameter : proc.getParameters())
        parameter->addListener (&parameterWatcher);

    const int storedWidth = juce::jlimit (kMinWidth, kMaxWidth, (int) proc.apvts.state.getProperty ("uiWidth", gui::theme::baseWidth));
    setSize (storedWidth, juce::roundToInt ((double) storedWidth * gui::theme::baseHeight / gui::theme::baseWidth));

    constructing = false;
}

TwdDlxEditor::~TwdDlxEditor()
{
    for (auto* parameter : proc.getParameters())
        parameter->removeListener (&parameterWatcher);

    proc.apvts.state.removeListener (this);
    cancelPendingUpdate();
    explorerRaiser.stopTimer();
    modeAttachment.reset();
    about.reset();
    setLookAndFeel (nullptr);
}

void TwdDlxEditor::paint (juce::Graphics& g)
{
    g.fillAll (gui::theme::windowLow);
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
    nameLabel.setFont (font (fontTitle, true));
    nameLabel.setColour (juce::Label::textColourId, warm);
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

    content.addAndMakeVisible (menuButton);
    menuButton.onClick = [this] { showMainMenu(); };

    // left to right: name | preset selector | Main Options | menu button
    constexpr int h = 32, y = (toolbarHeight - h) / 2, buttonW = 82, aboutW = 32;
    constexpr int nameLeft = 22,        // window border -> plugin name
                  nameToPreset = 32,    // plugin name -> preset selector
                  presetToMain = 32,    // preset selector -> Main
                  radioToAbout = 8,     // Options -> menu button
                  aboutRight = 8;       // menu button -> window border

    nameLabel.setBorderSize ({ 0, 0, 0, 0 });                // the text starts exactly at the given x
    const int nameW = juce::GlyphArrangement::getStringWidthInt (font (fontTitle, true), plugininfo::name);
    nameLabel.setBounds (nameLeft, 0, nameW, toolbarHeight);

    const int aboutX = baseWidth - aboutRight - aboutW;
    const int mainX  = aboutX - radioToAbout - 2 * buttonW;
    const int presetX = nameLeft + nameW + nameToPreset;

    presetSelector.setBounds (presetX, y, juce::jmax (80, mainX - presetToMain - presetX), h);   // takes the free space
    mainButton.setBounds (mainX, y, buttonW, h);
    optionsButton.setBounds (mainX + buttonW, y, buttonW, h);
    menuButton.setBounds (aboutX, y, aboutW, h);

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
    masterControl = &addControl (splitter, IDs::master, "Master", Style::knob, gui::numberFormat (" %"));
    addControl (splitter, IDs::mode,   "Circuit",    Style::knob);

    // Master only has an effect in the LTP circuit (choice index 2): grey it out otherwise
    modeAttachment = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (IDs::mode),
                                                                  [this] (float v) { masterControl->setActive (v > 1.5f); });
    modeAttachment->sendInitialUpdate();

    mainPage.setRow (0, { { &input,  input.getPreferredWidth() },
                          { &logo,   0 },
                          { &output, output.getPreferredWidth() } });
    // no flexible spacer: the window is just wide enough for the two groups
    mainPage.setRow (1, { { &preamp,   preamp.getPreferredWidth() },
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
    // "*" behind the name: a value was changed after the preset was loaded / saved
    presetSelector.setText (proc.getPresetName() + (proc.isPresetModified() ? "*" : ""));
}

void TwdDlxEditor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    // (the listener also hears every parameter change in the sub trees, which is what updates the "*";
    // the window size is not part of a preset)
    juce::ignoreUnused (tree);
    if (property != juce::Identifier ("uiWidth") && property != juce::Identifier ("uiHeight"))
        triggerAsyncUpdate();
}

void TwdDlxEditor::valueTreeRedirected (juce::ValueTree& tree)
{
    // Loading a preset or a host state calls AudioProcessorValueTreeState::replaceState(), which does not change
    // the properties of the old state tree but replaces the whole tree. That is only reported here - without this
    // the preset field kept showing an old name.
    if (tree == proc.apvts.state)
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
    menu.addItem (5, "Save preset");
    menu.addItem (2, "Save preset as...");
    menu.addSeparator();
    menu.addItem (3, "Open preset folder");

    juce::Component::SafePointer<TwdDlxEditor> safe (this);

    menu.showMenuAsync (gui::menuOptions (presetSelector)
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
    else if (result == 5)
    {
        // saves under the name of the current preset; asks first if that file already exists
        const auto file = TwdDlxAudioProcessor::getPresetDirectory()
                              .getChildFile (proc.getPresetName() + TwdDlxAudioProcessor::presetExtension);

        auto save = [safe, file]
        {
            if (safe != nullptr && ! safe->proc.savePreset (file))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                                                        "The preset could not be saved:\n" + file.getFullPathName());
        };

        if (! file.existsAsFile())
            save();
        else
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle ("Save preset")
                                              .withMessage ("Overwrite the preset \"" + file.getFileNameWithoutExtension() + "\"?")
                                              .withButton ("Overwrite")
                                              .withButton ("Cancel")
                                              .withAssociatedComponent (this),
                                          [save] (int result) { if (result == 1) save(); });   // 1 = first button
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
        const auto folder = TwdDlxAudioProcessor::getPresetDirectory();
        folder.startAsProcess();
        explorerRaiser.start (folder.getFileName());       // Explorer may open behind an always-on-top host
    }
}

void TwdDlxEditor::loadPresetFile (const juce::File& file)
{
    if (proc.loadPreset (file))
        updatePresetText();
    else
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load preset",
                                                "This is not a valid preset file:\n" + file.getFullPathName());
}

//==============================================================================
void TwdDlxEditor::showAbout()
{
    if (about != nullptr)                                        // opening it again closes it
    {
        closeAbout();
        return;
    }

    juce::Component::SafePointer<TwdDlxEditor> safe (this);

    about = std::make_unique<gui::AboutOverlay> (plugininfo::name, plugininfo::version, plugininfo::vendor,
                                                 plugininfo::website,
                                                 [safe]
                                                 {
                                                     // not at once: the overlay is still in its own mouse / key handler
                                                     juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closeAbout(); });
                                                 });
    content.addAndMakeVisible (*about);
    about->setBounds (content.getLocalBounds());
    about->toFront (true);
    about->grabKeyboardFocus();
}

void TwdDlxEditor::closeAbout()
{
    about.reset();
    grabKeyboardFocus();
}

//==============================================================================
// size and main menu
void TwdDlxEditor::setGuiSize (int percent)
{
    const int w = juce::roundToInt ((double) gui::theme::baseWidth * percent / 100.0);
    setSize (w, juce::roundToInt ((double) w * gui::theme::baseHeight / gui::theme::baseWidth));
}

int TwdDlxEditor::getGuiSize() const
{
    return juce::roundToInt (100.0 * getWidth() / gui::theme::baseWidth);
}

void TwdDlxEditor::showMainMenu()
{
    // sizes in the preferred-number series R10 (ISO 266 third-octave steps)
    static constexpr int sizes[] = { 50, 63, 80, 100, 125, 160, 200 };
    static constexpr int firstSizeId = 100, screenshotId = 200, screenshotFolderId = 201, aboutId = 202;     // (static: used in the lambda below)

    juce::PopupMenu menu;
    const int current = getGuiSize();

    for (int i = 0; i < (int) std::size (sizes); ++i)
        menu.addItem (firstSizeId + i, "GUI size " + juce::String (sizes[i]) + " %", true, std::abs (current - sizes[i]) <= 1);

    menu.addSeparator();
    menu.addItem (screenshotId, "Screenshot (F12)");
    menu.addItem (screenshotFolderId, "Open screenshot folder");
    menu.addSeparator();
    menu.addItem (aboutId, "About");

    juce::Component::SafePointer<TwdDlxEditor> safe (this);

    menu.showMenuAsync (gui::menuOptions (menuButton).withTargetComponent (menuButton),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == screenshotId)
                                safe->takeScreenshot();
                            else if (result == screenshotFolderId)
                                safe->openScreenshotFolder();
                            else if (result == aboutId)
                                safe->showAbout();
                            else
                                safe->setGuiSize (sizes[result - firstSizeId]);
                        });
}

//==============================================================================
// screenshot
juce::Image TwdDlxEditor::captureWindow()
{
    // device pixels per logical pixel of this window (e.g. 1.75 at 175 % Windows scaling). JUCE does not
    // always know it (e.g. a host that is not DPI aware), so Windows is asked as well; the larger value counts.
    float scale = 1.0f;
    if (auto* peer = getPeer())
        scale = juce::jmax ((float) peer->getPlatformScaleFactor(),
                            (float) winutil::getWindowScale (peer->getNativeHandle()));
    else if (auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        scale = (float) display->scale;
    scale = juce::jmax (1.0f, scale);

    // menus, keypad and About overlay are children of the window: they are part of the picture
    return createComponentSnapshot (getLocalBounds(), true, scale);
}

juce::File TwdDlxEditor::nextScreenshotFile (const juce::File& folder)
{
    const juce::String prefix = juce::String (plugininfo::pluginId) + "_";
    int highest = 0;

    for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, prefix + "*.png"))
    {
        const auto digits = file.getFileNameWithoutExtension().substring (prefix.length());

        if (digits.isNotEmpty() && digits.containsOnly ("0123456789"))
            highest = juce::jmax (highest, digits.getIntValue());
    }

    return folder.getChildFile (prefix + juce::String (highest + 1).paddedLeft ('0', 4) + ".png");
}

void TwdDlxEditor::takeScreenshot()
{
    // the picture is taken first (an open menu is in it), so that the question below is not
    const auto image = captureWindow();
    juce::PopupMenu::dismissAllActiveMenus();

    juce::PopupMenu menu;
    menu.addItem (1, "Copy to clipboard");
    menu.addItem (2, "Save as file");
    menu.addSeparator();
    menu.addItem (3, "Cancel");

    juce::Component::SafePointer<TwdDlxEditor> safe (this);
    const auto centre = getScreenBounds().getCentre();

    menu.showMenuAsync (gui::menuOptions (content)
                            .withTargetScreenArea (juce::Rectangle<int> (centre.x, centre.y, 1, 1))
                            .withMinimumWidth (260),
                        [safe, image] (int choice)
                        {
                            if (safe == nullptr || choice < 1 || choice > 2)
                                return;

                            juce::MemoryOutputStream png;
                            juce::PNGImageFormat().writeImageToStream (image, png);

                            if (choice == 1)                                    // clipboard
                            {
                                const juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
                                std::vector<unsigned char> bgra ((size_t) data.width * (size_t) data.height * 4);

                                for (int y = 0; y < data.height; ++y)
                                    for (int x = 0; x < data.width; ++x)
                                    {
                                        const auto c = data.getPixelColour (x, y);
                                        auto* p = &bgra[((size_t) y * (size_t) data.width + (size_t) x) * 4];
                                        p[0] = c.getBlue();  p[1] = c.getGreen();  p[2] = c.getRed();  p[3] = 255;
                                    }

                                if (! winutil::copyImageToClipboard (bgra.data(), data.width, data.height,
                                                                     static_cast<const unsigned char*> (png.getData()), png.getDataSize()))
                                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Screenshot",
                                                                            "The picture could not be copied to the clipboard.");
                            }

                            if (choice == 2)                                    // file
                            {
                                const auto file = nextScreenshotFile (TwdDlxAudioProcessor::getScreenshotDirectory());

                                if (! file.replaceWithData (png.getData(), png.getDataSize()))
                                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Screenshot",
                                                                            "The file could not be saved:\n" + file.getFullPathName());
                            }
                        });
}

void TwdDlxEditor::openScreenshotFolder()
{
    const auto folder = TwdDlxAudioProcessor::getScreenshotDirectory();
    folder.createDirectory();
    folder.startAsProcess();
    explorerRaiser.start (folder.getFileName());           // Explorer may open behind an always-on-top host
}

bool TwdDlxEditor::keyPressed (const juce::KeyPress& key)
{
    if (key.getKeyCode() == gui::screenshotKeyCode && ! key.getModifiers().isAnyModifierKeyDown())
    {
        takeScreenshot();
        return true;
    }

    return false;
}
