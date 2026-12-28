// render_gui.cpp (developer tool, built with -DTWD_BUILD_TESTS=ON)
// Renders both pages of the editor into PNG files:  TWD_gui_render [output folder] [window width]
// (and a third picture with the circuit set to CD 5E3, where LTP Master is greyed out)
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    // Segoe UI only exists on Windows. For previews on other systems a metrically similar font can be given with
    // the environment variable TWD_PREVIEW_FONT (path to a .ttf, e.g. Selawik, Microsoft's open Segoe UI substitute).
    if (const auto path = juce::SystemStats::getEnvironmentVariable ("TWD_PREVIEW_FONT", {}); path.isNotEmpty())
    {
        juce::MemoryBlock data;

        if (juce::File (path).loadFileAsData (data))
            juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface (
                juce::Typeface::createSystemTypefaceFor (data.getData(), data.getSize()));
    }

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    TwdDlxAudioProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> base (processor.createEditor());
    auto* editor = dynamic_cast<TwdDlxEditor*> (base.get());

    if (editor == nullptr)
        return 1;

    if (argc > 2)
        editor->setSize (juce::jmax (100, juce::String (argv[2]).getIntValue()),
                         juce::roundToInt (juce::String (argv[2]).getIntValue() * 422.0 / 838.0));

    processor.apvts.getParameter ("tube1")->setValueNotifyingHost (0.0f);      // Tube 1 = 12AY7 (button off)

    const char* names[] = { "main", "options", "main_cd" };

    for (int page = 0; page < 3; ++page)
    {
        if (page == 2)
            processor.apvts.getParameter ("mode")->setValueNotifyingHost (0.0f);

        editor->showPage (page == 1 ? 1 : 0);
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);

        const auto file = outDir.getChildFile (juce::String ("gui_") + names[page] + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);

        if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
            return 2;

        std::printf ("%s  (%d x %d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    }

    // fourth picture: the on-screen keypad of the Mid Freq control (with some digits typed)
    {
        processor.apvts.getParameter ("mode")->setValueNotifyingHost (1.0f);
        editor->showPage (0);
        auto* c = editor->findControl ("fm");

        if (c != nullptr)
        {
            const auto now = juce::Time::getCurrentTime();
            const juce::Point<float> pos (c->getWidth() * 0.5f, (c->getHeight() - 124) / 2 + 28 + 2 + 64 + 2 + 14.0f);
            juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pos, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                c, c, now, pos, now, 1, false);
            c->mouseDown (e);
            c->mouseUp (e);

            if (auto* kp = c->getKeypad())
            {
                kp->keyPressed (juce::KeyPress ('1', {}, '1'));
                kp->keyPressed (juce::KeyPress ('2', {}, '2'));
                kp->keyPressed (juce::KeyPress ('5', {}, '5'));

                auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
                const auto file = outDir.getChildFile ("gui_keypad.png");
                file.deleteFile();
                juce::FileOutputStream stream (file);

                if (stream.openedOk())
                    juce::PNGImageFormat().writeImageToStream (image, stream);
            }
        }
    }

    // the About overlay (the keypad is closed first) and the main menu: both inside the plugin window
    auto snapshot = [&] (const char* fileName)
    {
        // a few message loop rounds so that menus are laid out
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        const auto file = outDir.getChildFile (fileName);
        file.deleteFile();
        juce::FileOutputStream stream (file);

        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    };

    if (auto* c = editor->findControl ("fm"))
        if (auto* kp = c->getKeypad())
            kp->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));

    editor->showAbout();
    snapshot ("gui_about.png");
    editor->showAbout();                                       // closes it again

    editor->showMainMenu();
    snapshot ("gui_menu.png");
    juce::PopupMenu::dismissAllActiveMenus();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    return 0;
}
