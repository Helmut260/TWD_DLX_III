#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/TwdDlx.h"
#include "PluginInfo.h"

//==============================================================================
/** TWD DLX III - Fender Tweed Deluxe 5e3 + variants (port of the JSFX by Helmut Keller Audio)

    Channel handling: one DSP instance per plugin instance.
      - mono track:   mono in  -> mono out
      - stereo track: (L + R) / 2 -> processed once -> written to L and R
*/
class TwdDlxAudioProcessor : public juce::AudioProcessor
{
public:
    TwdDlxAudioProcessor();
    ~TwdDlxAudioProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Presets: XML files (extension .twd3preset = plugin code "Twd3" + "preset") with the parameter state.
    // The name of the loaded / saved preset is kept in the state (property "presetName"), so it is restored
    // with the project. The parameter values the preset had when it was loaded / saved are kept as well
    // (property "presetValues"); isPresetModified() compares them with the current values.
    static constexpr const char* presetExtension = ".twd3preset";
    static juce::File getPresetDirectory();             // created on demand
    static juce::File getScreenshotDirectory();         // "Screenshots" next to "Presets", created on demand
    bool savePreset (const juce::File& file);
    bool loadPreset (const juce::File& file);
    juce::String getPresetName() const;
    bool isPresetModified() const;                      // a parameter differs from the loaded / saved preset

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

private:
    juce::String currentValuesText() const;             // normalised values of all parameters, as text
    void rememberPresetValues();                        // the current values become the reference
public:

    /** parameter IDs (also used as keys in saved states / presets - do not rename) */
    struct IDs
    {
        static constexpr const char* gin     = "gin";
        static constexpr const char* tube1   = "tube1";
        static constexpr const char* vol     = "vol";
        static constexpr const char* bass    = "bass";
        static constexpr const char* mid     = "mid";
        static constexpr const char* treble  = "treble";
        static constexpr const char* fm      = "fm";
        static constexpr const char* qm      = "qm";
        static constexpr const char* master  = "master";
        static constexpr const char* mode    = "mode";
        static constexpr const char* sag     = "sag";
        static constexpr const char* gpPre   = "gp_pre";
        static constexpr const char* gpPost  = "gp_post";
        static constexpr const char* fp      = "fp";
        static constexpr const char* qp      = "qp";
        static constexpr const char* gsPre   = "gs_pre";
        static constexpr const char* gsPost  = "gs_post";
        static constexpr const char* fs      = "fs";
        static constexpr const char* gout    = "gout";
    };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    hk::TwdDlx::Params readParameters() const;

    hk::TwdDlx amp;
    std::vector<float> monoBuffer;      // (L + R) / 2 scratch for stereo tracks

    std::atomic<float> *pGin, *pTube1, *pVol, *pBass, *pMid, *pTreble, *pFm, *pQm, *pMaster, *pMode,
                       *pSag, *pGpPre, *pGpPost, *pFp, *pQp, *pGsPre, *pGsPost, *pFs, *pGout;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwdDlxAudioProcessor)
};
