// render_gui.cpp (developer tool, built with -DTWD_BUILD_TESTS=ON)
// Renders both pages of the editor into PNG files:  TWD_gui_render [output folder]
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

    const char* names[] = { "main", "options" };

    for (int page = 0; page < 2; ++page)
    {
        editor->showPage (page);
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);

        const auto file = outDir.getChildFile (juce::String ("gui_") + names[page] + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);

        if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
            return 2;

        std::printf ("%s  (%d x %d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    }

    return 0;
}
