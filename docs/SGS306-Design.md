# SGS 306 Design — Uncertainty Source and Dual Filter

Build-ready design based on the Model 267e specification in the workspace guidelines (`Buchla Modulation Design Spec.md`, Model 267e section) plus owner decisions locked during co-design on 2026-12-11. Items labelled **clone decision** are deliberate choices where sources are silent; implement as written. The fluctuating random engine is reused unchanged from SGS 305 by design.

## 1. Identity and packaging

- Module spoken name: **SGS 306**. Description field subtitle: "Uncertainty Source and Dual Filter — fluctuating random voltages, four noise colours and two bandpass filters, in the Buchla 267e manner."
- Plugin slug: `SGS306`. Brand: Warrior Audio Labs. Test build file: `SGS306-mac-arm64.vcvplugin`.
- Package lives in `SGS Buchla-style Modules/SGS306/`. Monophonic per section; polyphonic cables use channel 1 only.

## 2. Panel

- Size: **28HP wide (420 px) × standard Rack height (380 px)**.
- Sections stacked in tab order: Noise (top), Random Channels 1–2, Filters 1–2 (bottom, side by side halves).
- Grid: full-width rows use columns x = 45, 120, 195, 270, 345. Filter halves use local columns x = 35, 105, 175 (Filter 2 adds 210).
  - Title y=16. Noise row y=48: Flat Noise Output x=70, High Pass Noise Output x=160, Low Pass Noise Output x=250, Musically Flat Pink Noise Output x=340 (clone addition, §7).
  - Random section title inline at y=84 (left). Channel 1 rows y=104 and y=132; Channel 2 rows y=160 and y=188. Row-major in tab order: Bandwidth, Bandwidth CV Input, Bandwidth CV Attenuverter, Fluctuating CV Output, Stored CV Output on row 1; Sample Pulse Input, External CV Input, Randomised External CV Output on row 2 (first three columns).
  - Filters title inline at y=214. Filter rows y = 240, 268, 296, 324 in each half, row-major in tab order: Centre Frequency, Centre CV Input, Centre CV Attenuverter, Bandwidth (Q), Bandwidth CV Input, Bandwidth CV Attenuverter, Modulation Index, Mod Input, Mod Depth CV Input, Audio Input, Audio Output (11 widgets in 12 slots).
- Screws: standard four corners. SVG (`res/SGS306.svg`, 420×380): title "SGS 306", subtitle "Uncertainty Source and Dual Filter", section labels (Noise, Random 1/2, Filter 1/2) and small control labels. All text inside panel; artwork secondary.
- Widget creation order is the §4 tab order, independent of coordinates. The implementer verifies with the static bounds check that rows at 28 px spacing do not overflow the panel.

## 3. Architecture summary

A shared white-noise source feeds four noise outputs, the two filters' normalled inputs, and (via the fluctuating engines) the random sections. Each random channel is an SGS 305 fluctuating source with a pulse-sampled stored copy and an external-CV randomisation path. Each filter is a resonant bandpass (constant-peak-gain biquad, no self-oscillation) whose centre, bandwidth, and amplitude can all be modulated simultaneously from one Mod Input.

## 4. Tab order (creation order, exact)

Noise: Flat Noise Output, High Pass Noise Output, Low Pass Noise Output, Musically Flat Pink Noise Output.
Random Ch1: Bandwidth, Bandwidth CV Input, Bandwidth CV Attenuverter, Fluctuating CV Output, Stored CV Output, Sample Pulse Input, External CV Input, Randomised External CV Output. Ch2 identical.
Filter 1: Centre Frequency, Centre CV Input, Centre CV Attenuverter, Bandwidth, Bandwidth CV Input, Bandwidth CV Attenuverter, Modulation Index, Mod Input, Mod Depth CV Input, Audio Input, Audio Output. Filter 2 identical.

Totals: **14 parameters, 16 inputs, 12 outputs** (42 tab stops).

## 5. Parameters (IDs are build contract)

Tab-order parameter IDs: Random 1 Bandwidth 0, Random 1 CV Attenuverter 1, Random 2 Bandwidth 2, Random 2 CV Attenuverter 3, Filter 1 Centre 4, Filter 1 Centre Attenuverter 5, Filter 1 Bandwidth (Q) 6, Filter 1 Bandwidth Attenuverter 7, Filter 1 Modulation Index 8, Filter 2 Centre 9, Filter 2 Centre Attenuverter 10, Filter 2 Bandwidth (Q) 11, Filter 2 Bandwidth Attenuverter 12, Filter 2 Modulation Index 13. `PARAMS_LEN = 14`.

| Parameter | Widget | Range | Default | Randomize |
|---|---|---|---|---|
| Random bandwidth (×2) | RoundBlackKnob log normalised→0.05–50 Hz | §7 effective display | 1 Hz (v≈0.434) | On |
| Random bandwidth CV attenuverter (×2) | RoundBlackKnob | −1…+1 | +1 | On |
| Filter centre frequency (×2) | RoundBlackKnob normalised 0–1 → 25 Hz–20 kHz log | §7 effective display | F1 500 Hz (v≈0.449), F2 2500 Hz (v≈0.689) | On |
| Filter centre CV attenuverter (×2) | RoundBlackKnob | −1…+1 | +1 | On |
| Filter bandwidth Q (×2) | RoundBlackKnob normalised 0–1 → Q 0.5–20 log | §7 effective display | Q2 (v≈0.376) | On |
| Filter bandwidth CV attenuverter (×2) | RoundBlackKnob | −1…+1 | +1 | On |
| Modulation index (×2) | RoundBlackKnob | 0…1 | 0 | On |

Names (exact pattern): "Random 1 bandwidth", "Random 1 bandwidth CV attenuverter", "Random 2 bandwidth", "Random 2 bandwidth CV attenuverter", "Filter 1 centre frequency", "Filter 1 centre CV attenuverter", "Filter 1 bandwidth", "Filter 1 bandwidth CV attenuverter", "Filter 1 modulation index", and Filter 2 equivalents.

## 6. Ports (IDs are build contract)

Inputs in tab order: Random 1 Bandwidth CV 0, Random 1 Sample Pulse 1, Random 1 External CV 2, Random 2 Bandwidth CV 3, Random 2 Sample Pulse 4, Random 2 External CV 5, Filter 1 Centre CV 6, Filter 1 Bandwidth CV 7, Filter 1 Mod Input 8, Filter 1 Mod Depth CV 9, Filter 1 Audio Input 10, Filter 2 Centre CV 11, Filter 2 Bandwidth CV 12, Filter 2 Mod Input 13, Filter 2 Mod Depth CV 14, Filter 2 Audio Input 15. `INPUTS_LEN = 16`.

Outputs in tab order: Flat Noise 0, High Pass Noise 1, Low Pass Noise 2, Musically Flat Pink Noise 3, Random 1 Fluctuating CV 4, Random 1 Stored CV 5, Random 1 Randomised External CV 6, Random 2 Fluctuating CV 7, Random 2 Stored CV 8, Random 2 Randomised External CV 9, Filter 1 Audio Output 10, Filter 2 Audio Output 11. `OUTPUTS_LEN = 12`.

Names (exact pattern): "Flat noise output", "High pass noise output", "Low pass noise output", "Musically flat pink noise output", "Random 1 fluctuating CV output", "Random 1 stored CV output", "Random 1 randomised external CV output", "Random 2 …" equivalents, "Filter 1 centre CV input", "Filter 1 bandwidth CV input", "Filter 1 mod input", "Filter 1 mod depth CV input", "Filter 1 audio input, normalled to Flat Noise", "Filter 1 audio output", and Filter 2 equivalents.

## 7. Noise and random engines (locked)

All voltages sanitised (`isfinite` → 0 if not). One `std::mt19937` per instance (§9), consumed in fixed order per sample: white noise draw, then fluctuating clocks (ch1, ch2), then pulse sections.

- **White source:** `w = u11 × 5` V per sample.
- **Flat Noise:** `w`.
- **Low Pass Noise:** one-pole lowpass at 1000 Hz applied to `w`; output scaled by the RMS-matching factor `sqrt((2−c)/c)` where `c = 1−exp(−2π·1000·dt)`, clamped ±10 V.
- **High Pass Noise:** complementary `(w − lpState)` with the same RMS-matching approach (scale by `1/sqrt(1 − c/(2−c))`), clamped ±10 V.
- **Musically Flat Pink Noise (clone addition, locked):** the SGS 305 seven-stage pink algorithm driven by the same white sample, scaled ×1.8, clamped ±10 V. Documented in the module description as a clone addition; the 267e hardware has three noise variants.
- **Fluctuating channels:** exactly the SGS 305 engine (§7 there): log bandwidth 0.05–50 Hz from normalised `clamp(knob + atten×clamp(cv/10,−1,1), 0, 1)`, effective-Hz display while CV patched, sampled target `u01×10` V on each internal clock tick, tracked one-pole lowpass at the effective rate, output 0–10 V, initial target/state 5 V.
- **Stored outputs:** on each Sample Pulse rising edge, copy that channel's current fluctuating output into its Stored CV Output (initial 5 V). This pulse-sampled behaviour is specific to SGS 306 and differs from SGS 305's Degree/Chaos/Skew stored engine.
- **Randomised External:** `clamp(externalInput + (fluctuating − 5), −10, 10)` per sample.

## 8. Bandpass filters (locked model)

Per filter, per sample:

- Effective centre normalised position: `clamp(centreKnob + centreAtten×clamp(centreCv/10,−1,1) + fmShift, 0, 1)`, where `fmShift = depth × m × (2 / log2(800))` (§8 Mod Input) and centre Hz = `25 × 800^pos`. Display speaks effective Hz while Centre CV is connected (snapshot; Mod Input FM excluded from display to avoid modulation-rate jitter).
- Effective Q normalised position likewise from Bandwidth knob + attenuator (+ CV), Q = `0.5 × 40^pos`, then Mod BW applied (§8), clamped 0.5–20. Display speaks effective Q while Bandwidth CV is connected.
- **Mod Input (locked combined model):** `depth = clamp(modIndexKnob + clamp(modDepthCv/10,−1,1), 0, 1)` (no attenuverter), `m = clamp(modIn/10, −1, 1)` sanitised (0 when unpatched). Simultaneously: centre log-position shifts by `depth × m × (2/log2(800))` (up to ±2 octaves at full depth); Q multiplies by `2^(depth × m × 2)`; output gain multiplies by `(1 − depth) + depth × (0.5 + 0.5m)`.
- **Filter core:** RBJ constant-peak-gain bandpass biquad (Direct Form II transposed, per-filter states). Centre clamped to 10 Hz…0.45×sampleRate for coefficient stability. No self-oscillation at any Q in range.
- **Normalled input (locked):** if the Audio Input is unconnected, the filter input is that sample's Flat Noise output; any connection replaces it completely. The port name states the normalled source (§6).

## 9. Generator Sync, defaults, reset, randomize (locked)

- Context menu check item **"Generator sync"** (label "Random generators"), default Off, toggled inside a `history::ModuleChange` action named "change generator sync" — identical semantics to SGS 305 §9, with fixed seed `306306` when On (reseed + clear random states on toggle-On, on load with sync restored, and on Reset).
- Defaults: random bandwidths 1 Hz, all attenuverters +100%, Filter 1 centre 500 Hz Q2, Filter 2 centre 2500 Hz Q2, Modulation Index 0 both, Generator Sync Off.
- `onReset`: Rack restores parameter defaults; module clears noise-filter and pink states, fluctuating targets/states to 5 V and phases to 0, stored outputs to 5 V, biquad states to 0, and all pulse edge histories. Generator Sync reseeds fixed when On (§9).
- Randomize: all parameters randomize (every control on this module is continuous); menu state untouched.
- JSON: only `"generatorSync"` boolean is stored (type-checked on load; true applies fixed seed + clear, false leaves the RNG running).

## 10. Factory presets (four, locked set)

Files in `presets/SGS306/*.vcvpreset`. Common: attenuverters +100%, Modulation Index 0, Generator Sync Off.

| Preset | Random bandwidths | Filter 1 centre/Q | Filter 2 centre/Q |
|---|---|---|---|
| Formant Noise | 1 Hz | 500 Hz / Q2 | 2500 Hz / Q2 |
| Vocal Sweep | 1 Hz | 600 Hz / Q8 | 1200 Hz / Q8 |
| Random Modulation | 0.2 Hz | 800 Hz / Q4 | 3200 Hz / Q4 |
| Bright Uncertainty | 20 Hz | 6000 Hz / Q1.5 | 10000 Hz / Q1.5 |

Normalised knob values are computed from the §5/§7 log mappings at build time. With nothing patched into either Audio Input, the normalled Flat Noise makes every preset audible immediately.

## 11. Package file structure and verification (build contract)

```
SGS306/
  Makefile
  plugin.json               (slug SGS306, name "SGS 306", brand Warrior Audio Labs, version 2.0.0, GPL-3.0-or-later)
  src/plugin.cpp
  src/SGS306.cpp            (module + widget per §§2–9)
  src/BandpassFilter.hpp    (Rack-free RBJ bandpass + coefficient helpers)
  res/SGS306.svg            (420×380 panel per §2)
  presets/SGS306/*.vcvpreset (four files per §10)
```

Per `docs/Build-Checklist.md`, plus SGS 306-specific tests:

1. Noise: RMS of Flat/Low Pass/High Pass/Pink outputs matched within ~3 dB; Low Pass energy concentrated below ~1 kHz, High Pass above, by Goertzel averaging.
2. Random channels reuse the SGS 305 harness expectations for fluctuating behaviour (§12 of SGS305 doc); Stored copies the fluctuating value on pulse edges exactly; Randomised External equals external + (fluctuating − 5) clamped.
3. Filters: sine sweep response peaks at the set centre (±5%) with −3 dB bandwidth ≈ centre/Q; no self-oscillation at Q20 with zero input over 1 s.
4. Mod Input: with depth 100% and a ±10 V square mod signal, centre shifts by the documented ±2-octave class, Q scales by 4×/÷4, and gain follows the AM law; depth 0 leaves all three untouched.
5. Normalled input: with Audio Input unconnected, filter output equals the output obtained by patching Flat Noise Output into it (same run, sample-aligned in harness logic).
6. Generator Sync deterministic sequences as SGS 305 test 6.
7. Static: 14 params / 16 inputs / 12 outputs once each in §4 order; no duplicates; widgets inside 420×380.
8. Compile clean + `-Wall -Wextra` syntax clean. Owner VoiceOver/ear test at build-cycle end.

## 12. Clone decisions and deviations summary

- Pink Musically Flat Noise output is a labelled clone addition (§7); hardware has three noise variants.
- Noise generation methods, filter ranges (25 Hz–20 kHz, Q 0.5–20), biquad type, and the combined Mod Input law are clone choices realising documented behaviour.
- Fluctuating engine, output ranges, and Generator Sync are reused from SGS 305 by owner decision; SGS 306 stored behaviour (pulse-sampled fluctuating) is the documented 267e behaviour and intentionally differs from SGS 305.
- No MIDI or preset-bus behaviour; Rack presets replace them.

## 13. Acceptance criteria

Complete when implemented exactly as above, Build Checklist Gates 1–8 pass (including §11 tests), the four presets load and fully determine the documented settings, packaging/installation is hash-verified on go-ahead, and the plain-English completion report is delivered with owner runtime testing pending at build-cycle end.
