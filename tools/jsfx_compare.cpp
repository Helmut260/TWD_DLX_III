// jsfx_compare.cpp  (optional developer tool, not part of the plugin build)
//
// Runs the original JSFX (through the open-source JSFX interpreter "ysfx") and the C++ port
// with identical input and reports the difference. Used to verify the port.
//
//   git clone --recurse-submodules https://github.com/jpcima/ysfx.git
//   cmake -S ysfx -B ysfx-build -DCMAKE_BUILD_TYPE=Release -DYSFX_GFX=OFF -DYSFX_PLUGIN=OFF
//   cmake --build ysfx-build
//   g++ -std=c++17 -O2 -Iysfx/include -ISource tools/jsfx_compare.cpp Source/dsp/TwdDlx.cpp \
//       ysfx-build/libysfx.a -lpthread -ldl -o jsfx_compare
//   ./jsfx_compare /path/to/folder/with/TWD_DLX_III.jsfx-and-HK_LIB_*.jsfx-inc
//
// (the JSFX mutes for 100 ms after a tube/mode change using a wall-clock timer, the port uses
//  a sample counter, so the test feeds silence first and then waits before the test signal)
#include "ysfx.h"
#include "dsp/TwdDlx.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <thread>
#include <vector>

static void logger (intptr_t, ysfx_log_level lvl, const char* msg) { if (lvl >= ysfx_log_warning) std::printf ("  [ysfx] %s\n", msg); }

struct Cfg { const char* name; double sr; double v[19]; };
//                      gin tube vol  bass mid  treb fm  qm  mast mode sag gpPre gpPost fp  qp gsPre gsPost fs  gout
static const Cfg cfgs[] = {
  { "default (12AX7, LTP)",           48000, { 0, 1, 50, 50, 50, 50, 56, -6, 25, 2, 20, 0, 2.5, 38, 6, 0, 3, 62, 0 } },
  { "12AY7, CD 5E3",                  48000, { 0, 0, 50, 50, 50, 50, 56, -6, 25, 0, 20, 0, 2.5, 38, 6, 0, 3, 62, 0 } },
  { "12AX7, CD BAL",                  44100, { 0, 1, 50, 50, 50, 50, 56, -6, 25, 1, 20, 0, 2.5, 38, 6, 0, 3, 62, 0 } },
  { "hot: gain+6 vol80 sag60 LTP",    48000, { 6, 1, 80, 70, 40, 80, 60, -3, 60, 2, 60, 6, 6, 40, 3, 6, 6, 60, -3 } },
  { "hot: CD 5E3 sag 100",            96000, { 12, 1, 100, 30, 70, 20, 50, 0, 25, 0, 100, 12, 12, 30, 12, 12, 12, 56, 0 } },
  { "clean: 12AY7 CD BAL sag 0",      88200, { -6, 0, 30, 50, 50, 50, 56, -6, 25, 1, 0, 0, 0, 38, 6, 0, 0, 62, 3 } },
  { "192k default",                  192000, { 0, 1, 50, 50, 50, 50, 56, -6, 25, 2, 20, 0, 2.5, 38, 6, 0, 3, 62, 0 } },
};

static std::vector<float> makeSignal (int type, double sr, int n)
{
    std::vector<float> x ((size_t) n);
    std::mt19937 rng (42);
    std::uniform_real_distribution<double> u (-1.0, 1.0);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        double s = 0;
        switch (type)
        {
            case 0: s = 0.05 * std::sin (2 * hk::kPi * 110 * t) + 0.03 * std::sin (2 * hk::kPi * 330 * t); break;
            case 1: s = 0.5  * std::sin (2 * hk::kPi * 110 * t) + 0.3  * std::sin (2 * hk::kPi * 330 * t); break;
            case 2: s = 0.2 * u (rng); break;
            case 3: { const double e = std::exp (-4.0 * t); for (int h = 1; h <= 6; ++h) s += 0.3 * e / h * std::sin (2 * hk::kPi * 82.4 * h * t); } break;
        }
        x[(size_t) i] = (float) s;
    }
    return x;
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: jsfx_compare <folder with TWD_DLX_III.jsfx>\n"); return 2; }
    const std::string dir = argv[1];
    const std::string jsfxPath = dir + "/TWD_DLX_III.jsfx";
    const int N = 48000, B = 512;
    int bad = 0;

    for (const auto& c : cfgs)
    {
        for (int sig = 0; sig < 4; ++sig)
        {
            // ---- JSFX (original) via ysfx
            ysfx_config_t* cfg = ysfx_config_new();
            ysfx_set_import_root (cfg, dir.c_str());
            ysfx_set_log_reporter (cfg, logger);
            const int lead = ((int) (0.15 * c.sr) / B + 1) * B;   // longer than the 100 ms mute
            ysfx_t* fx = ysfx_new (cfg);
            if (! ysfx_load_file (fx, jsfxPath.c_str(), 0)) { std::printf ("load failed\n"); return 2; }
            if (! ysfx_compile (fx, ysfx_compile_no_gfx | ysfx_compile_no_serialize)) { std::printf ("compile failed\n"); return 2; }
            for (uint32_t i = 0; i < 19; ++i) ysfx_slider_set_value (fx, i, c.v[i]);
            ysfx_set_sample_rate (fx, c.sr);
            ysfx_set_block_size (fx, B);
            ysfx_init (fx);

            std::vector<float> in (lead + N, 0.0f);
            auto s = makeSignal (sig, c.sr, N);
            std::copy (s.begin(), s.end(), in.begin() + lead);

            std::vector<float> ref (in.size(), 0.0f);
            auto runBlocks = [&] (int from, int to)
            {
                for (int i = from; i < to; i += B)
                {
                    const int n = std::min (B, to - i);
                    const float* ins[1]  = { in.data() + i };
                    float*       outs[1] = { ref.data() + i };
                    ysfx_process_float (fx, ins, outs, 1, 1, (uint32_t) n);
                }
            };
            runBlocks (0, lead);
            std::this_thread::sleep_for (std::chrono::milliseconds (250));   // JSFX mute timer is wall-clock based
            runBlocks (lead, lead + N);
            ysfx_free (fx);
            ysfx_config_free (cfg);

            // ---- C++ port (float), processed in blocks like a host would
            hk::TwdDlx dsp;
            dsp.prepare (c.sr);
            hk::TwdDlx::Params p;
            p.gin = (float) c.v[0]; p.tube1 = (int) c.v[1]; p.vol = (float) c.v[2]; p.bass = (float) c.v[3];
            p.mid = (float) c.v[4]; p.treble = (float) c.v[5]; p.fm = (float) c.v[6]; p.qm = (float) c.v[7];
            p.master = (float) c.v[8]; p.mode = (int) c.v[9]; p.sag = (float) c.v[10];
            p.gpPre = (float) c.v[11]; p.gpPost = (float) c.v[12]; p.fp = (float) c.v[13]; p.qp = (float) c.v[14];
            p.gsPre = (float) c.v[15]; p.gsPost = (float) c.v[16]; p.fs = (float) c.v[17]; p.gout = (float) c.v[18];
            dsp.setParameters (p);

            std::vector<float> mine = in;
            for (int i = 0; i < lead + N; i += B)
                dsp.process (mine.data() + i, std::min (B, lead + N - i));

            double maxRef = 0, maxDiff = 0, sumRef2 = 0, sumDiff2 = 0;
            for (int i = lead; i < lead + N; ++i)
            {
                const double d = (double) mine[(size_t) i] - (double) ref[(size_t) i];
                maxRef = std::max (maxRef, std::abs ((double) ref[(size_t) i]));
                maxDiff = std::max (maxDiff, std::abs (d));
                sumRef2 += (double) ref[(size_t) i] * ref[(size_t) i];
                sumDiff2 += d * d;
            }
            const double relDb = 10.0 * std::log10 ((sumDiff2 + 1e-30) / (sumRef2 + 1e-30));
            const bool ok = maxRef > 1e-4 && relDb < -60.0;
            if (! ok) ++bad;
            std::printf ("%-30s sig%d  JSFX peak %.4f  max|diff| %.2e  error %7.1f dB  %s\n", c.name, sig, maxRef, maxDiff, relDb, ok ? "OK" : "MISMATCH");
        }
    }
    std::printf (bad == 0 ? "\nALL MATCH\n" : "\n%d MISMATCH(ES)\n", bad);
    return bad;
}
