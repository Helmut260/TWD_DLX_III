// HkTube.h
// C++ port of HK_LIB_TUBE (tube stages + power supply stage) and HK_LIB_PKD (peak detector).
// The set() functions keep the argument order of the JSFX functions, so calls can be
// compared line by line with TWD_DLX_III.jsfx.
// Original JSFX libraries by Helmut Keller.
// set() functions take double (parameter time), all states/coefficients used per sample are float.
#pragma once

#include "HkAdnl.h"
#include "HkFilters.h"

namespace hk
{
//==============================================================================
// PKD: peak detector (models grid current dependent bias shift)
struct Pkd
{
    float s1 = 0.0f, s2 = 0.0f;
    float xth = 0.0f, xdiode = 0.0f, xth2d = 0.0f, k025d = 0.0f, k1 = 0.0f, k2 = 0.0f;

    void init() noexcept { s1 = 0.0f; s2 = 0.0f; }

    void set (double xth_, double xdiode_, double tauAttack, double tauRelease, double sr) noexcept
    {
        xth    = (float) xth_;
        xdiode = (float) xdiode_;
        xth2d  = (float) (xth_ + 2.0 * xdiode_);        // upper end of the diode knee
        k025d  = (float) (0.25 / xdiode_);              // 0.25 / xdiode (the knee is a parabola)
        k1 = tauAttack  > 0.0 ? (float) (1.0 - std::exp (-1.0 / tauAttack / sr)) : 1.0f;
        k2 = tauRelease > 0.0 ? (float) std::exp (-1.0 / tauRelease / sr)        : 0.0f;
    }

    HK_FORCEINLINE float process (float x) noexcept
    {
        if (x <= xth)
        {
            x = 0.0f;
        }
        else if (x >= xth2d)
        {
            x -= xth;
            x -= xdiode;
        }
        else
        {
            x -= xth;
            x = (x * x) * k025d;
        }

        x -= s1;
        x *= k1;
        x += s1;
        s1 = x;

        x = std::max (x, k2 * s2);
        s2 = x;
        return x;
    }
};

//==============================================================================
// TUBE_CK: common cathode stage with capacitor across the cathode resistor
struct TubeCk
{
    Adnl   glf;
    FltDf2 eq;
    Pkd    pk;
    FltIi1 avg;

    float dia = 0.0f;       // actual anode current minus ibias
    float advk = 0.0f;      // average cathode voltage shift (feedback of the cathode bias)

    float rl = 0.0f, isat = 0.0f, kpk = 0.0f, kpre = 0.0f, ksva = 0.0f;
    float kspre = 0.0f, kspost = 0.0f, ksib = 0.0f, kfb = 0.0f;

    void init (std::vector<double>* scratch)
    {
        glf.init (scratch);
        eq.init();
        pk.init();
        avg.init();
        dia = 0.0f;
        advk = 0.0f;
    }

    void set (double mu, double ra, double isat_, double ibias, double b, double type, double vs,
              double rl_, double rk, double kcomp, double kpk_, double xth, double xdrop,
              double tattack, double trelease, int neq, double tck, double sr)
    {
        rl   = (float) rl_;
        isat = (float) isat_;
        kpk  = (float) kpk_;

        kpre   = (float) (mu / isat_ / (ra + rl_));
        const double kloop = 0.0;
        ksva   = (float) (ra / (ra + rl_));
        kspre  = (float) ((1.0 - kcomp) / vs);
        kspost = (float) (1.0 / vs);
        ksib   = (float) (ibias / vs);
        const double kbias = ibias / isat_;
        kfb    = (float) ((1.0 + mu) / mu * rk / rl_);

        glf.setGlf (kbias, b, type, kloop);
        avg.setTau (tck, sr);
        pk.set (xth, xdrop, tattack, trelease, sr);
        eq.setAdnlEq (neq);
    }

    /** v: input voltage, dvs: actual supply voltage minus vs,
        rcpPre: 1 / (1 + kspre * dvs), computed by the caller (shared by stages with the same kspre) */
    HK_FORCEINLINE float process (float v, float dvs, float rcpPre) noexcept
    {
        v += advk;
        v *= kpre;
        v *= rcpPre;
        if (kpk > 0.0f)
            v -= kpk * pk.process (v);
        v = glf.process (v);
        v = eq.process (v);
        v *= 1.0f + kspost * dvs;
        v *= isat;
        v += ksib * dvs;
        dia = v;
        v *= -rl;
        v += ksva * dvs;
        advk = kfb * avg.processLp (v - dvs);
        return v;
    }
};

//==============================================================================
// TUBE_CD: cathodyne (split load) stage, anode output = return value, cathode output = vk
struct TubeCd
{
    Adnl   glf;
    FltDf2 eq;
    Pkd    pk;

    float dia = 0.0f;       // actual anode current minus ibias
    float vk  = 0.0f;       // cathode output voltage

    float rl = 0.0f, isat = 0.0f, kpk = 0.0f, rkl = 0.0f, kpre = 0.0f, ksva = 0.0f, ksvk = 0.0f;
    float kspre = 0.0f, kspost = 0.0f, ksib = 0.0f;

    void init (std::vector<double>* scratch)
    {
        glf.init (scratch);
        eq.init();
        pk.init();
        dia = 0.0f;
        vk = 0.0f;
    }

    void set (double mu, double ra, double isat_, double ibias, double b, double type, double vs,
              double rl_, double rk, double kcomp, double kpk_, double xth, double xdrop,
              double tattack, double trelease, int neq, double sr)
    {
        rl   = (float) rl_;
        rkl  = (float) (rk + rl_);
        kpk  = (float) kpk_;
        isat = (float) isat_;

        kpre = (float) (mu / isat_ / (ra + rl_ + (1.0 + mu) * (rk + rl_)));
        const double kloop = (rk + rl_) * (1.0 + mu) / (ra + rl_);
        ksva = (float) ((ra + rl_ + (1.0 + mu) * rk) / (ra + 2.0 * rl_ + (1.0 + mu) * rk));
        ksvk = (float) ((rk + rl_) / (ra + 2.0 * rl_ + (1.0 + mu) * rk));
        kspre  = (float) ((1.0 - kcomp) / vs);
        kspost = (float) (1.0 / vs);
        ksib   = (float) (ibias / vs);
        const double kbias = ibias / isat_;

        glf.setGlf (kbias, b, type, kloop);
        pk.set (xth, xdrop, tattack, trelease, sr);
        eq.setAdnlEq (neq);
    }

    HK_FORCEINLINE float process (float v, float dvs, float rcpPre) noexcept
    {
        v *= kpre;
        v *= rcpPre;
        if (kpk > 0.0f)
            v -= kpk * pk.process (v);
        v = glf.process (v);
        v = eq.process (v);
        v *= 1.0f + kspost * dvs;
        v *= isat;
        v += ksib * dvs;
        dia = v;
        vk = v;
        vk *= rkl;
        vk += ksvk * dvs;
        v *= -rl;
        v += ksva * dvs;
        return v;
    }
};

//==============================================================================
// TUBE_LTP: long tail pair stage, output 1 = return value, output 2 = vout2
struct TubeLtp
{
    Adnl   glf, glf2;
    FltDf2 eq, eq2;
    Pkd    pk, pk2;

    float dia = 0.0f;       // sum of actual anode currents minus ibias
    float vout2 = 0.0f;     // second output voltage

    float rl1 = 0.0f, rl2 = 0.0f, isat = 0.0f, kpk = 0.0f;
    float kpre11 = 0.0f, kpre12 = 0.0f, kpre22 = 0.0f, kpre21 = 0.0f, kprek1 = 0.0f, kprek2 = 0.0f;
    float ksv1 = 0.0f, ksv2 = 0.0f, kspre = 0.0f, kspost = 0.0f, ksib = 0.0f;

    void init (std::vector<double>* scratch)
    {
        glf.init (scratch);
        glf2.init (scratch);
        eq.init();  eq2.init();
        pk.init();  pk2.init();
        dia = 0.0f;
        vout2 = 0.0f;
    }

    void set (double mu, double ra, double isat_, double ibias, double b, double type, double vs,
              double rl1_, double rk, double kcomp, double kpk_, double xth, double xdrop,
              double tattack, double trelease, int neq, double rl2_, double rb, double sr)
    {
        rl1  = (float) rl1_;
        rl2  = (float) rl2_;
        kpk  = (float) kpk_;
        isat = (float) isat_;

        const double rl1d = rl1_, rl2d = rl2_;
        const double rk1 = (rk + rb) * (ra + rl2d) / ((1.0 + mu) * (rk + rb) + (ra + rl2d));
        const double rk2 = (rk + rb) * (ra + rl1d) / ((1.0 + mu) * (rk + rb) + (ra + rl1d));

        kpre11 = (float) (mu / isat_ / (ra + rl1d + (1.0 + mu) * rk1));
        kpre12 = (float) (-mu / isat_ / (ra + rl1d + (1.0 + mu) * rk1) * (1.0 + mu) * rk1 / (ra + rl2d));
        kpre22 = (float) (mu / isat_ / (ra + rl2d + (1.0 + mu) * rk2));
        kpre21 = (float) (-mu / isat_ / (ra + rl2d + (1.0 + mu) * rk2) * (1.0 + mu) * rk2 / (ra + rl1d));
        kprek1 = (float) (-mu / isat_ * (ra + rl2d) / ((1.0 + mu) * (rk + rb) * (2.0 * ra + rl1d + rl2d) + (ra + rl1d) * (ra + rl2d)));
        kprek2 = (float) (-mu / isat_ * (ra + rl1d) / ((1.0 + mu) * (rk + rb) * (2.0 * ra + rl1d + rl2d) + (ra + rl1d) * (ra + rl2d)));

        const double kloop1 = rk1 * (1.0 + mu) / (ra + rl1d);
        const double kloop2 = rk2 * (1.0 + mu) / (ra + rl2d);
        const double rp = (ra + rl1d) * (ra + rl2d) / (2.0 * ra + rl1d + rl2d);
        const double rt = rb + (1.0 + mu) * rk;

        ksv1 = (float) ((ra / (ra + rl1d) * rp + rt) / (rp + rt));
        ksv2 = (float) ((ra / (ra + rl2d) * rp + rt) / (rp + rt));
        kspre  = (float) ((1.0 - kcomp) / vs);
        kspost = (float) (1.0 / vs);
        ksib   = (float) (ibias / vs);
        const double kbias = ibias / isat_;

        glf.setGlf (kbias, b, type, kloop1);
        pk.set (xth, xdrop, tattack, trelease, sr);
        eq.setAdnlEq (neq);

        glf2.setGlf (kbias, b, type, kloop2);
        pk2.set (xth, xdrop, tattack, trelease, sr);
        eq2.setAdnlEq (neq);
    }

    HK_FORCEINLINE float process (float vin1, float vink, float vin2, float dvs, float rcpPre) noexcept
    {
        // second output
        float v = vin1 * kpre12;
        v += vink * kprek2;
        v += vin2 * kpre22;
        v *= rcpPre;
        if (kpk > 0.0f)
            v -= kpk * pk2.process (v);
        v = glf2.process (v);
        v = eq2.process (v);
        v *= 1.0f + kspost * dvs;
        v *= isat;
        v += ksib * dvs;
        dia = v;
        v *= -rl2;
        v += ksv2 * dvs;
        vout2 = v;

        // first output
        v = vin1 * kpre11;
        v += vink * kprek1;
        v += vin2 * kpre21;
        v *= rcpPre;
        if (kpk > 0.0f)
            v -= kpk * pk.process (v);
        v = glf.process (v);
        v = eq.process (v);
        v *= 1.0f + kspost * dvs;
        v *= isat;
        v += ksib * dvs;
        dia += v;
        v *= -rl1;
        v += ksv1 * dvs;
        return v;
    }
};

//==============================================================================
// TUBE_PSS: power supply stage (series resistance and smoothing capacitor)
struct TubePss
{
    FltIi1 lp1, lp2;
    float s = 0.0f;     // low pass filtered sum of dia and snext of this stage
    float r = 0.0f;

    void init() noexcept { lp1.init(); lp2.init(); }

    void set (double r_, double tau, double sr) noexcept
    {
        r = (float) r_;
        lp1.setTau (tau, sr);
        lp2.setTau (tau, sr);
    }

    /** dvs: voltage change at the input, snext: supply current change of the next stage,
        dia: supply current change of this stage */
    HK_FORCEINLINE float process (float dvs, float snext, float dia) noexcept
    {
        s = dia;
        s += snext;
        s = lp1.processLp (s);
        dvs = lp2.processLp (dvs);
        dvs -= r * s;
        return dvs;
    }
};

} // namespace hk
