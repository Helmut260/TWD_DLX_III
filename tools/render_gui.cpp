// render_gui.cpp (developer tool, built with -DTWD_BUILD_TESTS=ON)
// Renders both pages of the editor into PNG files:  TWD_gui_render [output folder] [window width]
// (and a third picture with the circuit set to CD 5E3, where LTP Master is greyed out)
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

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
                         juce::roundToInt (juce::String (argv[2]).getIntValue() * 434.0 / 870.0));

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
            const juce::Point<float> pos (c->getWidth() * 0.5f, (c->getHeight() - 118) / 2 + 24 + 3 + 62 + 3 + 13.0f);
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

    return 0;
}
