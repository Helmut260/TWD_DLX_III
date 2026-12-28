// Headless test of the JUCE wrapper: layouts, mono/stereo processing, state save/restore.
#include "PluginEditor.h"
#include "NumberText.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static void fillSine (juce::AudioBuffer<float>& b, int offset, float amp)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, amp * std::sin (0.0285f * (float) (offset + i)));
}


static juce::MouseEvent makeEvent (juce::Component& c, juce::Point<float> pos, int clicks = 1,
                                   juce::Point<float> downPos = {}, bool dragged = false,
                                   juce::ModifierKeys mods = {})
{
    const auto now = juce::Time::getCurrentTime();
    if (downPos == juce::Point<float>())  downPos = pos;
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, mods,
                             juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                             juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                             juce::MouseInputSource::defaultTiltY, &c, &c, now, downPos, now, clicks, dragged);
}

static float paramValue (TwdDlxAudioProcessor& proc, const char* id)
{
    auto* p = proc.apvts.getParameter (id);
    return p->convertFrom0to1 (p->getValue());
}

static void setParam (TwdDlxAudioProcessor& proc, const char* id, float value)
{
    auto* p = proc.apvts.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

static bool near (float a, float b) { return std::abs (a - b) < 1e-4f; }

static void testGui (TwdDlxAudioProcessor& proc)
{
    using IDs = TwdDlxAudioProcessor::IDs;

    std::unique_ptr<juce::AudioProcessorEditor> base (proc.createEditor());
    auto* ed = dynamic_cast<TwdDlxEditor*> (base.get());
    CHECK (ed != nullptr, "createEditor() did not return a TwdDlxEditor");
    if (ed == nullptr) return;

    CHECK (ed->getWidth() == 838 && ed->getHeight() == 418, "unexpected editor size %d x %d", ed->getWidth(), ed->getHeight());

    // every parameter has a control
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            CHECK (ed->findControl (rp->paramID) != nullptr, "no control for parameter %s", rp->paramID.toRawUTF8());

    // LTP Master is only active in the LTP circuit (choice index 2)
    {
        auto* master = ed->findControl (IDs::master);
        setParam (proc, IDs::mode, 0.0f);
        CHECK (! master->isActive() && ! master->isEnabled(), "LTP Master must be greyed out for circuit CD 5E3");
        setParam (proc, IDs::mode, 1.0f);
        CHECK (! master->isActive(), "LTP Master must be greyed out for circuit CD BAL");
        setParam (proc, IDs::mode, 2.0f);
        CHECK (master->isActive() && master->isEnabled(), "LTP Master must be active for circuit LTP");
    }

    // pages
    ed->showPage (1);  CHECK (ed->getCurrentPage() == 1, "page switch to Options failed");
    ed->showPage (0);  CHECK (ed->getCurrentPage() == 0, "page switch to Main failed");

    // mouse wheel: exactly one parameter step per notch (vol: step 2.5)
    auto* vol = ed->findControl (IDs::vol);
    juce::MouseWheelDetails notch;  notch.deltaX = 0.0f;  notch.deltaY = 0.234f;  notch.isReversed = false;  notch.isSmooth = false;  notch.isInertial = false;
    const auto centre = vol->getLocalBounds().getCentre().toFloat();
    setParam (proc, IDs::vol, 50.0f);
    vol->mouseWheelMove (makeEvent (*vol, centre), notch);
    CHECK (near (paramValue (proc, IDs::vol), 52.5f), "wheel up: expected 52.5, got %f", paramValue (proc, IDs::vol));
    notch.deltaY = -0.234f;
    for (int i = 0; i < 3; ++i) vol->mouseWheelMove (makeEvent (*vol, centre), notch);
    CHECK (near (paramValue (proc, IDs::vol), 45.0f), "wheel down x3: expected 45, got %f", paramValue (proc, IDs::vol));
    notch.deltaY = 1.2f;                                    // a fast spin of one event is still one step
    vol->mouseWheelMove (makeEvent (*vol, centre), notch);
    CHECK (near (paramValue (proc, IDs::vol), 47.5f), "large wheel delta: expected 47.5, got %f", paramValue (proc, IDs::vol));

    // wheel on a choice parameter and on the switch
    setParam (proc, IDs::mode, 2.0f);
    ed->findControl (IDs::mode)->mouseWheelMove (makeEvent (*ed->findControl (IDs::mode), centre), notch);
    CHECK (near (paramValue (proc, IDs::mode), 2.0f), "wheel up on the last choice must stay at the end");
    notch.deltaY = -0.234f;
    ed->findControl (IDs::mode)->mouseWheelMove (makeEvent (*ed->findControl (IDs::mode), centre), notch);
    CHECK (near (paramValue (proc, IDs::mode), 1.0f), "wheel down on choice: expected 1, got %f", paramValue (proc, IDs::mode));

    // double click = default value (vol 50, mode LTP = 2, fm 56)
    vol->mouseDoubleClick (makeEvent (*vol, centre, 2));
    CHECK (near (paramValue (proc, IDs::vol), 50.0f), "double click: expected default 50, got %f", paramValue (proc, IDs::vol));
    ed->findControl (IDs::mode)->mouseDoubleClick (makeEvent (*ed->findControl (IDs::mode), centre, 2));
    CHECK (near (paramValue (proc, IDs::mode), 2.0f), "double click on choice: expected default 2");

    // dragging: 22 px up = +10 % of the range (220 px for the full range); Shift = 1/7 of that
    setParam (proc, IDs::vol, 50.0f);
    {
        const auto down = centre;
        vol->mouseDown (makeEvent (*vol, down));
        vol->mouseDrag (makeEvent (*vol, down + juce::Point<float> (0.0f, -22.0f), 1, down, true));
        vol->mouseUp   (makeEvent (*vol, down + juce::Point<float> (0.0f, -22.0f), 1, down, true));
        CHECK (near (paramValue (proc, IDs::vol), 60.0f), "drag up 22 px: expected 60, got %f", paramValue (proc, IDs::vol));

        vol->mouseDown (makeEvent (*vol, down));
        vol->mouseDrag (makeEvent (*vol, down + juce::Point<float> (0.0f, 70.0f), 1, down, true));
        vol->mouseUp   (makeEvent (*vol, down + juce::Point<float> (0.0f, 70.0f), 1, down, true));
        CHECK (near (paramValue (proc, IDs::vol), 27.5f), "drag down 70 px: expected 27.5, got %f", paramValue (proc, IDs::vol));

        setParam (proc, IDs::vol, 50.0f);
        vol->mouseDown (makeEvent (*vol, down));
        const auto shiftDrag = makeEvent (*vol, down + juce::Point<float> (0.0f, -105.0f), 1, down, true, juce::ModifierKeys (juce::ModifierKeys::shiftModifier));
        vol->mouseDrag (shiftDrag);
        vol->mouseUp (shiftDrag);
        CHECK (near (paramValue (proc, IDs::vol), 50.0f + 7.5f), "shift drag 105 px: expected 57.5, got %f", paramValue (proc, IDs::vol));
    }

    // what a host sees when the user operates the plugin GUI: gesture start, value changes, gesture end
    {
        struct Spy : juce::AudioProcessorParameter::Listener
        {
            int values = 0, begins = 0, ends = 0;
            void parameterValueChanged (int, float) override { ++values; }
            void parameterGestureChanged (int, bool starting) override { (starting ? begins : ends)++; }
        } spy;

        auto* volParam = proc.apvts.getParameter (IDs::vol);
        volParam->addListener (&spy);
        setParam (proc, IDs::vol, 50.0f);
        spy = {};

        const auto c = vol->getLocalBounds().getCentre().toFloat();
        vol->mouseWheelMove (makeEvent (*vol, c), notch);                      // wheel: one complete gesture
        CHECK (spy.begins == 1 && spy.ends == 1 && spy.values >= 1,
               "host notification for wheel: begin %d, changes %d, end %d", spy.begins, spy.values, spy.ends);

        spy = {};
        vol->mouseDoubleClick (makeEvent (*vol, c, 2));
        CHECK (spy.begins == 1 && spy.ends == 1 && spy.values >= 1,
               "host notification for double click: begin %d, changes %d, end %d", spy.begins, spy.values, spy.ends);

        volParam->removeListener (&spy);
        setParam (proc, IDs::vol, 50.0f);
    }

    // on-screen keypad: click on the value text opens it, digits + OK commit, a tap outside cancels
    {
        setParam (proc, IDs::vol, 50.0f);
        CHECK (vol->getWidth() == 86 && vol->getHeight() == 124, "control size %d x %d, expected 86 x 124", vol->getWidth(), vol->getHeight());
        const juce::Point<float> valuePos (vol->getWidth() * 0.5f, (vol->getHeight() - 124) / 2 + 28 + 2 + 64 + 2 + 14.0f);

        vol->mouseDown (makeEvent (*vol, valuePos));
        vol->mouseUp   (makeEvent (*vol, valuePos));
        auto* kp = vol->getKeypad();
        CHECK (kp != nullptr, "keypad did not open");

        if (kp != nullptr)
        {
            kp->keyPressed (juce::KeyPress ('3', {}, '3'));
            kp->keyPressed (juce::KeyPress ('5', {}, '5'));
            kp->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
            CHECK (near (paramValue (proc, IDs::vol), 35.0f), "keypad 35 + OK: got %f", paramValue (proc, IDs::vol));
            CHECK (vol->getKeypad() == nullptr, "keypad did not close after OK");
        }

        vol->mouseDown (makeEvent (*vol, valuePos));
        vol->mouseUp   (makeEvent (*vol, valuePos));
        kp = vol->getKeypad();
        CHECK (kp != nullptr, "keypad did not open (2)");

        if (kp != nullptr)
        {
            kp->keyPressed (juce::KeyPress ('9', {}, '9'));
            kp->mouseDown (makeEvent (*kp, { 2.0f, 2.0f }));          // tap outside the keypad panel
            CHECK (near (paramValue (proc, IDs::vol), 35.0f), "tap outside must cancel: got %f", paramValue (proc, IDs::vol));
            CHECK (vol->getKeypad() == nullptr, "keypad did not close after a tap outside");
        }

        juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        setParam (proc, IDs::vol, 50.0f);
    }

    // numeric entry is rounded to the parameter resolution and clamped
    CHECK (vol->commitText ("2,7"), "commitText 2,7 rejected");
    CHECK (near (paramValue (proc, IDs::vol), 2.5f), "typed 2,7: expected 2.5, got %f", paramValue (proc, IDs::vol));
    vol->commitText ("150");
    CHECK (near (paramValue (proc, IDs::vol), 100.0f), "typed 150: expected 100, got %f", paramValue (proc, IDs::vol));
    CHECK (! vol->commitText ("abc"), "text without a number must be rejected");
    CHECK (near (paramValue (proc, IDs::vol), 100.0f), "rejected text must not change the value");

    ed->findControl (IDs::gin)->commitText ("-3.2 dB");
    CHECK (near (paramValue (proc, IDs::gin), -3.0f), "typed -3.2 dB: expected -3 (step 0.5), got %f", paramValue (proc, IDs::gin));

    ed->findControl (IDs::fm)->commitText ("700 Hz");                  // 56.9 dBHz -> 57
    CHECK (near (paramValue (proc, IDs::fm), 57.0f), "typed 700 Hz: expected 57 dBHz, got %f", paramValue (proc, IDs::fm));
    ed->findControl (IDs::fs)->commitText ("1,25k");                   // 61.9 dBHz -> 62
    CHECK (near (paramValue (proc, IDs::fs), 62.0f), "typed 1,25k: expected 62 dBHz, got %f", paramValue (proc, IDs::fs));
    ed->findControl (IDs::fs)->commitText ("2k");                      // "k" = kilo
    CHECK (near (paramValue (proc, IDs::fs), 66.0f), "typed 2k: expected 66 dBHz, got %f", paramValue (proc, IDs::fs));
    ed->findControl (IDs::fs)->commitText ("2");                       // no unit: Hz (below the range: the lowest value)
    CHECK (near (paramValue (proc, IDs::fs), proc.apvts.getParameter (IDs::fs)->convertFrom0to1 (0.0f)),
           "typed 2 (Hz): expected the lowest value, got %f", paramValue (proc, IDs::fs));
    ed->findControl (IDs::fs)->commitText ("630");                     // 630 Hz = 56 dBHz
    CHECK (near (paramValue (proc, IDs::fs), 56.0f), "typed 630 (Hz): expected 56 dBHz, got %f", paramValue (proc, IDs::fs));
    ed->findControl (IDs::qp)->commitText ("2");                       // Q 2 = 6 dB
    CHECK (near (paramValue (proc, IDs::qp), 6.0f), "typed Q 2: expected 6 dB, got %f", paramValue (proc, IDs::qp));

    // "k" = x 1000 for every parameter; texts: k + unit directly, otherwise unit after a blank
    {
        CHECK (numtext::format (1250.0, 3, "Hz") == "1.25 kHz", "format 1250 Hz: %s", numtext::format (1250.0, 3, "Hz").toRawUTF8());
        CHECK (numtext::format (630.0, 3, "Hz") == "630 Hz", "format 630 Hz");
        CHECK (numtext::format (1000.0, 3, "Hz") == "1 kHz", "format 1000 Hz");
        CHECK (numtext::format (2000.0, 2, "") == "2 k", "format 2000: %s", numtext::format (2000.0, 2, "").toRawUTF8());
        CHECK (numtext::format (12.5, 2, "dB") == "12.5 dB", "format 12.5 dB");
        CHECK (numtext::format (50.0, 2, "%") == "50 %", "format 50 %%");
        double v = 0.0;
        CHECK (numtext::parse ("2k", v) && v == 2000.0, "parse 2k");
        CHECK (numtext::parse ("1,25 kHz", v) && std::abs (v - 1250.0) < 1e-9, "parse 1,25 kHz");
        CHECK (numtext::parse ("-3 dB", v) && v == -3.0, "parse -3 dB");
        ed->findControl (IDs::gin)->commitText ("0.007k");                 // 7 dB
        CHECK (near (paramValue (proc, IDs::gin), 7.0f), "typed 0.007k dB: expected 7, got %f", paramValue (proc, IDs::gin));
        ed->findControl (IDs::vol)->commitText ("0.03k");                  // 30 %
        CHECK (near (paramValue (proc, IDs::vol), 30.0f), "typed 0.03k %%: expected 30, got %f", paramValue (proc, IDs::vol));
        ed->findControl (IDs::vol)->commitText ("50");
    }

    // window size is stored in the state and restored
    ed->setSize (1200, 599);
    CHECK ((int) proc.apvts.state.getProperty ("uiWidth") == 1200, "window width not stored");
    base.reset();
    std::unique_ptr<juce::AudioProcessorEditor> again (proc.createEditor());
    CHECK (again->getWidth() == 1200, "window width not restored: %d", again->getWidth());
    // screenshot: file names count up from the highest number; the picture has the size of the window
    {
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("twd_shot_test");
        dir.deleteRecursively();
        dir.createDirectory();
        CHECK (TwdDlxEditor::nextScreenshotFile (dir).getFileName() == "Twd3_0001.png", "first screenshot name: %s",
               TwdDlxEditor::nextScreenshotFile (dir).getFileName().toRawUTF8());
        dir.getChildFile ("Twd3_0007.png").create();
        dir.getChildFile ("Twd3_0003.png").create();
        dir.getChildFile ("other_0099.png").create();
        CHECK (TwdDlxEditor::nextScreenshotFile (dir).getFileName() == "Twd3_0008.png", "next screenshot name: %s",
               TwdDlxEditor::nextScreenshotFile (dir).getFileName().toRawUTF8());
        dir.deleteRecursively();

        again->setSize (838, 418);
        const auto shot = dynamic_cast<TwdDlxEditor*> (again.get())->captureWindow();
        CHECK (shot.getWidth() >= 838 && shot.getHeight() >= 418, "screenshot size %d x %d", shot.getWidth(), shot.getHeight());
    }

    // limits 50 % ... 200 %, sizes from the menu
    CHECK (again->getConstrainer()->getMinimumWidth() == 419 && again->getConstrainer()->getMaximumWidth() == 1676,
           "size limits: %d ... %d", again->getConstrainer()->getMinimumWidth(), again->getConstrainer()->getMaximumWidth());
    {
        auto* e = dynamic_cast<TwdDlxEditor*> (again.get());
        e->setGuiSize (63);
        CHECK (e->getWidth() == 528 && e->getHeight() == 263, "63 %%: %d x %d", e->getWidth(), e->getHeight());
        CHECK (e->getGuiSize() == 63, "getGuiSize %d", e->getGuiSize());
        e->setGuiSize (100);
        CHECK (e->getWidth() == 838 && e->getHeight() == 418, "100 %%: %d x %d", e->getWidth(), e->getHeight());

        // menus are children of the (scaled) content: the choice menu of the Circuit knob stays inside the window
        for (int percent : { 100, 50, 160 })
            if (auto* circuit = e->findControl ("mode"))
            {
                e->setGuiSize (percent);
                circuit->showChoiceMenu();
                auto* menuWindow = juce::Component::getCurrentlyModalComponent (0);
                CHECK (menuWindow != nullptr, "choice menu did not open at %d %%", percent);
                if (menuWindow != nullptr)
                    CHECK (juce::Rectangle<int> (0, 0, 838, 418).contains (menuWindow->getBounds()), "choice menu outside the window at %d %%: %s",
                           percent, menuWindow->getBounds().toString().toRawUTF8());
                juce::PopupMenu::dismissAllActiveMenus();
            }
        e->setGuiSize (100);

        // About overlay: opens in the middle of the window, a second call closes it
        e->showAbout();
        CHECK (e->isAboutOpen(), "About did not open");
        e->showAbout();
        CHECK (! e->isAboutOpen(), "About did not close");
    }
    again.reset();
    proc.apvts.state.removeProperty ("uiWidth", nullptr);

    // presets
    setParam (proc, IDs::bass, 77.5f);
    setParam (proc, IDs::mode, 0.0f);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("twd_test_preset.twd3preset");
    CHECK (proc.savePreset (file), "savePreset failed");
    CHECK (proc.getPresetName() == "twd_test_preset", "preset name: %s", proc.getPresetName().toRawUTF8());
    CHECK (! file.loadFileAsString().contains ("uiWidth"), "window size must not be part of a preset");

    setParam (proc, IDs::bass, 10.0f);
    setParam (proc, IDs::mode, 2.0f);
    CHECK (proc.loadPreset (file), "loadPreset failed");
    CHECK (near (paramValue (proc, IDs::bass), 77.5f), "preset: bass expected 77.5, got %f", paramValue (proc, IDs::bass));
    CHECK (near (paramValue (proc, IDs::mode), 0.0f), "preset: mode expected 0, got %f", paramValue (proc, IDs::mode));

    // the preset field must follow the loaded preset (loadPreset() replaces the whole state tree, which does
    // not report a property change - regression test for a field that kept showing an old name)
    {
        const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory);
        const auto fileA = tmp.getChildFile ("twd_test_A.twd3preset");
        const auto fileB = tmp.getChildFile ("twd_test_B.twd3preset");

        CHECK (proc.savePreset (fileA) && proc.savePreset (fileB), "savePreset A/B failed");

        std::unique_ptr<juce::AudioProcessorEditor> presetEditorBase (proc.createEditor());
        auto* pe = dynamic_cast<TwdDlxEditor*> (presetEditorBase.get());
        CHECK (pe != nullptr, "createEditor() failed");
        if (pe == nullptr) return;

        auto pump = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (60); };

        CHECK (proc.loadPreset (fileA), "loadPreset A failed");
        pump();
        CHECK (pe->getPresetText() == "twd_test_A", "preset field after loading A: '%s'", pe->getPresetText().toRawUTF8());

        CHECK (proc.loadPreset (fileB), "loadPreset B failed");
        pump();
        CHECK (pe->getPresetText() == "twd_test_B", "preset field after loading B: '%s'", pe->getPresetText().toRawUTF8());

        CHECK (proc.loadPreset (fileA), "loadPreset A (again) failed");
        pump();
        CHECK (pe->getPresetText() == "twd_test_A", "preset field after loading A again: '%s'", pe->getPresetText().toRawUTF8());

        // "*" behind the name once a value differs from the loaded preset; gone after loading / saving again
        CHECK (! proc.isPresetModified(), "unchanged preset reported as modified");
        {
            auto* bass = proc.apvts.getParameter (IDs::bass);
            const float original = bass->getValue();
            bass->setValueNotifyingHost (original < 0.5f ? original + 0.3f : original - 0.3f);
            pump();
            CHECK (proc.isPresetModified(), "changed value not reported");
            CHECK (pe->getPresetText() == "twd_test_A*", "preset field after a change: '%s'", pe->getPresetText().toRawUTF8());

            bass->setValueNotifyingHost (original);
            pump();
            CHECK (pe->getPresetText() == "twd_test_A", "preset field after undoing the change: '%s'", pe->getPresetText().toRawUTF8());

            bass->setValueNotifyingHost (original < 0.5f ? original + 0.3f : original - 0.3f);
            pump();
            CHECK (proc.savePreset (fileA), "savePreset A (2) failed");
            pump();
            CHECK (pe->getPresetText() == "twd_test_A", "preset field after saving: '%s'", pe->getPresetText().toRawUTF8());
            bass->setValueNotifyingHost (original);
            pump();
            CHECK (pe->getPresetText() == "twd_test_A*", "preset field after changing again: '%s'", pe->getPresetText().toRawUTF8());
            CHECK (proc.loadPreset (fileA), "loadPreset A (4) failed");
            pump();
            CHECK (pe->getPresetText() == "twd_test_A", "preset field after reloading: '%s'", pe->getPresetText().toRawUTF8());
        }

        // a host restoring its saved state does the same
        juce::MemoryBlock block;
        proc.apvts.state.setProperty ("presetName", "From host", nullptr);
        proc.getStateInformation (block);
        CHECK (proc.loadPreset (fileB), "loadPreset B (3) failed");
        pump();
        proc.setStateInformation (block.getData(), (int) block.getSize());
        pump();
        CHECK (pe->getPresetText() == "From host", "preset field after setStateInformation: '%s'", pe->getPresetText().toRawUTF8());

        presetEditorBase.reset();
        fileA.deleteFile();
        fileB.deleteFile();
    }

    const auto bad = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("twd_bad_preset.twd3preset");
    bad.replaceWithText ("<html/>");
    CHECK (! proc.loadPreset (bad), "invalid preset must be rejected");
    file.deleteFile();
    bad.deleteFile();

    std::printf ("GUI controls: wheel, double click, text entry, presets, window size OK\n");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    TwdDlxAudioProcessor proc;
    CHECK (proc.getParameters().size() == 19, "expected 19 parameters, got %d", proc.getParameters().size());

    // layouts
    using CS = juce::AudioChannelSet;
    auto layout = [] (CS in, CS out) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); return l; };
    CHECK (proc.isBusesLayoutSupported (layout (CS::mono(),   CS::mono())),   "mono/mono must be supported");
    CHECK (proc.isBusesLayoutSupported (layout (CS::stereo(), CS::stereo())), "stereo/stereo must be supported");
    CHECK (! proc.isBusesLayoutSupported (layout (CS::mono(), CS::stereo())), "mono/stereo must be rejected");
    CHECK (! proc.isBusesLayoutSupported (layout (CS::create5point1(), CS::create5point1())), "5.1 must be rejected");

    // stereo: L and R output must be identical and equal to the processed (L+R)/2
    const double sr = 48000.0;
    const int blockSize = 512;
    proc.setPlayConfigDetails (2, 2, sr, blockSize);
    proc.prepareToPlay (sr, blockSize);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> st (2, blockSize);
    float peak = 0.0f;
    bool identical = true;
    for (int blk = 0; blk < 40; ++blk)
    {
        fillSine (st, blk * blockSize, 0.05f);
        for (int i = 0; i < blockSize; ++i)  st.setSample (1, i, 0.0f);    // R silent: input = L/2
        proc.processBlock (st, midi);
        for (int i = 0; i < blockSize; ++i)
        {
            identical = identical && st.getSample (0, i) == st.getSample (1, i);
            peak = std::max (peak, std::abs (st.getSample (0, i)));
        }
    }
    CHECK (identical, "L and R output differ");
    CHECK (peak > 0.01f && peak < 10.0f, "stereo output peak implausible: %f", peak);
    std::printf ("stereo: peak %.4f\n", peak);

    // mono
    TwdDlxAudioProcessor mono;
    mono.setPlayConfigDetails (1, 1, sr, blockSize);
    mono.prepareToPlay (sr, blockSize);
    juce::AudioBuffer<float> mb (1, blockSize);
    float peakMono = 0.0f;
    for (int blk = 0; blk < 40; ++blk)
    {
        fillSine (mb, blk * blockSize, 0.025f);          // = (L+R)/2 of the stereo test
        mono.processBlock (mb, midi);
        for (int i = 0; i < blockSize; ++i)  peakMono = std::max (peakMono, std::abs (mb.getSample (0, i)));
    }
    CHECK (std::abs (peakMono - peak) < 1e-4f, "mono and stereo results differ: %f vs %f", peakMono, peak);
    std::printf ("mono  : peak %.4f\n", peakMono);

    // state save / restore
    if (auto* p = proc.apvts.getParameter (TwdDlxAudioProcessor::IDs::bass))
        p->setValueNotifyingHost (p->convertTo0to1 (77.5f));
    if (auto* p = proc.apvts.getParameter (TwdDlxAudioProcessor::IDs::mode))
        p->setValueNotifyingHost (p->convertTo0to1 (1.0f));

    juce::MemoryBlock state;
    proc.getStateInformation (state);

    TwdDlxAudioProcessor other;
    other.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (other.apvts.getRawParameterValue (TwdDlxAudioProcessor::IDs::bass)->load() - 77.5f) < 1e-4f, "bass not restored");
    CHECK ((int) other.apvts.getRawParameterValue (TwdDlxAudioProcessor::IDs::mode)->load() == 1, "mode not restored");

    // parameter text: frequency/Q knobs are shown as ISO 266 values
    auto* fm = proc.apvts.getParameter (TwdDlxAudioProcessor::IDs::fm);
    std::printf ("Mid Freq default text: %s\n", fm->getText (fm->getValue(), 20).toRawUTF8());
    CHECK (fm->getText (fm->getValue(), 20) == "630 Hz", "fm text should be 630 Hz");
    CHECK (fm->getText (fm->convertTo0to1 (20.0f * std::log10 (1250.0f)), 20) == "1.25 kHz", "fm text should be 1.25 kHz");
    CHECK (std::abs (fm->getValueForText ("1.25k") - fm->convertTo0to1 (20.0f * std::log10 (1250.0f))) < 0.03f, "fm text input 1.25k");
    CHECK (std::abs (fm->getValueForText ("630 Hz") - fm->getValueForText ("630")) < 1e-4f, "fm text input with unit");

    auto* gin = proc.apvts.getParameter (TwdDlxAudioProcessor::IDs::gin);
    CHECK (gin->getText (gin->convertTo0to1 (-6.5f), 20) == "-6.5 dB", "gain text: %s", gin->getText (gin->convertTo0to1 (-6.5f), 20).toRawUTF8());
    CHECK (std::abs (gin->getValueForText ("3,5 dB") - gin->convertTo0to1 (3.5f)) < 1e-4f, "gain text input");
    CHECK (gin->getLabel().isEmpty(), "label must be empty (unit is part of the text)");
    auto* vol = proc.apvts.getParameter (TwdDlxAudioProcessor::IDs::vol);
    CHECK (vol->getText (vol->convertTo0to1 (50.0f), 20) == "50 %", "volume text");

    testGui (proc);

    std::printf (failures == 0 ? "PROCESSOR TESTS PASSED\n" : "%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
