// Standalone sanity tests of the DSP core (no JUCE needed).
#include "dsp/TwdDlx.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

// reference GLF (open loop), copied from the formula in the JSFX library
static double glfRef (double x, double k0, double b, double type)
{
    const double va  = std::log (k0) / std::log (1.0 + std::exp (b));
    const double kaa = -1.0 / va * std::pow (1.0 + std::exp (b), 1.0 - va) / std::exp (b);
    const double vb  = std::log (1.0 - k0) / std::log (1.0 + std::exp (-b));
    const double kab = -1.0 / vb * std::pow (1.0 + std::exp (-b), 1.0 - vb) / std::exp (-b);
    return (1.0 - type) * (std::pow (1.0 + std::exp (b - kaa * x), va) - k0)
         + type * (1.0 - std::pow (1.0 + std::exp (-b + kab * x), vb) - k0);
}

static void testAdnlOpenLoop()
{
    std::vector<double> scratch ((size_t) hk::Adnl::auxSize);
    hk::Adnl a;  a.init (&scratch);
    const double k0 = 0.46, b = 0.0, type = 0.5;
    a.setGlf (k0, b, type, 0.0);

    // the state starts at x = 0: settle on the start value first to skip the initial jump
    a.process (-9.0f); a.process (-9.0f);

    double maxErr = 0.0;
    for (int i = 0; i <= 18000; ++i)
    {
        const float x = -9.0f + 0.001f * (float) i;
        maxErr = std::max (maxErr, std::abs ((double) a.process (x) - glfRef ((double) x - 0.0005, k0, b, type)));
    }

    std::printf ("ADNL open loop : max deviation from analytic GLF = %.2e\n", maxErr);
    CHECK (maxErr < 5e-3, "ADNL open loop deviates from the analytic GLF");
}

static void testAdnlClosedLoop()
{
    std::vector<double> scratch ((size_t) hk::Adnl::auxSize);
    hk::Adnl a;  a.init (&scratch);
    const double k0 = 0.46, kloop = 5.0;
    a.setGlf (k0, 0.0, 0.5, kloop);

    a.process (-40.0f); a.process (-40.0f);      // skip the initial jump from x = 0

    double prev = -1e9, maxY = -1e9, minY = 1e9;
    bool monotonic = true;
    for (int i = 0; i <= 8000; ++i)
    {
        const double y = a.process (-40.0f + 0.01f * (float) i);
        if (y < prev - 2e-3) monotonic = false;
        prev = y; maxY = std::max (maxY, y); minY = std::min (minY, y);
    }
    std::printf ("ADNL closed loop: y range %.4f .. %.4f (expected about %.4f .. %.4f)\n", minY, maxY, -k0, 1 - k0);
    CHECK (monotonic, "closed loop transfer function is not monotonic");
    CHECK (minY >= -k0 - 2e-3 && maxY <= 1 - k0 + 2e-3, "closed loop output out of range");
}

static bool runAmp (double sr, const hk::TwdDlx::Params& p, double freq, double amp, double seconds, double* peakOut = nullptr, double* rmsOut = nullptr)
{
    hk::TwdDlx dsp;
    dsp.prepare (sr);
    dsp.setParameters (p);

    const int n = (int) (seconds * sr);
    std::vector<float> buf ((size_t) n);
    for (int i = 0; i < n; ++i)
        buf[(size_t) i] = (float) (amp * std::sin (2.0 * hk::kPi * freq * i / sr));

    for (int i = 0; i < n; i += 512)            // block processing like a host
        dsp.process (buf.data() + i, std::min (512, n - i));

    double peak = 0, sum = 0; int cnt = 0;
    for (int i = 0; i < n; ++i)
    {
        const double y = buf[(size_t) i];
        if (! std::isfinite (y)) return false;
        if (i > (int) (0.3 * sr)) { peak = std::max (peak, std::abs (y)); sum += y * y; ++cnt; }
    }
    if (peakOut) *peakOut = peak;
    if (rmsOut)  *rmsOut = std::sqrt (sum / std::max (1, cnt));
    return true;
}

static void testAmpAllConfigs()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int tube = 0; tube < 2; ++tube)
            for (int mode = 0; mode < 3; ++mode)
                for (double amp : { 0.001, 0.05, 0.5, 1.0 })
                {
                    hk::TwdDlx::Params p;  p.tube1 = tube;  p.mode = mode;
                    double peak = 0, rms = 0;
                    const bool ok = runAmp (sr, p, 220.0, amp, 1.0, &peak, &rms);
                    CHECK (ok, "non-finite output: sr=%g tube=%d mode=%d amp=%g", sr, tube, mode, amp);
                    CHECK (peak < 100.0, "output too large: sr=%g tube=%d mode=%d amp=%g peak=%g", sr, tube, mode, amp, peak);
                    CHECK (rms > 0.0, "silent output: sr=%g tube=%d mode=%d amp=%g", sr, tube, mode, amp);
                    if (sr == 44100.0 && amp == 0.05)
                        std::printf ("sr=%6.0f tube=%d mode=%d in=0.05 -> peak %.4f rms %.4f\n", sr, tube, mode, peak, rms);
                }
}

static void testRandomAutomation()
{
    std::mt19937 rng (1234);
    auto uni = [&] (double lo, double hi, double step) { return (float) (lo + step * std::floor (std::uniform_real_distribution<double> (0, 1) (rng) * ((hi - lo) / step + 1))); };

    hk::TwdDlx dsp;
    dsp.prepare (48000.0);
    hk::TwdDlx::Params p;
    dsp.setParameters (p);

    bool finite = true;
    for (int blk = 0; blk < 600 && finite; ++blk)
    {
        p.gin = uni (-12, 12, 0.5);  p.tube1 = (int) uni (0, 1, 1);   p.vol = uni (0, 100, 2.5);
        p.bass = uni (0, 100, 2.5);  p.mid = uni (0, 100, 2.5);       p.treble = uni (0, 100, 2.5);
        p.fm = uni (44, 68, 0.5);    p.qm = uni (-18, 6, 0.5);        p.master = uni (0, 100, 2.5);
        p.mode = (int) uni (0, 2, 1); p.sag = uni (0, 100, 2.5);
        p.gpPre = uni (0, 24, 0.5);  p.gpPost = uni (0, 24, 0.5);     p.fp = uni (26, 50, 0.5);  p.qp = uni (-6, 18, 0.5);
        p.gsPre = uni (0, 24, 0.5);  p.gsPost = uni (0, 24, 0.5);     p.fs = uni (50, 74, 0.5);  p.gout = uni (-12, 12, 0.5);
        dsp.setParameters (p);
        float buf[480];
        for (int i = 0; i < 480; ++i)
            buf[i] = (float) (0.3 * std::sin (0.05 * (blk * 480 + i)));
        dsp.process (buf, 480);
        for (float v : buf)
            if (! std::isfinite (v))
                finite = false;
    }
    CHECK (finite, "non-finite output during random parameter automation");
    std::printf ("random automation: %s\n", finite ? "finite output" : "NON-FINITE OUTPUT");
}

// Regression: single precision antiderivative antialiasing used to turn rounding errors into noise
// (up to -10 dBFS) when the input was silent or very quiet.
static void testSilenceAndQuietInput()
{
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    double worst = 0.0;

    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int tube = 0; tube < 2; ++tube)
            for (int mode = 0; mode < 3; ++mode)
                for (float level : { 0.0f, 1e-7f, 1e-5f })
                {
                    hk::TwdDlx dsp;  dsp.prepare (sr);
                    hk::TwdDlx::Params p;  p.tube1 = tube;  p.mode = mode;  dsp.setParameters (p);
                    const int n = (int) (3 * sr);
                    std::vector<float> b ((size_t) n);
                    for (auto& v : b) v = level * u (rng);
                    for (int i = 0; i < n; i += 512) dsp.process (b.data() + i, std::min (512, n - i));
                    double peak = 0.0;
                    for (int i = (int) sr; i < n; ++i) peak = std::max (peak, (double) std::abs (b[(size_t) i]));
                    worst = std::max (worst, peak);
                }

    std::printf ("silence / quiet input: worst output peak %.2e (%.1f dBFS)\n", worst, 20.0 * std::log10 (worst + 1e-30));
    CHECK (worst < 1e-3, "noise with silent / very quiet input: peak %g", worst);     // -60 dBFS (was up to 0.3)
}

int main()
{
    testAdnlOpenLoop();
    testAdnlClosedLoop();
    testAmpAllConfigs();
    testRandomAutomation();
    testSilenceAndQuietInput();
    std::printf (failures == 0 ? "ALL TESTS PASSED\n" : "%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
