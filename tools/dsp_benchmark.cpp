// dsp_benchmark.cpp: measures the speed of the DSP core (20 s of audio at 48 kHz, best of 5 runs)
#include "dsp/TwdDlx.h"
#include <chrono>
#include <cstdio>
#include <vector>
int main()
{
    const double sr = 48000; const int n = 48000 * 20, B = 512;
    std::vector<float> sig ((size_t) n);
    for (int i = 0; i < n; ++i) sig[(size_t) i] = (float) (0.1 * std::sin (2 * hk::kPi * 110 * i / sr) + 0.03 * std::sin (2 * hk::kPi * 1234 * i / sr));
    for (int mode : { 0, 2 })
    {
        double best = 1e9; double chk = 0;
        for (int rep = 0; rep < 5; ++rep)
        {
            hk::TwdDlx dsp; dsp.prepare (sr);
            hk::TwdDlx::Params p; p.mode = mode; dsp.setParameters (p);
            std::vector<float> buf = sig;
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; i += B) dsp.process (buf.data() + i, std::min (B, n - i));
            auto t1 = std::chrono::steady_clock::now();
            best = std::min (best, std::chrono::duration<double> (t1 - t0).count());
            chk += buf[(size_t) n - 1];
        }
        std::printf ("mode %d: %6.1f ns/sample  = %5.2f%% of one core at 48 kHz  (%.0fx realtime)  [chk %.3f]\n",
            mode, best / n * 1e9, best / (n / sr) * 100.0, (n / sr) / best, chk);
    }
}
