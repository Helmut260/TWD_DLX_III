// TwdDlx.h
// Fender Tweed Deluxe 5e3 + variants with tighter sound - DSP core
// C++ port of the JSFX "TWD DLX III" by Helmut Keller Audio.
// This class has no dependency on JUCE.
#pragma once

#include "HkTube.h"

namespace hk
{
class TwdDlx
{
public:
    /** Parameters in the units of the JSFX sliders */
    struct Params
    {
        float gin    = 0.0f;    // Input gain (dB)
        int   tube1  = 1;       // 0 = 12AY7, 1 = 12AX7
        float vol    = 50.0f;   // Volume (%)
        float bass   = 50.0f;   // Bass (%)
        float mid    = 50.0f;   // Mid (%)
        float treble = 50.0f;   // Treble (%)
        float fm     = 56.0f;   // Mid frequency (dBHz)
        float qm     = -6.0f;   // Mid Q (dB)
        float master = 25.0f;   // LTP master (%)
        int   mode   = 2;       // phase splitter: 0 = CD 5E3, 1 = CD BAL, 2 = LTP
        float sag    = 20.0f;   // Sag (%)
        float gpPre  = 0.0f;    // Speaker resonance pre gain (dB)
        float gpPost = 2.5f;    // Speaker resonance post gain (dB)
        float fp     = 38.0f;   // Speaker resonance frequency (dBHz)
        float qp     = 6.0f;    // Speaker resonance Qts (dB)
        float gsPre  = 0.0f;    // Speaker inductance pre gain (dB)
        float gsPost = 3.0f;    // Speaker inductance post gain (dB)
        float fs     = 62.0f;   // Speaker inductance frequency (dBHz)
        float gout   = 0.0f;    // Output gain (dB)
    };

    /** equivalent of @init: (re)initializes all states. Call setParameters() afterwards. */
    void prepare (double sampleRate);

    /** equivalent of parameter_update(): only changed parameters are applied */
    void setParameters (const Params& p);

    /** processes a block of mono samples in place */
    void process (float* HK_RESTRICT data, int numSamples) noexcept;

    /** processes one sample (convenience, slower than process() because the LTP/CD switch
        is not hoisted out of the loop) */
    float processSample (float x) noexcept;

    /** the whole chain is muted for this time after a tube or phase splitter change
        (the JSFX does the same, to hide the switching transient) */
    static constexpr double kMuteSeconds = 0.1;

private:
    /** one sample of the chain; Ltp selects the phase splitter topology at compile time */
    template <bool Ltp>
    HK_FORCEINLINE float tick (float spl0) noexcept;

    double sr = 44100.0;

    // constants of the circuit (from @init)
    static constexpr float  kltp   = 0.0345f;
    static constexpr float  kgrid  = 0.1f;
    static constexpr double type1  = 0.5;
    static constexpr double type2  = 0.5;
    int neq = 2;

    // state
    bool  ltp = false;
    float k1 = 0.797f, k2 = 0.797f;
    int   muteRemaining = 0;

    Params old;
    bool   hasOld = false;

    // gain stages
    Gain g1, g2, g3, g4;

    // tube stages
    TubeCk  t1, t2, t4, t5;
    TubeCd  t3;
    TubeLtp t6;

    // filters
    FltIi1 hp1, hp2, hp3, hp4, hp5;
    FltDf1 lp1, lp3;
    FltDf2 lp2;
    FltSv2 tst1, peq1, peq2, peq3;
    FltSv1 hs1, hs2, hs3;

    // power supply
    TubePss p1, p2, p3;

    std::vector<double> scratch;
};

} // namespace hk
