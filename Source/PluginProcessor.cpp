#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr int kParamVersion = 1;

    // "12.50000" -> "12.5", "630.000" -> "630"
    juce::String trimmed (double value, int decimals)
    {
        auto s = juce::String (value, decimals);
        if (s.containsChar ('.'))
        {
            s = s.trimCharactersAtEnd ("0");
            if (s.endsWithChar ('.'))
                s = s.dropLastCharacters (1);
        }
        return s;
    }

    // The unit is part of the parameter text (so a host shows e.g. "12.5 dB" in its automation lane) and the label
    // stays empty, otherwise hosts that append the label themselves would show the unit twice.

    // number (decimal comma allowed) in front of / without a unit text; false if there is no digit
    bool parseLeadingNumber (const juce::String& text, double& number)
    {
        const auto t = text.trim().replaceCharacter (',', '.');
        const auto digits = t.retainCharacters ("+-.0123456789");

        if (! digits.containsAnyOf ("0123456789"))
            return false;

        number = digits.getDoubleValue();
        return true;
    }

    // frequency / Q knobs are stored in "dBHz" (20 * log10 (f)) and shown rounded to ISO 266
    juce::AudioParameterFloatAttributes isoAttributes (bool isFrequency)
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([isFrequency] (float v, int)
            {
                const double f = hk::iso266 (v);
                if (! isFrequency)  return trimmed (f, 3);                                  // Q: no unit
                return f >= 1000.0 ? trimmed (f / 1000.0, 3) + " kHz" : trimmed (f, 3) + " Hz";
            })
            .withValueFromStringFunction ([isFrequency] (const juce::String& text)
            {
                double f = 0.0;

                if (! parseLeadingNumber (text, f))
                    return 0.0f;

                // a frequency typed without unit below 20 can only mean kHz (the lowest frequency is 20 Hz)
                if (isFrequency && (text.containsIgnoreCase ("k") || (! text.containsIgnoreCase ("hz") && f < 20.0)))
                    f *= 1000.0;

                return f > 0.0 ? (float) (20.0 * std::log10 (f)) : 0.0f;
            });
    }

    std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id, const juce::String& name,
                                                          float lo, float hi, float step, float def,
                                                          const juce::String& unit)
    {
        const juce::String suffix = unit.isEmpty() ? juce::String() : " " + unit;

        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, kParamVersion }, name,
            juce::NormalisableRange<float> (lo, hi, step), def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([suffix] (float v, int) { return trimmed (v, 2) + suffix; })
                .withValueFromStringFunction ([] (const juce::String& text)
                {
                    double v = 0.0;
                    return parseLeadingNumber (text, v) ? (float) v : 0.0f;
                }));
    }

    std::unique_ptr<juce::AudioParameterFloat> makeIsoFloat (const char* id, const juce::String& name,
                                                             float lo, float hi, float step, float def,
                                                             const juce::String& unit)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, kParamVersion }, name,
            juce::NormalisableRange<float> (lo, hi, step), def, isoAttributes (unit == "Hz"));
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TwdDlxAudioProcessor::createParameterLayout()
{
    using hk::TwdDlx;
    const TwdDlx::Params d;     // defaults = defaults of the JSFX sliders

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // input
    layout.add (makeFloat (IDs::gin, "Input Gain", -12.0f, 12.0f, 0.5f, (float) d.gin, "dB"));

    // pre amp
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { IDs::tube1, kParamVersion }, "Tube 1",
        juce::StringArray { "12AY7", "12AX7" }, d.tube1));
    layout.add (makeFloat    (IDs::vol,    "Volume",   0.0f, 100.0f, 2.5f, (float) d.vol,    "%"));
    layout.add (makeFloat    (IDs::bass,   "Bass",     0.0f, 100.0f, 2.5f, (float) d.bass,   "%"));
    layout.add (makeFloat    (IDs::mid,    "Mid",      0.0f, 100.0f, 2.5f, (float) d.mid,    "%"));
    layout.add (makeFloat    (IDs::treble, "Treble",   0.0f, 100.0f, 2.5f, (float) d.treble, "%"));
    layout.add (makeIsoFloat (IDs::fm,     "Mid Freq", 44.0f, 68.0f, 0.5f, (float) d.fm,     "Hz"));
    layout.add (makeIsoFloat (IDs::qm,     "Mid Q",   -18.0f,  6.0f, 0.5f, (float) d.qm,     ""));

    // phase splitter
    layout.add (makeFloat (IDs::master, "LTP Master", 0.0f, 100.0f, 2.5f, (float) d.master, "%"));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { IDs::mode, kParamVersion }, "Phase Splitter",
        juce::StringArray { "CD 5E3", "CD BAL", "LTP" }, d.mode));

    // power
    layout.add (makeFloat (IDs::sag, "Sag", 0.0f, 100.0f, 2.5f, (float) d.sag, "%"));

    // speaker resonance
    layout.add (makeFloat    (IDs::gpPre,  "Res. Pre Gain",  0.0f, 24.0f, 0.5f, (float) d.gpPre,  "dB"));
    layout.add (makeFloat    (IDs::gpPost, "Res. Post Gain", 0.0f, 24.0f, 0.5f, (float) d.gpPost, "dB"));
    layout.add (makeIsoFloat (IDs::fp,     "Res. Freq",     26.0f, 50.0f, 0.5f, (float) d.fp,    "Hz"));
    layout.add (makeIsoFloat (IDs::qp,     "Res. Qts",      -6.0f, 18.0f, 0.5f, (float) d.qp,    ""));

    // speaker inductance
    layout.add (makeFloat    (IDs::gsPre,  "Ind. Pre Gain",  0.0f, 24.0f, 0.5f, (float) d.gsPre,  "dB"));
    layout.add (makeFloat    (IDs::gsPost, "Ind. Post Gain", 0.0f, 24.0f, 0.5f, (float) d.gsPost, "dB"));
    layout.add (makeIsoFloat (IDs::fs,     "Ind. Freq",     50.0f, 74.0f, 0.5f, (float) d.fs,    "Hz"));

    // output
    layout.add (makeFloat (IDs::gout, "Output Gain", -12.0f, 12.0f, 0.5f, (float) d.gout, "dB"));

    return layout;
}

//==============================================================================
TwdDlxAudioProcessor::TwdDlxAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    pGin = get (IDs::gin);       pTube1 = get (IDs::tube1);   pVol = get (IDs::vol);
    pBass = get (IDs::bass);     pMid = get (IDs::mid);       pTreble = get (IDs::treble);
    pFm = get (IDs::fm);         pQm = get (IDs::qm);         pMaster = get (IDs::master);
    pMode = get (IDs::mode);     pSag = get (IDs::sag);
    pGpPre = get (IDs::gpPre);   pGpPost = get (IDs::gpPost); pFp = get (IDs::fp);   pQp = get (IDs::qp);
    pGsPre = get (IDs::gsPre);   pGsPost = get (IDs::gsPost); pFs = get (IDs::fs);
    pGout = get (IDs::gout);

    rememberPresetValues();
}

hk::TwdDlx::Params TwdDlxAudioProcessor::readParameters() const
{
    hk::TwdDlx::Params p;
    p.gin    = pGin->load();
    p.tube1  = (int) std::lround (pTube1->load());
    p.vol    = pVol->load();
    p.bass   = pBass->load();
    p.mid    = pMid->load();
    p.treble = pTreble->load();
    p.fm     = pFm->load();
    p.qm     = pQm->load();
    p.master = pMaster->load();
    p.mode   = (int) std::lround (pMode->load());
    p.sag    = pSag->load();
    p.gpPre  = pGpPre->load();
    p.gpPost = pGpPost->load();
    p.fp     = pFp->load();
    p.qp     = pQp->load();
    p.gsPre  = pGsPre->load();
    p.gsPost = pGsPost->load();
    p.fs     = pFs->load();
    p.gout   = pGout->load();
    return p;
}

//==============================================================================
bool TwdDlxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    // mono -> mono or stereo -> stereo
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void TwdDlxAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    monoBuffer.assign ((size_t) juce::jmax (samplesPerBlock, 64), 0.0f);

    amp.prepare (sampleRate);
    amp.setParameters (readParameters());      // full update here, not on the audio thread
}

void TwdDlxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numChannels < 1 || numSamples < 1)
        return;

    amp.setParameters (readParameters());

    float* left = buffer.getWritePointer (0);

    if (numChannels == 1)
    {
        // mono track: processed in place, no copies
        amp.process (left, numSamples);
        return;
    }

    // stereo track: (L + R) / 2 is processed once and written to L and R
    float* right = buffer.getWritePointer (1);
    float* mono  = monoBuffer.data();
    const int capacity = (int) monoBuffer.size();      // hosts may exceed samplesPerBlock: work in chunks

    for (int start = 0; start < numSamples; start += capacity)
    {
        const int n = juce::jmin (capacity, numSamples - start);
        float* l = left + start;
        float* r = right + start;

        for (int i = 0; i < n; ++i)
            mono[i] = 0.5f * (l[i] + r[i]);

        amp.process (mono, n);

        juce::FloatVectorOperations::copy (l, mono, n);
        juce::FloatVectorOperations::copy (r, mono, n);
    }

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);
}

//==============================================================================
juce::AudioProcessorEditor* TwdDlxAudioProcessor::createEditor()
{
    return new TwdDlxEditor (*this);
}

//==============================================================================
juce::File TwdDlxAudioProcessor::getPresetDirectory()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Helmut Keller Audio")
                   .getChildFile ("TWD DLX III")
                   .getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::File TwdDlxAudioProcessor::getScreenshotDirectory()
{
    auto dir = getPresetDirectory().getSiblingFile ("Screenshots");
    dir.createDirectory();
    return dir;
}

juce::String TwdDlxAudioProcessor::getPresetName() const
{
    return apvts.state.getProperty ("presetName", "Default").toString();
}

juce::String TwdDlxAudioProcessor::currentValuesText() const
{
    juce::StringArray values;
    for (auto* parameter : getParameters())
        values.add (juce::String (parameter->getValue(), 5));
    return values.joinIntoString (",");
}

void TwdDlxAudioProcessor::rememberPresetValues()
{
    apvts.state.setProperty ("presetValues", currentValuesText(), nullptr);
}

bool TwdDlxAudioProcessor::isPresetModified() const
{
    const auto reference = juce::StringArray::fromTokens (apvts.state.getProperty ("presetValues").toString(), ",", "");
    const auto now = juce::StringArray::fromTokens (currentValuesText(), ",", "");

    if (reference.size() != now.size())
        return false;                                   // no (usable) reference: do not claim a change

    for (int i = 0; i < now.size(); ++i)
        if (std::abs (reference[i].getFloatValue() - now[i].getFloatValue()) > 0.0001f)
            return true;

    return false;
}

bool TwdDlxAudioProcessor::savePreset (const juce::File& file)
{
    apvts.state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
    rememberPresetValues();

    auto state = apvts.copyState();
    state.removeProperty ("uiWidth", nullptr);          // window size is not part of a preset
    state.removeProperty ("presetValues", nullptr);

    if (auto xml = state.createXml())
        return xml->writeTo (file);

    return false;
}

bool TwdDlxAudioProcessor::loadPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);

    if (apvts.state.hasProperty ("uiWidth"))             // keep the window size
        tree.setProperty ("uiWidth", apvts.state.getProperty ("uiWidth"), nullptr);

    tree.removeProperty ("presetValues", nullptr);
    apvts.replaceState (tree);
    rememberPresetValues();                              // the loaded values are the reference
    return true;
}

//==============================================================================
void TwdDlxAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void TwdDlxAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            if (! apvts.state.hasProperty ("presetValues"))   // state of an older version: nothing to compare with
                rememberPresetValues();
        }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TwdDlxAudioProcessor();
}
