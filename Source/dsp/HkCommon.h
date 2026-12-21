// HkCommon.h
// C++ port of HK_LIB_TOOLS (iso266), HK_LIB_SMOOTH and HK_LIB_GAIN
// Original JSFX libraries by Helmut Keller.
//
// Numeric policy: everything that runs per sample (signal path, filter states, smoothed
// coefficients, tables) is `float`. Coefficient *design* (set...() functions, parameter
// conversion) is evaluated in double at parameter-change time and rounded once to float -
// this costs nothing on the audio path, but avoids e.g. 1 - exp(-x) losing all its digits for
// the very low corner frequencies (0.41 Hz) used by this amp.
//
// Note on EEL2 -> C++:  EEL2 "===" / "!==" are exact comparisons, i.e. the same as
// C++ "==" / "!=".
#pragma once

#include <algorithm>
#include <cmath>

//==============================================================================
// compiler hints
#if defined (_MSC_VER)
 #define HK_FORCEINLINE __forceinline
 #define HK_RESTRICT    __restrict
 #define HK_LIKELY(x)   (x)
 #define HK_UNLIKELY(x) (x)
#else
 #define HK_FORCEINLINE inline __attribute__ ((always_inline))
 #define HK_RESTRICT    __restrict__
 #define HK_LIKELY(x)   __builtin_expect (!! (x), 1)
 #define HK_UNLIKELY(x) __builtin_expect (!! (x), 0)
#endif

namespace hk
{
inline constexpr double kPi = 3.14159265358979323846;

/** exact "not equal" without -Wfloat-equal noise */
template <typename T>
constexpr bool differs (T a, T b) noexcept { return a < b || b < a; }

//==============================================================================
/** iso266(): converts a value in "dBHz" (20*log10(f)) to a frequency rounded to the
    ISO 266 preferred number series (as used for the Freq/Q knobs of the JSFX).
    Parameter-time / UI only, therefore evaluated in double. */
inline double iso266 (double f_dB) noexcept
{
    const double f      = std::pow (10.0, 0.05 * f_dB);
    const double decade = std::floor (0.05 * f_dB);
    const double fract  = 0.05 * f_dB - decade;
    const double scale  = std::pow (10.0, decade);

    double res;
    if      (fract >= 0.899) res = 0.2  * scale;
    else if (fract >= 0.649) res = 0.1  * scale;
    else if (fract >= 0.098) res = 0.05 * scale;
    else                     res = 0.02 * scale;

    return res * std::floor (f / res + 0.5);
}

//==============================================================================
/** HK_LIB_SMOOTH: linear interpolation of a coefficient towards a new target.
    The target is reached after smoothTime seconds, independent of the step size.
    `active` is false while the coefficient is at rest, so that filters can skip
    the whole smoothing code most of the time. */
struct Smooth
{
    float act = 0.0f, target = 0.0f, slope = 0.0f, k = 0.0f;
    bool  active = false;

    void init (double sampleRate, double smoothTime = 0.01) noexcept
    {
        k = (float) (1.0 / smoothTime / sampleRate);
        act = target = slope = 0.0f;
        active = false;
    }

    void set (float newValue, bool smoothing) noexcept
    {
        target = newValue;

        if (smoothing)
        {
            slope  = k * std::abs (newValue - act);
            active = (act < target) || (act > target);

            if (active && ! (slope > 0.0f))     // step below float resolution
            {
                act = target;
                active = false;
            }
        }
        else
        {
            slope  = 0.0f;
            act    = newValue;
            active = false;
        }
    }

    HK_FORCEINLINE void process() noexcept
    {
        if (act < target)
        {
            const float n = act + slope;
            if (n >= target || ! (n > act)) { act = target; active = false; }   // 2nd test: slope below ulp(act)
            else                            act = n;
        }
        else if (act > target)
        {
            const float n = act - slope;
            if (n <= target || ! (n < act)) { act = target; active = false; }
            else                            act = n;
        }
        else
        {
            active = false;
        }
    }
};

//==============================================================================
/** HK_LIB_GAIN: gain stage with coefficient smoothing */
struct Gain
{
    Smooth gain;

    void init (double sampleRate) noexcept          { gain.init (sampleRate); }
    void set (double g, bool smoothing) noexcept    { gain.set ((float) g, smoothing); }

    HK_FORCEINLINE float process (float x) noexcept
    {
        if (HK_UNLIKELY (gain.active))
            gain.process();

        return x * gain.act;
    }
};

} // namespace hk
