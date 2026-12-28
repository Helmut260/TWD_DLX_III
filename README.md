# TWD DLX III

Fender Tweed Deluxe 5e3 (and variants with a tighter sound) as a **VST3 plugin**, built with JUCE.
C++ port of the JSFX *TWD DLX III* by Helmut Keller Audio.

* 12AY7 / 12AX7 input tube, tone stack with sweepable mid, three phase splitter circuits
  (cathodyne 5E3, cathodyne balanced, long tail pair), power supply sag, speaker resonance and
  speaker inductance models
* Tube stages are modelled with antiderivative antialiasing (ADNL)
* Single precision (`float`) DSP, compiled for AVX2/FMA (see *Performance*)
* Own editor with toolbar, two parameter pages and preset files (see *User interface*)

## User interface

```
+------------------------------------------------------------------------------+
| TWD DLX III | [ preset name       v ] | [Main][Options] |            | [=] |   toolbar
+------------------------------------------------------------------------------+
|  Input | Helmut Keller Audio | Output                                           |   row 1 \  parameter
|  Pre Amp (Tube 1 ... Q)                                  | Phase Splitter      |   row 2 /  page
+------------------------------------------------------------------------------+
```

* **Main / Options** switch between the two parameter pages (Options: Power, Speaker Resonance, Speaker Inductance).
* **Menu button** (three bars): *GUI size 50 % ... 200 %* (preferred numbers 50, 63, 80, 100, 125, 160, 200),
  *Screenshot (F12)*, *Open screenshot folder* and *About*. *About* shows plugin name, version, manufacturer and a link to the website in
  an overlay inside the plugin window (dimmed background, title bar with close button; a click outside, `Esc`
  or the close button close it).
* **Screenshot** (`F12` while the plugin window has the keyboard focus, or via the menu): the picture of the
  plugin window (including an open menu, keypad or About overlay) is taken first; then a small menu asks for
  *Copy to clipboard*, *Save as file* or *Cancel*. Files: `Documents\Helmut Keller Audio\TWD DLX III\Screenshots\Twd3_0001.png`,
  `Twd3_0002.png`, ... (next number = highest number + 1); the size follows the Windows display scaling.
* **Preset selector**: click to open a menu with the presets from the preset folder, *Load preset file...*,
  *Save preset* (asks before overwriting an existing file), *Save preset as...* and *Open preset folder*. Presets are XML files (`.twd3preset`) in
  `Documents\Helmut Keller Audio\TWD DLX III\Presets`; the name of the current preset is saved with the project.
* **Knobs**: drag up/down (or left/right) to change, `Shift` = fine; **mouse wheel** = exactly one parameter step
  per notch; **double click** = default value; **click on the value text** = on-screen number pad (mouse, pen,
  touch; a keyboard works too). It shows a preview of the rounded value; `OK` applies it, `X`, `Esc` or a tap outside
  the pad cancels. Decimal comma and `k` (always typed value x 1000, for every parameter: `1.25k` = 1250) are understood. Values of 1000 and more are shown as value / 1000, blank, `k` and the unit directly attached (`1.25 kHz`, `2 k`); below 1000 the unit follows after a blank (`630 Hz`, `50 %`), the value is rounded to the parameter resolution.
  For *Circuit* a click on the text opens a menu.
* The window size (50 % ... 200 %, fixed aspect ratio) is chosen in the menu (or by the host) and stored in the project.
* All menus open inside the plugin window and use the same text size as the parameter values.
* **Master** (LTP Master) is greyed out (and ignores the mouse) unless *Circuit* is *LTP*; its value is kept.
* The Explorer window of *Open preset folder* is brought in front of the host window
  (on Windows it is raised after it opens).
* Look: near-black 3D style with an amber accent (bevelled panels, glossy knobs, pill switches with a sphere thumb).
  All colours, font sizes and the base size are in `Source/Gui/Theme.h`.

## Channel handling

One DSP instance runs per plugin instance:

| Track  | Processing                                         |
|--------|----------------------------------------------------|
| mono   | mono in -> mono out                                |
| stereo | `(L + R) / 2` is processed once and sent to L and R |

## Build

Requirements: CMake >= 3.22, a C++17 compiler. JUCE is downloaded automatically (FetchContent).
On Linux the usual JUCE development packages are needed (ALSA, X11, freetype, ...).

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The plugin is created in `build/TWD_DLX_III_artefacts/<config>/VST3/`. Copy `TWD DLX III.vst3` to your
VST3 folder (Windows: `C:\Program Files\Common Files\VST3`, macOS: `~/Library/Audio/Plug-Ins/VST3`,
Linux: `~/.vst3`) or set `COPY_PLUGIN_AFTER_BUILD TRUE` in `CMakeLists.txt`.

### GitHub Actions

`.github/workflows/build.yml` builds the **Windows VST3** on every push / pull request (Actions tab -> run ->
*Artifacts*: `TWD_DLX_III-Windows-VST3`). The tests run in a second job *in parallel* (a failing test is shown in
the run, but does not stop the plugin from being produced). Pushing a tag like `v1.1.0` additionally creates a
GitHub release with the zipped plugin. macOS / Linux builds are not part of the workflow, the CMake project
itself still builds there.

Why it is fast:

* only the JUCE modules that are really used are compiled (`juce_audio_processors`, `juce_gui_basics`),
* the build folder is cached between runs (normally only the changed files are compiled; the first run after a
  change of `CMakeLists.txt` is slow again),
* link time optimisation is off for normal builds and on for release tags (`-DTWD_ENABLE_LTO=ON/OFF`; the DSP
  core is a single translation unit and does not gain from it),
* the files of a target are compiled in parallel (`/MP`), a newer push cancels the run of the older one.

Tests (no plugin host needed):

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DTWD_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build
```

## Parameters

| ID        | Name            | Range          | Step | Default |
|-----------|-----------------|----------------|------|---------|
| `gin`     | Input Gain      | -12 .. 12 dB   | 0.5  | 0       |
| `tube1`   | Tube 1          | 12AY7, 12AX7   |      | 12AX7   |
| `vol`     | Volume          | 0 .. 100 %     | 2.5  | 50      |
| `bass`    | Bass            | 0 .. 100 %     | 2.5  | 50      |
| `mid`     | Mid             | 0 .. 100 %     | 2.5  | 50      |
| `treble`  | Treble          | 0 .. 100 %     | 2.5  | 50      |
| `fm`      | Mid Freq        | 44 .. 68 dBHz  | 0.5  | 56 (630 Hz) |
| `qm`      | Mid Q           | -18 .. 6 dB    | 0.5  | -6      |
| `master`  | LTP Master      | 0 .. 100 %     | 2.5  | 25      |
| `mode`    | Phase Splitter  | CD 5E3, CD BAL, LTP | | LTP     |
| `sag`     | Sag             | 0 .. 100 %     | 2.5  | 20      |
| `gp_pre`  | Res. Pre Gain   | 0 .. 24 dB     | 0.5  | 0       |
| `gp_post` | Res. Post Gain  | 0 .. 24 dB     | 0.5  | 2.5     |
| `fp`      | Res. Freq       | 26 .. 50 dBHz  | 0.5  | 38      |
| `qp`      | Res. Qts        | -6 .. 18 dB    | 0.5  | 6       |
| `gs_pre`  | Ind. Pre Gain   | 0 .. 24 dB     | 0.5  | 0       |
| `gs_post` | Ind. Post Gain  | 0 .. 24 dB     | 0.5  | 3       |
| `fs`      | Ind. Freq       | 50 .. 74 dBHz  | 0.5  | 62      |
| `gout`    | Output Gain     | -12 .. 12 dB   | 0.5  | 0       |

Frequency and Q knobs are stored in dBHz (`20*log10(f)`) like in the JSFX and displayed rounded to the
ISO 266 series. The parameter IDs are the keys of saved states (and of future presets) - do not rename them.

## Source layout

```
Source/
  PluginProcessor.*      JUCE wrapper: parameters (APVTS), mono/stereo handling, state, preset files
  PluginEditor.*         editor: toolbar, pages, preset menu, main menu, About overlay
  Gui/Theme.h            colours, fonts, base size
  Gui/LookAndFeel.h      3D dark look for buttons, menus, text editors
  Gui/WinUtil.*          Windows helper: raise the Explorer window
  Gui/Widgets.*          ParamControl (knob / switch), GroupBox, ParamPage, PresetSelector, IconButton, AboutOverlay
  dsp/HkCommon.h         iso266, coefficient smoothing, gain          (HK_LIB_TOOLS/SMOOTH/GAIN)
  dsp/HkFilters.h        1st/2nd order filters, state variable filters (HK_LIB_FLT_II/DF/SV)
  dsp/HkAdnl.h           antiderivative antialiased nonlinearity       (HK_LIB_ADNL)
  dsp/HkTube.h           tube stages, power supply, peak detector      (HK_LIB_TUBE/PKD)
  dsp/TwdDlx.*           the amp itself: parameter_update() and @sample (TWD_DLX_III.jsfx)
tests/                   DSP smoke tests, wrapper + GUI control tests (wheel, double click, text entry, presets)
tools/jsfx_compare.cpp   optional: compares the port with the original JSFX (via ysfx)
tools/dsp_benchmark.cpp  speed measurement of the DSP core
tools/render_gui.cpp     renders the GUI pages to PNG (optional width argument) (target TWD_gui_render, with -DTWD_BUILD_TESTS=ON)
```

The DSP core has no JUCE dependency. The `set()` calls in `TwdDlx.cpp` use the same argument order and
values as the JSFX, so they can be compared line by line.

## Performance

* The whole signal path, all filter states, smoothed coefficients and the nonlinearity tables are `float`.
  Coefficient design (the `set...()` functions, parameter conversion, building the ADNL tables) runs in
  `double` when a parameter changes and is rounded once to `float`. This costs nothing on the audio thread
  and avoids precision problems, e.g. `1 - exp(-x)` for the 0.41 Hz high pass or the cumulative integral in
  the ADNL tables.
* The ADNL antiderivative is re-centred at the bias point and table rows are padded to one cache line, so the
  antialiasing keeps its precision in single precision, also for quiet signals.
* Whole blocks are processed in one tight loop (`TwdDlx::process`), the LTP / cathodyne switch is a
  compile-time template parameter, all per-sample functions are force-inlined, coefficient smoothing is skipped
  while no parameter moves, the muting is applied once per block, mono tracks are processed in place.
* Build flags (`twd_optimization` in `CMakeLists.txt`): `-O3 -mavx2 -mfma -fno-math-errno -fno-trapping-math
  -ffp-contract=fast` (MSVC: `/O2 /arch:AVX2`). **The Windows and Linux x86-64 builds therefore need a CPU with
  AVX2 and FMA** (Intel Haswell / AMD Excavator or newer, i.e. 2013+). Use `-DTWD_ENABLE_AVX2=OFF` for a generic
  build. macOS builds are universal (arm64 + x86_64) without AVX2 flags; Apple Silicon uses NEON/FMA natively.
* Measured on the development machine (`tools/dsp_benchmark.cpp`, built with `-DTWD_BUILD_TESTS=ON`):
  about 160 ns per sample, i.e. **~0.8 % of one core at 48 kHz** (130x realtime) - about 1.3x faster than the
  previous double version and 1.5x faster than that version without the flags. The signal chain is a strict
  sample-by-sample dependency chain (feedback through the supply, 7 nonlinear stages in series), so it is
  limited by latency, not by throughput; more speed than this has to come from the host running several
  instances in parallel.

* Silence / very quiet input: the antiderivative antialiasing computes `(z1 - z0) / dx`. In single precision the
  rounding error of `z1 - z0` divided by a tiny `dx` became audible noise (up to -10 dBFS) when the input of a
  nonlinearity hovered around 0. Below a step of about 0.001 (growing with |x|) the output is now computed as the
  mean of the end values, which is accurate to better than -100 dB there. Regression test:
  `testSilenceAndQuietInput` in `tests/dsp_smoke_test.cpp` (output stays below -77 dBFS for inputs up to -100 dBFS).

## Notes on the port

* EEL2 `===` / `!==` (exact comparison) correspond to C++ `==` / `!=`.
* Only the parts of the JSFX libraries that this amp uses were ported (the GUI, MOD and DELAY libraries
  and unused filter types are not needed).
* After a tube or phase splitter change the output is muted for 100 ms to hide the switching transient,
  as in the JSFX. The JSFX uses a wall clock timer, the port counts samples (so offline rendering is
  deterministic). See `TwdDlx::kMuteSeconds`.
* The corner frequencies of the fixed output low passes are limited to 0.45 * sample rate (only matters
  for sample rates below about 18 kHz).
* Accuracy: compared with the original JSFX (run with `ysfx`, see `tools/jsfx_compare.cpp`) for both tubes, all
  three phase splitters, sample rates 44.1 - 192 kHz and several signals, the float port differs by
  -85 ... -110 dB in steady state (the worst case, -64 dB, includes the start-up transient of the slow supply
  filters, which decays within about 0.3 s). The previous double version matched below -165 dB.

## License

Add your license here. Note that JUCE itself is available under AGPLv3 or a commercial license.
