// Headless test of the JUCE wrapper: layouts, mono/stereo processing, state save/restore.
#include "PluginProcessor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static void fillSine (juce::AudioBuffer<float>& b, int offset, float amp)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, amp * std::sin (0.0285f * (float) (offset + i)));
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

    // generic editor can be created
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    CHECK (ed != nullptr, "no editor");

    // parameter text: frequency/Q knobs are shown as ISO 266 values
    auto* fm = proc.apvts.getParameter (TwdDlxAudioProcessor::IDs::fm);
    std::printf ("Mid Freq default text: %s Hz\n", fm->getText (fm->getValue(), 20).toRawUTF8());
    CHECK (fm->getText (fm->getValue(), 20) == "630", "fm text should be 630");

    std::printf (failures == 0 ? "PROCESSOR TESTS PASSED\n" : "%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
