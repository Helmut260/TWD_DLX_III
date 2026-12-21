// HkFilters.h
// C++ port of the filter classes used by TWD DLX III:
//   HK_LIB_FLT_II (impulse invariant 1st order), HK_LIB_FLT_DF (direct form 1/2),
//   HK_LIB_FLT_SV (state variable filters with coefficient smoothing).
// Only the variants that are actually used by the amp are ported.
// Original JSFX libraries by Helmut Keller.
#pragma once

#include "HkCommon.h"

namespace hk
{
//==============================================================================
// FLT_II: first order impulse invariant filter
struct FltIi1
{
    float k = 0.0f, kc = 1.0f, s1 = 0.0f;       // kc = 1 - k

    void init() noexcept { s1 = 0.0f; }

    void setFrequency (double f, double sr) noexcept
    {
        const double kd = 1.0 - std::exp (-2.0 * kPi * f / sr);
        k  = (float) kd;
        kc = (float) (1.0 - kd);
    }

    void setTau (double tau, double sr) noexcept
    {
        const double kd = tau > 0.0 ? 1.0 - std::exp (-1.0 / tau / sr) : 1.0;
        k  = (float) kd;
        kc = (float) (1.0 - kd);
    }

    HK_FORCEINLINE float processLp (float x) noexcept
    {
        x -= s1;
        x *= k;
        x += s1;
        s1 = x;
        return x;
    }

    /** highpass = input - lowpass = (x - s1) * (1 - k): only a subtraction and a multiplication
        on the critical path, the state update is off it */
    HK_FORCEINLINE float processHp (float x) noexcept
    {
        const float d = x - s1;
        s1 += k * d;
        return d * kc;
    }
};

//==============================================================================
// FLT_DF: direct form, first order
struct FltDf1
{
    float a1 = 0.0f, b0 = 0.0f, b1 = 0.0f, z1 = 0.0f;

    void init() noexcept { z1 = 0.0f; }

    void setLp (double f, bool pwf, double sr) noexcept
    {
        const double piT = kPi / sr;
        double k = f * piT;
        if (pwf)
            k = std::tan (f * piT);

        const double kdiv = 1.0 / (1.0 + k);
        a1 = (float) ((-1.0 + k) * kdiv);
        b0 = (float) (k * kdiv);
        b1 = (float) (k * kdiv);
    }

    HK_FORCEINLINE float process (float x) noexcept
    {
        float z0 = x;
        z0 -= z1 * a1;
        x = z0 * b0;
        x += z1 * b1;
        z1 = z0;
        return x;
    }
};

//==============================================================================
// FLT_DF: direct form, second order
struct FltDf2
{
    float a1 = 0.0f, a2 = 0.0f, b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, z1 = 0.0f, z2 = 0.0f;

    void init() noexcept { z1 = 0.0f; z2 = 0.0f; }

    void setLp (double f, double Q, bool pwf, bool pwQ, double sr) noexcept
    {
        const double piT = kPi / sr;
        double k = f * piT;
        double kq;

        if (! pwQ)
        {
            kq = 1.0 / Q;
        }
        else
        {
            const double aux1 = std::sqrt (1.0 + 4.0 * Q * Q);
            const double aux2 = k / std::sin (2.0 * k) * std::log ((aux1 + 1.0) / (aux1 - 1.0));
            kq = std::exp (aux2) - std::exp (-aux2);
        }

        if (pwf)
            k = std::tan (f * piT);

        kq = k * kq;
        const double ksqr = std::pow (k, 2.0);
        const double kdiv = 1.0 / (1.0 + kq + ksqr);

        a1 = (float) ((-2.0 + 2.0 * ksqr) * kdiv);
        a2 = (float) ((1.0 - kq + ksqr) * kdiv);
        b0 = (float) (ksqr * kdiv);
        b1 = (float) (2.0 * ksqr * kdiv);
        b2 = (float) (ksqr * kdiv);
    }

    /** ADNL equalizer (compensates the antiderivative antialiasing), n = 0..4,
        highest compensated frequency fh = n * fs / 12 */
    void setAdnlEq (int n) noexcept
    {
        if (n == 0) { b0 = 1.0f;       b1 = 0.0f;        b2 = 0.0f;       a1 = 0.0f;        a2 = 0.0f; }
        if (n == 1) { b0 = 1.056878f;  b1 = -1.271531f;  b2 = 0.418433f;  a1 = -1.179530f;  a2 = 0.383309f; }
        if (n == 2) { b0 = 1.200445f;  b1 = -0.732882f;  b2 = 0.178744f;  a1 = -0.468873f;  a2 = 0.115181f; }
        if (n == 3) { b0 = 1.408580f;  b1 = -0.221734f;  b2 = 0.069520f;  a1 = 0.203224f;   a2 = 0.053142f; }
        if (n == 4) { b0 = 1.656505f;  b1 = 0.357005f;   b2 = 0.020442f;  a1 = 0.851983f;   a2 = 0.181969f; }
    }

    HK_FORCEINLINE float process (float x) noexcept
    {
        float z0 = x;
        z0 -= z1 * a1;
        z0 -= z2 * a2;
        x = z0 * b0;
        x += z1 * b1;
        x += z2 * b2;
        z2 = z1;
        z1 = z0;
        return x;
    }
};

//==============================================================================
// FLT_SV: state variable filters with smoothed coefficients
namespace detail
{
    /** pre-warped 1/Q (see FLT_SV / FLT_DF); aux1 = sqrt (1 + 4 * gain * Q * Q) */
    inline double warpedKq (double k, double aux1) noexcept
    {
        const double aux2 = k / std::sin (2.0 * k) * std::log ((aux1 + 1.0) / (aux1 - 1.0));
        return std::exp (aux2) - std::exp (-aux2);
    }
}

// first order
struct FltSv1
{
    float s1 = 0.0f;
    bool  ramping = false;      // true while at least one coefficient is still interpolating
    Smooth k, kdiv, b0, b1;

    void init (double sr) noexcept
    {
        s1 = 0.0f;
        ramping = false;
        k.init (sr); kdiv.init (sr); b0.init (sr); b1.init (sr);
    }

    /** high shelf; kgain: linear gain at high frequencies, fs: centre frequency of the slope */
    void setHs (double kgain, double fs, bool pwf, bool sm, double sr) noexcept
    {
        const double piT = kPi / sr;
        double kk = pwf ? std::tan (fs * piT) : fs * piT;
        kk = std::sqrt (kgain) * kk;

        k.set ((float) kk, sm);
        kdiv.set ((float) (1.0 / (1.0 + kk)), sm);
        b0.set ((float) kgain, sm);
        b1.set (1.0f, sm);
        ramping = k.active || kdiv.active || b0.active || b1.active;
    }

    HK_FORCEINLINE float process (float x) noexcept
    {
        if (HK_UNLIKELY (ramping))
        {
            k.process(); kdiv.process(); b0.process(); b1.process();
            ramping = k.active || kdiv.active || b0.active || b1.active;
        }

        float hp = x;
        hp -= s1;
        hp *= kdiv.act;
        const float aux = k.act * hp;
        const float lp = aux + s1;
        s1 = aux + lp;
        x = b0.act * hp;
        x += b1.act * lp;
        return x;
    }
};

// second order
struct FltSv2
{
    float s1 = 0.0f, s2 = 0.0f;
    bool  ramping = false;
    Smooth k, kf, kdiv, b0, kb1, b2;

    void init (double sr) noexcept
    {
        s1 = 0.0f; s2 = 0.0f;
        ramping = false;
        k.init (sr); kf.init (sr); kdiv.init (sr); b0.init (sr); kb1.init (sr); b2.init (sr);
    }

    /** tone stack; b, m, t: linear gains of bass, mid, treble */
    void setTst (double b, double m, double t, double f, double Q,
                 bool pwf, bool pwQ, bool sm, double sr) noexcept
    {
        const double piT = kPi / sr;
        double kk = f * piT;
        double kq;

        if (! pwQ)
            kq = 1.0 / Q;
        else
            kq = detail::warpedKq (kk, std::sqrt (1.0 + 4.0 * Q * Q));

        if (pwf)
            kk = std::tan (f * piT);

        k.set ((float) kk, sm);
        kf.set ((float) (kq + kk), sm);
        kdiv.set ((float) (1.0 / (1.0 + kk * (kk + kq))), sm);
        b0.set ((float) t, sm);
        kb1.set ((float) (kq * m), sm);
        b2.set ((float) b, sm);
        updateRamping();
    }

    /** peak equalizer; kgain: linear gain at f */
    void setPeq (double kgain, double f, double Qc, bool pwf, bool pwQ, bool sm, double sr) noexcept
    {
        const double piT = kPi / sr;
        double kk = f * piT;
        double kq;

        if (! pwQ)
            kq = 1.0 / (std::sqrt (kgain) * Qc);
        else
            kq = detail::warpedKq (kk, std::sqrt (1.0 + 4.0 * kgain * Qc * Qc));

        if (pwf)
            kk = std::tan (f * piT);

        k.set ((float) kk, sm);
        kf.set ((float) (kq + kk), sm);
        kdiv.set ((float) (1.0 / (1.0 + kk * (kk + kq))), sm);
        b0.set (1.0f, sm);
        kb1.set ((float) (kq * kgain), sm);
        b2.set (1.0f, sm);
        updateRamping();
    }

    HK_FORCEINLINE float process (float x) noexcept
    {
        if (HK_UNLIKELY (ramping))
        {
            k.process(); kf.process(); kdiv.process(); b0.process(); kb1.process(); b2.process();
            updateRamping();
        }

        float hp = x;
        hp -= kf.act * s1;
        hp -= s2;
        hp *= kdiv.act;
        float aux = k.act * hp;
        const float bp = aux + s1;
        s1 = aux + bp;
        aux = k.act * bp;
        const float lp = aux + s2;
        s2 = aux + lp;
        x = b0.act * hp;
        x += kb1.act * bp;
        x += b2.act * lp;
        return x;
    }

private:
    HK_FORCEINLINE void updateRamping() noexcept
    {
        ramping = k.active || kf.active || kdiv.active || b0.active || kb1.active || b2.active;
    }
};

} // namespace hk
