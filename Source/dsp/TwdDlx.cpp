#include "TwdDlx.h"

#include <cassert>

namespace hk
{
//==============================================================================
void TwdDlx::prepare (double sampleRate)
{
    sr = sampleRate;

    scratch.assign ((size_t) Adnl::auxSize, 0.0);

    g1.init (sr); g2.init (sr); g3.init (sr); g4.init (sr);

    t1.init (&scratch);  t2.init (&scratch);  t3.init (&scratch);
    t4.init (&scratch);  t5.init (&scratch);  t6.init (&scratch);

    hp1.init(); hp2.init(); hp3.init(); hp4.init(); hp5.init();
    lp1.init(); lp2.init(); lp3.init();

    tst1.init (sr); peq1.init (sr); peq2.init (sr); peq3.init (sr);
    hs1.init (sr);  hs2.init (sr);  hs3.init (sr);

    p1.init(); p2.init(); p3.init();

    muteRemaining = 0;
    ltp = false;
    k1 = 0.797f;
    k2 = 0.797f;

    // index of the cutoff frequency of the antiderivative EQ: fc = neq * fs / 12
    neq = 2;
    if (sr >= 88200.0)  neq = 1;
    if (sr >= 176400.0) neq = 0;

    //             mu    ra      isat     ibias    b  type   vs   rl      rk    kcomp kpk    xth    xdrop   tattack  trelease neq  tck
    t2.set (100, 62500, 0.00155, 0.00076, 0, type1, 238, 100000, 1500, 0, 0.25, 0.255, 0.510, 0.01500, 0.0500, neq, 0.0375, sr);
    //             mu    ra      isat     ibias    b  type   vs   rl     rk    kcomp kpk    xth    xdrop   tattack  trelease neq
    t3.set (100, 62500, 0.00160, 0.00073, 0, type1, 238, 56000, 1500, 0, 0.125, 0.272, 0.394, 0.00085, 0.3872, neq, sr);
    //             mu    ra      isat     ibias    b  type   vs   rl1    rk   kcomp kpk    xth    xdrop   tattack  trelease neq  rl2     rb
    t6.set (100, 62500, 0.00160, 0.00074, 0, type1, 238, 82000, 820, 0, 0.05, 0.269, 0.602, 0.01500, 0.0500, neq, 100000, 68000, sr);

    hp1.setFrequency (10.0, sr);
    hp5.setFrequency (40.0, sr);

    // note: the corner frequencies are limited to stay below Nyquist at very low sample rates
    lp1.setLp (std::min (8000.0, 0.45 * sr), true, sr);
    lp2.setLp (std::min (10000.0, 0.45 * sr), std::sqrt (0.5), true, false, sr);
    lp3.setLp (std::min (8000.0, 0.45 * sr), true, sr);

    // forces a complete parameter update on the next call of setParameters()
    hasOld = false;
}

//==============================================================================
void TwdDlx::setParameters (const Params& p)
{
    // "changed()" of the JSFX: all parameters count as changed after prepare()
    const bool first = ! hasOld;
    const auto changed = [first] (auto a, auto b) { return first || differs (a, b); };

    const bool hcGin    = changed (p.gin,    old.gin);
    const bool hcTube1  = changed (p.tube1,  old.tube1);
    const bool hcVol    = changed (p.vol,    old.vol);
    const bool hcBass   = changed (p.bass,   old.bass);
    const bool hcMid    = changed (p.mid,    old.mid);
    const bool hcTreble = changed (p.treble, old.treble);
    const bool hcFm     = changed (p.fm,     old.fm);
    const bool hcQm     = changed (p.qm,     old.qm);
    const bool hcMaster = changed (p.master, old.master);
    const bool hcMode   = changed (p.mode,   old.mode);
    const bool hcSag    = changed (p.sag,    old.sag);
    const bool hcGpPre  = changed (p.gpPre,  old.gpPre);
    const bool hcGpPost = changed (p.gpPost, old.gpPost);
    const bool hcFp     = changed (p.fp,     old.fp);
    const bool hcQp     = changed (p.qp,     old.qp);
    const bool hcGsPre  = changed (p.gsPre,  old.gsPre);
    const bool hcGsPost = changed (p.gsPost, old.gsPost);
    const bool hcFs     = changed (p.fs,     old.fs);
    const bool hcGout   = changed (p.gout,   old.gout);

    const int muteSamples = (int) std::lround (kMuteSeconds * sr);

    if (hcGin)
    {
        const double gin = 0.5 * std::floor (p.gin * 2.0 + 0.5);
        g1.set (std::pow (10.0, 0.05 * (gin + 12.0)) * std::sqrt (1.2), true);
    }

    if (hcBass || hcMid || hcTreble || hcFm || hcQm)
    {
        const double bass   = std::pow (p.bass / 100.0, 2.0);
        const double mid    = std::pow (p.mid / 100.0, 2.0);
        const double treble = std::pow (p.treble / 100.0, 2.0);
        const double fm     = iso266 (p.fm);
        const double qm     = iso266 (p.qm);
        tst1.setTst (bass, mid, treble, fm, qm, true, true, true, sr);
    }

    if (hcGpPre || hcGpPost || hcFp || hcQp)
    {
        const double kp1 = std::pow (10.0, 0.05 * p.gpPre);
        const double kp2 = std::pow (10.0, 0.05 * p.gpPost);
        const double fp  = iso266 (p.fp);
        const double qp  = iso266 (p.qp);
        const double qp2 = qp * std::sqrt (kp2);
        const double qp1 = qp2 * std::sqrt (kp2 * kp1);
        peq1.setPeq (kp1, fp, qp1, true, true, true, sr);
        peq2.setPeq (kp1, fp, qp1, true, true, true, sr);
        peq3.setPeq (kp2, fp, qp2, true, true, true, sr);
    }

    if (hcGsPre || hcGsPost || hcFs)
    {
        const double ks1 = std::pow (10.0, 0.05 * p.gsPre);
        const double ks2 = std::pow (10.0, 0.05 * p.gsPost);
        const double fs  = iso266 (p.fs);
        double fs2 = fs * std::sqrt (ks2);
        if (fs2 >= 0.4 * sr) fs2 = 0.4 * sr;
        double fs1 = fs2 * std::sqrt (ks2 * ks1);
        if (fs1 >= 0.4 * sr) fs1 = 0.4 * sr;
        hs1.setHs (ks1, fs1, true, true, sr);
        hs2.setHs (ks1, fs1, true, true, sr);
        hs3.setHs (ks2, fs2, true, true, sr);
    }

    if (hcTube1)
    {
        muteRemaining = muteSamples;

        if (p.tube1 == 1)   // 12AX7
        {
            //             mu    ra      isat     ibias    b  type   vs   rl      rk    kcomp kpk  xth   xdrop   tattack  trelease neq tck
            t1.set (100, 62500, 0.00165, 0.00076, 0, type1, 238, 100000, 1500, 0, 0, 0.25, 0.250, 0.01000, 0.0500, neq, 0.0375, sr);
        }
        else                // 12AY7
        {
            t1.set (44, 25000, 0.00220, 0.00120, 0, type1, 238, 100000, 820, 0, 0, 0.25, 0.250, 0.01000, 0.0500, neq, 0.0205, sr);
        }
    }

    if (hcMode)
    {
        muteRemaining = muteSamples;

        if (p.mode == 0)        // CD 5E3
        {
            ltp = false;
            k1 = 0.797f;
            k2 = 0.940f;
            t4.set (125, 40000, 0.1100, 0.04200, 0, type2, 346, 3000, 540, 1, 0.25, 0.309, 0.618, 0.00575, 0.0276, neq, 0.00675, sr);
            t5.set (125, 40000, 0.1200, 0.04200, 0, type2, 346, 3000, 540, 1, 0.30, 0.325, 0.593, 0.00155, 0.0234, neq, 0.00675, sr);
            hp2.setFrequency (0.41, sr);
            hp3.setFrequency (5.8, sr);
            hp4.setFrequency (6.4, sr);
        }
        else if (p.mode == 1)   // CD BAL
        {
            ltp = false;
            k1 = 0.797f;
            k2 = 0.797f;
            t4.set (125, 40000, 0.1100, 0.04200, 0, type2, 346, 3000, 540, 1, 0.25, 0.309, 0.618, 0.00575, 0.0276, neq, 0.00675, sr);
            t5.set (125, 40000, 0.1100, 0.04200, 0, type2, 346, 3000, 540, 1, 0.25, 0.309, 0.618, 0.00575, 0.0276, neq, 0.00675, sr);
            hp2.setFrequency (0.41, sr);
            hp3.setFrequency (5.8, sr);
            hp4.setFrequency (5.8, sr);
        }
        else                    // LTP
        {
            ltp = true;
            k1 = 0.792f;
            k2 = 0.772f;
            t4.set (125, 40000, 0.1100, 0.04200, 0, type2, 346, 3000, 540, 1, 0.25, 0.309, 0.618, 0.00594, 0.0278, neq, 0.00675, sr);
            t5.set (125, 40000, 0.1100, 0.04200, 0, type2, 346, 3000, 540, 1, 0.25, 0.309, 0.618, 0.00663, 0.0285, neq, 0.00675, sr);
            hp2.setFrequency (10.0, sr);
            hp3.setFrequency (5.7, sr);
            hp4.setFrequency (5.6, sr);
        }
    }

    if (hcVol)
        g2.set (std::pow (p.vol / 100.0, 2.0), true);

    if (hcGout || hcMode)
    {
        const double gout = std::pow (10.0, 0.05 * p.gout) * 0.5 / ((double) t4.rl * t4.isat + (double) t5.rl * t5.isat);
        g3.set (gout, true);
    }

    if (hcSag)
    {
        const double sag = p.sag * 0.01;
        p1.set (500.0 * sag,   0.008,  sr);
        p2.set (5100.0 * sag,  0.0816, sr);
        p3.set (22000.0 * sag, 0.352,  sr);
    }

    if (hcMaster)
        g4.set ((double) kltp * 16.0 * std::pow (p.master / 100.0, 2.0), true);

    // the shared reciprocal in tick() relies on these (all true for the circuit values above)
    assert (! differs (t1.kspre, t2.kspre) && ! differs (t1.kspre, t3.kspre) && ! differs (t1.kspre, t6.kspre));
    assert (! differs (t4.kspre, 0.0f) && ! differs (t5.kspre, 0.0f));

    old = p;
    hasOld = true;
}

//==============================================================================
template <bool Ltp>
HK_FORCEINLINE float TwdDlx::tick (float spl0) noexcept
{
    // the two ck stages of the phase splitter share their average cathode voltage
    t4.advk = 0.5f * (t4.advk + t5.advk);
    t5.advk = t4.advk;

    // supply current changes (from the previous sample)
    const float dia1 = t4.dia + t5.dia;
    const float dig  = kgrid * dia1;
    const float dia3 = Ltp ? t1.dia + t2.dia + t6.dia
                           : t1.dia + t2.dia + t3.dia;

    const float dvs1 = p1.process (0.0f,  p2.s, dia1);
    const float dvs2 = p2.process (dvs1, p3.s, dig);
    const float dvs3 = p3.process (dvs2, 0.0f,  dia3);

    // t1, t2, t3 and t6 have the same supply compensation (vs = 238, kcomp = 0), t4 and t5 have none
    // (kcomp = 1): one division per sample instead of one per stage
    const float rcp3 = 1.0f / (1.0f + t1.kspre * dvs3);

    spl0 = g1.process (spl0);
    spl0 = t1.process (spl0, dvs3, rcp3);

    spl0 = hp1.processHp (spl0);
    spl0 = g2.process (spl0);
    spl0 = tst1.process (spl0);
    spl0 = lp1.process (spl0);
    spl0 = t2.process (spl0, dvs3, rcp3);
    spl0 = hp2.processHp (spl0);
    spl0 = lp3.process (spl0);

    if (! Ltp)
    {
        spl0 = t3.process (spl0, dvs3, rcp3);
    }
    else
    {
        spl0 = g4.process (spl0);
        spl0 = t6.process (spl0, 0.0f, 0.0f, dvs3, rcp3);
    }

    spl0 *= k1;
    spl0 = hp3.processHp (spl0);
    spl0 = peq1.process (spl0);
    spl0 = hs1.process (spl0);
    spl0 = t4.process (spl0, dvs2, 1.0f);

    float aux = Ltp ? k2 * t6.vout2 : k2 * t3.vk;

    aux = hp4.processHp (aux);
    aux = peq2.process (aux);
    aux = hs2.process (aux);
    aux = t5.process (aux, dvs2, 1.0f);
    spl0 -= aux;

    spl0 = peq3.process (spl0);
    spl0 = hs3.process (spl0);
    spl0 = hp5.processHp (spl0);
    spl0 = lp2.process (spl0);

    spl0 = g3.process (spl0);
    return spl0;
}

void TwdDlx::process (float* HK_RESTRICT data, int numSamples) noexcept
{
    if (ltp)
        for (int i = 0; i < numSamples; ++i)
            data[i] = tick<true> (data[i]);
    else
        for (int i = 0; i < numSamples; ++i)
            data[i] = tick<false> (data[i]);

    // muting after a tube / phase splitter change (the chain keeps running meanwhile)
    if (muteRemaining > 0)
    {
        const int n = std::min (muteRemaining, numSamples);
        std::fill (data, data + n, 0.0f);
        muteRemaining -= n;
    }
}

float TwdDlx::processSample (float x) noexcept
{
    process (&x, 1);
    return x;
}

} // namespace hk
