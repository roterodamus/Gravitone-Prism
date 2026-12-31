<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Resource budget

[Earlier measurements and experiments](benchmarks/history.md) cover M0 through M8.9.25. Build logs linked under `build/` are local captures.

## Six-voice target

Use six sounding voices in Unsafe for release performance comparisons. Record effective notes and xruns separately. Take a lower-count reading only as context when a patch cannot sustain six notes. The public ceiling tops out at eight voices.

### Fixed output costs

Baseline on the B36014 FM-1 at 360 MHz, Full 44.1 kHz with 256-frame blocks. Values are 24 MHz timer ticks. Each isolated stage uses the Full FX and inline routing settings to expose its cost without Lite or the FX Pipeline. The ALSA capture device was unavailable on this first run. The later candidate comparisons opened it under the renamed USB card.

| Output path | Idle output ticks | Six-voice output ticks | Six-voice increase over dry | Six-voice total ticks |
| --- | ---: | ---: | ---: | ---: |
| Dry | 1,739 | 1,765 | 0 | 18,957 |
| Chorus | 13,617 | 13,989 | 12,224 | 31,872 |
| Phaser | 9,597 | 9,610 | 7,845 | 26,888 |
| Delay | 9,804 | 10,306 | 8,541 | 27,985 |
| Classic reverb | 11,280 | 11,596 | 9,831 | 29,332 |
| Compressor | 7,076 | 7,786 | 6,021 | 25,461 |
| F3 | 9,969 | 10,762 | 8,997 | 28,117 |
| Distortion | 10,380 | 10,871 | 9,106 | 28,021 |
| Full chain | 48,411 | 50,100 | 48,335 | 69,896 |

Dry output accounts for about 9% of the light fixture’s total. With the full chain, the output stage accounts for about 72%. Initial matched six-note Bank D captures measured D006 at 109,559 ticks, D007 at 79,913, D008 at 73,307 and D011 at 94,663, all with zero xruns. D009 varied between three and six notes. D010, D012 and D016 xrunned and backed off. D013 held one with its arp, and D014 and D015 settled at two. [Baseline log](../build/six-voice/base.log)

The six-note dry, dense PM and 42-send baselines all reported a 3/3 lane split. The old dense-PM worker bias requires at least 21 copies and is outside the public ceiling. The 16-frame oscillator tiles already live outside RAM code. Turning them off changes flash cost but does not free RAM code. The dense PM flash-placement candidate frees 1,524 B of RAM code at link time. Its sound and device timing are separate checks.

### Six-note candidate A/B

All times below are total block ticks at matched load unless identified as control or output ticks. The candidate runs used USB audio capture, Full FX and inline routing. The release’s Lite+Merge, Fast clip and Pipeline defaults select different paths in some cases.

| Candidate | Held-note result | Selection |
| --- | --- | --- |
| Shared modulation contributions | Six notes through the 42-send fixture, 48,073 → 47,198 total and 5,938 → 5,242 control ticks, zero xruns. Host PCM matched. | Enable. |
| ADAA state reuse | Six notes with Hard distortion, 28,616 → 28,584 total and 10,991 → 10,752 output ticks, zero xruns. | Keep diagnostic. The total difference was 32 ticks, and this trial used Reference clip. |
| Post-fade continuation | Both builds held six through the model edits with zero xruns. Patch edits reset the counters, so the sampled intervals did not give comparable transition ticks. | Keep the existing Safe-only selection. |
| Reverb frame groups | Six notes, Classic 38,681 → 39,422, Plate 52,693 → 52,439, Hall 46,562 → 45,682, zero xruns. | Keep diagnostic. Costs varied by model. |
| FX overlap | Six notes, Plate 51,772 → 43,216 and Hall 46,553 → 38,470, zero xruns. With F3 and distortion, Plate 63,852 → 64,338 and Hall 57,706 → 61,430. The no-front overlap host render differed by one 16-bit PCM count. | Keep diagnostic under the exact-audio requirement. |
| Forced alternating split | Six notes, dry 19,440 → 18,878, dense PM 28,827 → 28,749, and 42 sends 47,926 → 48,096, zero xruns. The reference already split 3/3 on all three. | Keep the existing scheduler. |
| Mixed feedback fallback | Six notes on the sparse mixed-send fixture, 91,114 → 89,258 held and 94,251 → 81,058 during replacement. Zero xruns and PCM matched. | Enable. Dense all-sine mixed PM/XMOD already uses another kernel. |
| Diode/Biquad stereo specialization | Six notes, 60,919 → 48,097 held and 61,414 → 49,180 during replacement. Zero xruns and PCM matched. D016 settled at two with one xrun on each build at a request of six. | Enable. |
| Oscillator tiles off | Six notes on triple Supersaw, 101,558 → 113,458 with zero xruns. RAM code stayed at 32,760 B. | Keep tiles. |
| Dense PM in flash | RAM code 32,760 → 31,236 B. Dry dense PM fell from 29,057 to 28,484 ticks, while Hall rose from 46,312 to 47,599. Plate and Hall replacements also took longer. Zero xruns and host PCM matched. | Keep the RAM placement. |

[Candidate log](../build/six-voice/ab.log) · [Fallback and RAM placement log](../build/six-voice/extra.log) · [Mixed baseline](../build/six-voice/mixed-light-ref.log) · [Host audio comparisons](../build/six-voice/host-ab.log)

### M8.9.26 release verification

Build 66A46C96 uses 533,468 B of app flash and 466,132 B of packed SRAM. RAM code remains 32,760 B, with 9,004 B free including the reserve. With the shipped Lite+Merge, Fast clip and Pipeline defaults, the installed release held and replaced six notes on the dry, 42-send, D006, D007, D008 and D011 fixtures. All twelve runs had zero xruns and zero worker failures. Held block ticks were 18,567 dry, 46,190 for 42 sends, 106,049 on D006, 80,391 on D007, 73,535 on D008 and 97,682 on D011. The release readback verified B005, the fresh Device defaults, the saved settings file and all four banks. [Installed release log](../build/six-voice/release.log)

## M8.9.27 Slim model set

The build uses 512,924 B of app flash and 459,568 B of packed SRAM, down by 20,544 B and 6,564 B from M8.9.26. The Classic-only ring pool is 3,584 B smaller. RAM code remains 32,760 B, with 15,568 B of packed SRAM free including the reserve. Six-note host renders matched M8.9.26 bit for bit for Classic and for legacy Square translated to fixed-width Pulse. The memory savings come from the firmware build. Six-voice CPU savings remain unmeasured on the device.

## M8.9.30 Chord strum

Build E76D0110 uses 513,308 B of app flash and 459,584 B of packed SRAM. Total RAM code is 32,760 B, with 15,552 B of SRAM free including the reserve. Strum schedules note events in the panel input loop and adds no oscillator, filter or FX work per sample. Device timing and xruns remain unmeasured.

## Release voice storage at the eight-voice ceiling

Device build 9694C74D compared with 54CDBA3E, including USB unity gain and patch bend ranges in both. Sizes are linked bytes.

| Region | Before | After |
| --- | ---: | ---: |
| App flash | 513,692 | 515,068 |
| RAM code | 32,760 | 32,760 |
| Data and BSS | 155,076 | 104,964 |
| Pool | 271,756 | 271,756 |
| Total SRAM used | 459,600 | 409,488 |
| Free above the 8,192-byte reserve | 7,344 | 57,456 |

Of the 50,112 bytes recovered, prepared voice parameters account for 21,600, synth state for 15,552, worker snapshots for 4,800, per-voice LFOs for 4,032, cached modulation targets for 2,016, and extra envelopes for 1,728. Smaller arrays and alignment account for the remaining 384 bytes.

Twenty host USB audio captures matched the 32-slot reference byte for byte. Each combination of six or eight requested voices and Safe or Unsafe exercised dry playing, unison, String with Comb, forced worker replay, and velocity modulation, including held sustain, replacement and release. The host simulator recalled all 47 factory patches with matching stored values and default bend endpoints. Device timing and xruns are unmeasured for this build.

### ARP rhythm presets and patch octave

The device build uses 515,468 B of app flash and 409,512 B of SRAM, including 32,760 B of RAM code, 104,980 B of data and BSS, and 271,764 B of pool. The rhythm presets use the existing ARP step scheduler. The octave offset is folded into the existing tuning coefficient during control preparation and adds no per-sample operations.

### ALGORITHM assignments and favorites

The device build uses 516,988 B of app flash and 409,644 B of SRAM, including 32,760 B of RAM code, 105,108 B of data and BSS, and 271,768 B of pool. Favorites and the popup run in the panel loop. Mod Wheel reuses the existing CC1 source, and the wider octave range uses the existing tuning coefficient.

## Five-model OSC1 audition

Build 7202FE3C links 526,940 B of app flash and 409,644 B of SRAM, including 32,760 B of RAM code and 271,768 B of pool. SRAM free is 65,492 B, including the 8,192 B reserve.

At one sounding voice with the same driven ladder, envelope and output limiter, native median times were 89.6 ns/frame for FM 2OP, 71.1 for Rect Sine, 70.6 for Octave Color, 72.4 for Chip Steps, 74.2 for Skew Tri and 72.8 for CZ Bend. These are whole-voice host measurements. The five-pitch FFT checks passed at 44.1 and 22.05 kHz. Rect Sine tapers to sine at high normalized pitch to suppress folded harmonics at half rate. The six-note FM-1 comparison is pending.

### Six-note FM-1 comparison

Three repetitions per model and routing at Full 44.1 kHz with USB audio active. The fixture used OSC1, one Moog filter, six notes and Unsafe mode. Incoming XMOD used OSC2 sine at amount 35, with its mixer level at zero. Replacement moved the held notes up an octave. The Shape test stepped P1 and P2 through three settings while all notes sounded. Values below are medians in 24 MHz ticks per audio block.

| Model | Held | Replacement | Shape steps | XMOD held | XMOD replacement | XMOD shape steps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| FM 2OP | 66,948 | 67,538 | 66,600 | 91,877 | 93,678 | 91,854 |
| Rectified Sine | 59,562 | 61,990 | 59,776 | 89,529 | 89,777 | 89,415 |
| Octave Color | 63,352 | 63,119 | 63,072 | 92,830 | 92,975 | 92,888 |
| Chip Steps | 64,346 | 64,862 | 64,756 | 94,411 | 94,640 | 94,461 |
| Skew Triangle | 64,883 | 65,682 | 65,602 | 95,680 | 95,267 | 95,256 |
| CZ Bend | 64,667 | 64,334 | 64,368 | 93,923 | 93,907 | 93,812 |

All 36 runs held six notes at each checkpoint with zero xruns and zero worker failures. All five models cost less than FM 2OP without XMOD. Rectified Sine was the only model with lower ticks in all three incoming-XMOD comparisons. The runner restored all live parameters and verified the four stored banks and saved settings byte for byte. [Device log](../build/osc1-audition/hardware.log)

### Feedback Sine, Pulse Divider and Grain Swarm

Audition build 7EEDE4E6 uses 536,236 B of flash, 409,644 B of packed SRAM and 32,760 B of RAM code. The pulse tables are generated in flash. Grain phase and window position fit in the existing model-state union, with per-lane seeds packed into an existing phase word. No additional device SRAM or pool allocation is required.

The native single-voice fixture measured 91.0 ns/frame for FM 2OP, 77.0 for Feedback Sine, 75.4 for Pulse Divider and 85.3 for Grain Swarm at the fixture's control settings. These are host timings. Six-note measurements with incoming XMOD and the worst-case Grain Swarm voice limit are pending on the FM-1.

The FM-1 comparison below uses Full 44.1 kHz, six sounding notes, USB audio, Unsafe mode and one Moog filter. Incoming XMOD used OSC2 sine at amount 35 with zero mixer level. Values are median 24 MHz ticks per audio block across three runs per model and routing. All 18 comparison runs retained six notes at each checkpoint with zero xruns and zero worker failures.

| Model | Held | Replacement | Shape steps | XMOD held | XMOD replacement | XMOD shape steps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| FM 2OP | 67,231 | 67,494 | 67,255 | 91,301 | 91,385 | 91,362 |
| Feedback Sine | 66,364 | 66,800 | 66,549 | 95,358 | 96,331 | 96,003 |
| Pulse Divider | 68,227 | 68,574 | 68,151 | 96,641 | 96,933 | 97,012 |

Grain Swarm at maximum Density, Spread and Mix passed eight dry voices and four voices with incoming XMOD, including replacements and held model edits, in three runs each. With XMOD, six notes held and replaced in the initial sweep, then dropped to five after switching away and back. The eight-note XMOD request produced one xrun. Both sessions restored live parameters and verified the four stored banks and saved settings byte for byte. [Initial device log](../build/osc1-audition/extension-hardware.log) · [Repeated Grain Swarm boundary](../build/osc1-audition/extension-repeat.log)


## Exact-audio cleanup and output pass

Cleaned out the rejected bandwidth-rate, quiet-release, slow-control and dense-PM register trials. The installed build 1727D2A5 uses 536,268 B of flash, 409,644 B of SRAM and 32,760 B of RAM code. The final output path shares stereo chorus and delay tap indices. When queued FX has settled Moog F3, distortion and a time effect, it uses the existing stereo split on the queued block at the original output time. A separate single-send XMOD trial offered no repeatable whole-block gain worth keeping.

Three hardware repetitions per fixture at 44.1 kHz, Unsafe, with USB audio and Pipeline enabled. Dry and Pulse Divider with XMOD use six sounding voices. The three Bank D fixtures use two. Times are median 24 MHz ticks per audio block.

| Fixture | Held | Replacement | Attack peak | Held change |
| --- | ---: | ---: | ---: | ---: |
| dry | 19,107 → 19,172 | 20,017 → 19,233 | 25,978 → 25,540 | +0.3% |
| D120 | 92,710 → 85,334 | 94,849 → 87,932 | 101,515 → 93,869 | -8.0% |
| D123 | 99,835 → 92,177 | 101,409 → 94,639 | 107,376 → 100,793 | -7.7% |
| D127 | 95,639 → 88,890 | 96,621 → 89,932 | 104,052 → 97,205 | -7.1% |
| divider-xmod | 96,729 → 97,133 | 97,439 → 97,163 | 103,918 → 103,931 | +0.4% |

All 15 matched-load final runs kept the requested notes with zero xruns and zero worker failures. The third-note attempts returned to two sounding notes on all three heavy patches. Those overload attempts registered 5 xruns and zero worker failures. The final build remains installed. Live parameters were restored and all stored files were verified byte for byte.

Host PCM matched in 32 captures per build across both engine rates and FX CPU2 modes, including heavy Bank D, 42 sends, Grain Swarm and Full FX. The forced right-channel output replay also matched its reference PCM. [Baseline log](../build/exact-pass/device-baseline-matched.log) · [Final matched-load log](../build/exact-pass/final/device-compare.log) · [Capacity log](../build/exact-pass/final/capacity.log)

## Factory Bank A and Feedback Sine XMOD

Build B71C850B uses 536,620 B of flash, 409,644 B of SRAM and 32,760 B of RAM code. The baseline and screening candidate each ran 63 trials covering all eight audition models, FM 2OP, the two new-model Bank A presets and D127. The initial Pulse Divider changes improved incoming XMOD but increased dry held ticks by 6.2–6.6%, so they were dropped. The Grain Swarm coefficient cache raised RAM code to 32,792 B in the trial link and was dropped.

The Feedback Sine-only build uses the same phase evaluation, sample feedback and DC tracking without retuning and restoring the generic oscillator frame on each settled XMOD sample. At Full 44.1 kHz with USB audio and Unsafe mode, all 21 final trials retained their requested load with zero xruns and zero worker failures. Values are median 24 MHz ticks per audio block across three repetitions.

| Fixture | Notes | Held | Replacement | Attack peak |
| --- | ---: | ---: | ---: | ---: |
| Feedback Sine, XMOD 35 | 6 | 96,197 → 85,227 | 95,756 → 85,011 | 102,856 → 91,852 |
| A049 Ye Prince`s Land | 4 | 77,723 → 69,190 | 80,862 → 72,624 | 85,107 → 76,565 |
| Feedback Sine, dry | 6 | 66,196 → 66,268 | 66,766 → 66,098 | 73,289 → 72,858 |
| Pulse Divider, dry | 6 | 68,248 → 68,027 | 69,960 → 67,887 | 75,595 → 74,807 |
| Pulse Divider, XMOD 35 | 6 | 97,529 → 97,143 | 97,650 → 96,872 | 103,889 → 104,092 |
| A050 Bot Leg | 4 | 94,130 → 93,936 | 93,731 → 93,879 | 97,891 → 97,710 |
| D127 Prism Matrix | 2 | 88,109 → 89,590 | 89,758 → 90,218 | 97,585 → 98,590 |

Thirty focused dry and modulated host PCM comparisons matched the reference, including all eight added OSC1 models and both factory patches. The isolated forced worker replay passed. Device settings and stored banks were verified after the comparison. [Baseline log](../build/osc1-final/baseline.log) · [Final candidate log](../build/osc1-final/feedback.log)

## Six-copy heavy oscillator trials

The Full 44.1 kHz fixtures use three identical oscillator models at level 45 and P1/P2 at 58/72, one Moog filter with cutoff 83, resonance 75 and drive 25, and dry stereo output. Six single notes and two notes at 3× unison both occupy six voice slots. The 3× case uses detune 18, spread 60 and unison phase 100.

Callgrind on the native reference attributes the following exclusive x86 instructions per copy per sample. The dispatch row includes residual render-loop and mixing bookkeeping. Math helpers include inlined denormal, absolute-value, and square-root operations.

| Per-copy stage | FM 2OP | Formant | String |
| --- | ---: | ---: | ---: |
| Oscillator DSP | 339 | 521 | 186 |
| Voice filter | 137 | 118 | 139 |
| Dispatch and bookkeeping | 103 | 40 | 131 |
| Math helpers | 111 | 48 | 98 |
| Amp, pan and stereo accumulation | 34 | 28 | 26 |

The dry output pass took about 51 instructions per stereo frame, shared across all six copies. Native instruction counts rank work on the host. The FM-1 uses different instructions and schedules the two voice lanes concurrently.

Seven simulator runs per fixture put the combined trial at the following median 24 MHz host timer ticks per 256-frame block. Inline dry output took 28–29 ticks per block. The simulator held the requested load in each row.

| Triple model | Six single notes, baseline → trial | Two notes at 3×, baseline → trial |
| --- | ---: | ---: |
| FM 2OP | 4,987 → 4,328 | 5,074 → 4,431 |
| Formant | 4,422 → 4,147 | 4,472 → 4,168 |
| String | 3,599 → 3,533 | 3,624 → 3,552 |

The isolated FM 2OP, float Formant table, triple String, and detune/pan trials matched the reference USB PCM. The combined trial matched through held notes, P1, pitch and model edits, phase modulation, replacement and release at both rates. Forced String worker replay also matched. The simulator does not model hardware xruns. [Profile logs](../build/heavy-unison)

The app-only baseline and combined trial link at 533,772 B and 537,612 B of app flash. RAM code is 32,760 B on the baseline and 32,792 B on the trial. Packed SRAM is 409,708 B and 411,788 B respectively, with 8,192 B reserved in both. The candidate is a diagnostic package pending the matched six-copy hardware gate.

### Brief FM-1 comparison

One USB run per row on the B36014 device with Inline output, Full 44.1 kHz, Unsafe and USB audio open. The numbers are elapsed 24 MHz ticks per 256-frame block from the held and replacement diagnostic reports. Both builds had zero new xruns and zero worker failures.

| Triple model | Requested notes × copies | Held ticks, baseline → trial | Replacement ticks, baseline → trial | Replacement active copies |
| --- | ---: | ---: | ---: | ---: |
| FM 2OP | 6 × 1 | 85,570 → 65,579 | 99,228 → 65,266 | 6 → 6 |
| FM 2OP | 2 × 3 | 112,657 → 65,659 | 112,343 → 65,626 | 5 → 6 |
| Formant | 6 × 1 | 86,068 → 77,230 | 85,957 → 79,892 | 6 → 6 |
| Formant | 2 × 3 | 85,565 → 83,745 | 86,576 → 83,472 | 6 → 6 |
| String | 6 × 1 | 57,352 → 56,789 | 63,587 → 62,687 | 6 → 6 |
| String | 2 × 3 | 57,405 → 57,369 | 65,112 → 64,845 | 6 → 6 |

The FM 2OP 3× replacement timing compares different loads. Its held window matched six copies and consumed about 81% → 47% of the block deadline. Inline dry output occupied 1,810–2,138 ticks across the held and replacement windows. Panel CPU remains for the owner checklist. The one-pass Inline results are preliminary. [Baseline log](../build/heavy-unison/baseline-hardware.log) · [Trial log](../build/heavy-unison/combined-hardware.log)

The native 24-bit output capture and final String ring samples matched byte for byte at both engine rates through pitch changes, model fades, replacement and release. The host suite and the packaged candidate's emulator, installer and Patch Manager checks passed.

To reproduce the diagnostic package, append `-DPRISM_TRIAL_TRIPLE_FM=1`, `-DPRISM_TRIAL_FORMANT_FLOAT=1`, `-DPRISM_TRIAL_TRIPLE_STRING=1`, `-DPRISM_TRIAL_DETUNE=1` and `-DPRISM_TRIAL_LOCAL_PAN=1` to `o2_cflags` in a separate firmware build directory. Use `host/benchmarks/profile_heavy.py BASELINE_HOST CANDIDATE_HOST` with `PYTHONPATH=host:third_party/fm1-base/tools` for the host comparison.

After the smoke test, the baseline app was reinstalled. Readback verified the original selected slot A032, all 527 live parameters, the four stored banks, and the settings file.

## M8 oscillator tiles, cutoff ramps and 2× trials

Each trial used six active voices at Full 44.1 kHz, with reference and candidate rendered independently in 256-frame blocks. Values are median x86 TSC cycles per sample from three paired runs. The voice column divides the six-voice lane time by six. The output column includes the global output path once. Run `PYTHONPATH=host:third_party/fm1-base/tools python3 host/benchmarks/profile_m8_trials.py` to reproduce.

| Isolated change | Voice cycles/copy/sample, before → after | Output cycles/sample, before → after | Total cycles/sample, before → after |
| --- | ---: | ---: | ---: |
| 32-frame oscillator-major Formant tile | 402.52 → 397.35 | 15.65 → 15.58 | 2,430.63 → 2,399.68 |
| 16-sample envelope cutoff coefficient ramp | 235.21 → 270.54 | 14.99 → 15.04 | 1,426.21 → 1,638.30 |
| Feed-forward sine phase FM at 2× | 177.07 → 296.32 | 14.99 → 15.13 | 1,077.42 → 1,793.20 |
| Hard clip at 2× | 224.42 → 223.46 | 78.32 → 80.40 | 1,424.84 → 1,420.60 |

The tile matched the 24-bit reference exactly. The envelope ramp measured −33.3 dBFS peak and −62.1 dBFS RMS residual, above the −80/−90 dBFS default gate. The Hard clip's global stage cost two additional host cycles per sample. Its total difference was smaller than the variation between runs.

The three coherent spectral frequencies were approximately 1.86, 2.77 and 3.87 kHz. Energy outside harmonic bins is relative to total non-DC energy and includes folded energy. Phase FM improved by 1.94, 7.97 and 16.65 dB. Hard clip improved by 3.14, 3.37 and 2.47 dB. Each prototype missed the 3 dB improvement at one pitch. The measurements qualify neither as a public option. Phase FM also incurred the cost of leaving the existing fused renderer. [Host measurements](../build/m8-backlog/host-final.txt)

### FM-1 dry ramp and tile diagnostic

On the B36014 FM-1, USB audio open and Pipeline selected, INIT peaked at 24,632 ticks at seven notes, 26,767 at eight, and 32,695 during the eight-note burst. The dry three-oscillator fixture peaked at 74,538, 75,271 and 81,119 respectively. Every checkpoint held all requested notes with zero new xruns and zero worker failures.

Both historical M5 incidents missed the 139,320-tick DMA deadline on their seven-voice block. The guard could reduce the following load only after that block rendered. The historical records contain aggregate peaks and no stage trace, so they cannot assign the spike to cold voice/filter state or the worker hand-off. Current dry stress passes on both paths at eight, so there is no evidence for a new cap or initialization change here. The host regression injects the recorded late-block timings and checks the ensuing backoff. The USB regression reads the actual platform xrun counter and fails on a miss or on a voice-count drop.

The same-image tile A/B used six sounding Formant notes at 44.1 kHz with Inline output and USB capture. Pairs below are 16 → 32-frame tile total ticks per block. All six windows had zero new xruns and zero worker failures.

| Pair | Total ticks |
| --- | ---: |
| 1 | 80,974 → 73,496 |
| 2 | 88,637 → 70,179 |
| 3 | 80,573 → 81,237 |

The third pair regressed, so the 16-frame renderer remains selected. The diagnostic image used 533,996 B app flash, 32,728 B RAM code, and 409,680 B packed SRAM. [Device tile log](../build/m8-backlog/tile-device.log)

## Patch sculpting and lower-zone MPE

Sculpting keeps its endpoint and candidate buffers in static RAM and prepares candidate costs in the panel loop. It adds no sample-loop work. The native firmware and offline sculpt module share the same parameter arithmetic, synth preparation, and FX cost model. That estimate reserves modulation headroom and checks both lane budgets. Actual FM-1 deadline admission remains with the existing block guard.

MPE keeps bounded member state by MIDI input source and computes member tuning before each render block. Note expression matrix work uses the existing per-voice control cadence. The host checks exercise isolated bend, pressure, and slide on two concurrent voices. FM-1 load and listening checks remain pending.

Build A/B verification for the final feature image used 544,796 B of app flash and 416,788 B of packed SRAM, including 32,728 B of RAM code and 271,776 B of pool. The linker reports 58,348 B free including the 8,192 B reserve. The sculpt module matched the native result on 24 seeded Randomize, Mutate, and Morph vectors. The MPE-off comparison also matched the earlier USB PCM for heavy held notes, edits, replacement, release, and String worker replay.

## Control interpolation and repository cleanup

The device build before and after the split used 545,324 image bytes, 32,728 RAM code bytes, 112,340 data/BSS bytes and 271,776 pool bytes. SRAM free was 58,284 bytes. The six-note M8 envelope fixture matched byte for byte, as did 19 host WAV checksums. Live slider coalescing runs entirely in the browser.

Run `python3 host/benchmarks/control_steps.py` on x86 Linux. The host-only PRISM_CONTROL_STEPS trial compares one update per 256 frames with four linearly interpolated targets. Six held saw notes use a triangular sweep at the destination, simulating macro and independent member pressure mappings after routing. This excludes MIDI transport and matrix processing. Values are median TSC ticks per stereo frame over three runs. Voice work includes parameter preparation.

| Destination | Voice 1 → 4 | Output 1 → 4 | Boundary RMS 1 → 4 |
| --- | ---: | ---: | ---: |
| Cutoff | 938.04 → 978.23 | 15.19 → 15.25 | 0.005474 → 0.005469 |
| Macro to level | 648.10 → 676.91 | 15.47 → 15.26 | 0.002516 → 0.002515 |
| Member pressure to level | 655.23 → 736.55 | 15.19 → 15.14 | 0.002416 → 0.002414 |

Boundary RMS measures left-channel adjacent sample differences every 64 frames relative to full scale. It includes the waveform itself and cannot establish audibility. Cutoff peak difference rose from 0.066794 to 0.067766. Keep the existing renderer. No FM-1 timing or listening measurements were made for this trial.

## OCT bend and panic

Device image 546,492 bytes (+1,168), data/BSS 112,372 (+32), pool 271,776 unchanged, free SRAM 58,252. With bend off, all 19 reference WAV checksums matched.

Six held INIT panel keys (3, 5, 7, 9, 11, 13), median of five one-second simulator profile windows in host timer ticks per block. Glide measured the rising half of a two-second OCT+ bend.

| Rate | Total off / Glide | Output off / Glide |
| --- | ---: | ---: |
| 44.1 kHz | 964 / 966 | 2 / 1 |
| 22.05 kHz | 520 / 519 | 47 / 47 |

The differences fall within run variation. Hardware headroom remains unmeasured. Pitch updates once per DAC block (about 5.8 ms), so Instant takes one block. The simulator checks endpoints at both rates with 25 ms allowance for panel polling and block timing, plus partial travel for ramps of 100 ms and longer.

### Shared MIDI wheel revision

Device image 546,396 bytes (96 fewer), SRAM unchanged at 58,252 bytes free. Repeating the six-key test above gave median total simulator ticks per block of 919 off and 871 rising at full rate, 490 and 480 at half rate. Output medians were 1 and 1, then 47 and 44. These host timings do not establish device performance. All 19 reference WAV checksums matched with OCT bend disabled.

## Full FX and shared reverb candidate

Build 021F0AC8 uses 549,540 B flash, 32,752 B RAM code, 112,468 B data/BSS and 275,376 B pool. Free SRAM is 54,540 B including the 8,192 B reserve. The 9,728 B reverb overlay contains four 448-sample float lines, 1,024 pre-delay samples and two 128-sample diffusers in signed 16-bit storage.

Host block timings below are median ns/frame over three runs of 8,000 blocks of 256 frames, GCC -O2 with contraction disabled, identical ramp input, Full settings and six phaser stages. The five effects exclude voices, F3, distortion and final output. The old model comparison uses the diagnostic build of 03c4039.

| Model | Previous isolated | New isolated | Previous five effects | New five effects |
|---|---:|---:|---:|---:|
| Classic reference | 19.94 | 19.86 | 100.59 | 95.11 |
| Plate | 60.58 | 20.55 | 144.49 | 95.74 |
| Hall | 49.11 | 20.66 | 132.22 | 95.83 |
| Room | 33.86 | 20.40 | 115.48 | 95.87 |

The separate production Classic baseline measured 101.48 ns/frame for five effects. Hall improved that by about 5.6%. Isolated block Hall costs slightly more than production Classic (20.12 ns/frame). The scalar M5 probe including its fixture measured Classic 108.9, Plate 93.7, Hall 92.9 and Room 94.7 host TSC/frame. Neither measurement predicts FM-1 ticks.

Run `python3 tools/render_reverb.py` for raw and RMS-matched comparisons in build/audition. At 65% size and 68% decay, the impulse energy slope from −5 to −25 dB extrapolated to 0.34 s Classic, 3.36 s Hall, 3.39 s Plate and 1.14 s Room. Stereo correlations were 0.13, 0.34, 0.37 and 0.25 respectively. The fraction above one standard deviation at 100–200 ms went from 18% to 30–31%. Narrow spectral peaks remain, so check sustained notes by ear.

Device promotion pending. Compare six sounding notes with zero xruns and lower matched ticks. Targets are 37,575 output ticks for the full chain and 9,831 incremental ticks per reverb.

## Full FX on the B36014 FM-1, 2026-12-27

Compared 03c4039 (FAEB2CAB) and 8a67e0a (021F0AC8 package) on one FM-1 with USB audio open, six held notes 53–58, 44.1 kHz, Full oscillator and FX, Reference clip, Unsafe, ceiling eight and patch polyphony six. The three-second held intervals used the same fixture, 45% effect mixes and the legacy Classic or current default Hall. Each row held six notes with zero xruns and zero worker failures.

| Routing and load | Previous total ticks | Current total ticks | Previous output ticks | Current output ticks |
|---|---:|---:|---:|---:|
| Inline dry | 19,784 | 19,643 | 1,786 | 1,921 |
| Inline reverb | 30,022 | 30,191 | 11,098 | 11,249 |
| Inline full chain | 69,865 | 68,586 | 48,951 | 47,965 |
| Pipeline dry | 19,912 | 19,642 | — | — |
| Pipeline reverb | 29,569 | 29,373 | — | — |
| Pipeline full chain | 76,081 | 73,949 | — | — |

Pipeline accounts for previous-block work outside the output counter. Compare totals. The full chain improved 1.8% inline and 2.8% pipelined in these runs. Inline output improved 2.0%, short of the 25% goal. Dry-subtracted Hall cost 9,328 output ticks versus 9,312 for Classic, effectively level. The isolated inline total rose 169 ticks. These small differences warrant repeated measurements before changing scheduling or guard defaults.

Short inline sweeps measured incremental Plate 9,199, Hall 9,365 and Room 9,182 ticks, all below 9,831. Each full chain held six with zero xruns inline and in Pipeline, including Pipeline note replacement. Local raw logs are under `build/space-test/`.

Live edits to all seven tone and timing controls with dense six-send PM and the full chain held six notes on each model with no xruns. Edits reset the averaging window, so these checks establish continuity only. Six-second stereo USB captures of the same saw chord at 45% mix and 68% decay peaked at 0.304 Plate, 0.278 Hall and 0.378 Room. At 2–2.5 seconds from capture start, RMS levels were −49, −49 and −78 dBFS respectively. Subjective listening remains open.

The connected Bank D was empty. Applied archived D006–D016 values live without writing slots. These predate oscillator reindexing. Out-of-range oscillator values in D010, D011, D014, D015 and D016 were clamped to current maxima, so these are stress fixtures only. D010, D011, D012 and D016 each had one Unsafe xrun and settled at 4/4/4/2 voices. Safe reruns held 1/2/1/1 with zero xruns. These were candidate-only tests and cannot establish a regression.

## Spring and Space

Build 9E8003E2 uses 549,924 B flash (+384 B), unchanged SRAM and the same 9,728 B reverb overlay. In the host M5 scalar probe Hall measured 29.3 ns/frame (96.5 TSC), Spring 31.3 (103.0) and Space 29.2 (96.2). FM-1 ticks and xruns remain unmeasured for these additions.

At 65% size and 68% decay, the impulse slope from −5 to −25 dB extrapolated to 1.93 s for Spring and 5.88 s for Space. Plate, Hall and Room matched the previous PCM exactly on chord, drum, pad and pluck renders. All five passed the ten-second modulation stress and serial/block comparison.

## Extended tails

Build FE921A8B uses 550,708 B flash (+784 B), 420,596 B SRAM (unchanged) and the existing 9,728 B reverb overlay. At Size 100%, Damp 55%, Diffusion 100%, Mod 65%, wet only, the following host estimates extrapolate the −5 to −25 dB slope of the backward-integrated stereo impulse energy. They describe decay, not a hard cutoff. The M5 scalar timing column uses its own standard fixture at maximum Decay.

| Model | Previous max seconds | New max seconds | Host ns/frame | Host TSC/frame |
|---|---:|---:|---:|---:|
| Plate | 7.02 | 13.79 | 29.7 | 97.8 |
| Hall | 7.01 | 17.17 | 29.2 | 96.1 |
| Room | 2.11 | 4.62 | 29.1 | 95.8 |
| Spring | 3.79 | 7.24 | 32.0 | 105.5 |
| Space | 12.87 | 30.05 | 34.8 | 114.4 |

Space measured 29.8 ns/frame at default Decay. Above 70% its second moving tap and stereo processing add work. No device timing yet. At 70% all five 45-second impulse renders matched 483d667 exactly. The 68% chord, pad, drum and pluck samples also matched. The extended renders in build/audition/extended peaked below 0.70 full scale. Narrow late resonances remain possible, especially with very low modulation.

## Optional CPU clock

Build A5BBA697 uses 551,636 B flash and 420,596 B SRAM with 54,540 B free. The Device choice adds no audio-loop work. All previous FM-1 performance measurements use 360 MHz. The simulator tests the saved request and always reports stock operation. No 396 MHz speedup or hardware stability has been verified.

## Full Pipeline with the 66-preset Bank A

Build 44CBB192 on the B36014 FM-1 at 360 MHz uses 552,804 of 581,564 bytes of flash and 423,816 of 475,136 bytes of packed SRAM. This includes 32,752 bytes of RAM code, 112,740 bytes of data and BSS, and 278,324 bytes of pool. There are 51,320 bytes free including the 8,192-byte reserve. A partial stereo bus for worker replay costs 2,048 bytes. Shared modulation coefficients cost 900 pool bytes.

The [complete measurements](benchmarks/full-fx-66.md) compare Full FX against Full FX. The six-voice Pipeline median fell from 73,598 to 59,934 ticks for the default full chain (18.6%), from 73,943 to 60,060 for Hall (18.8%), and from 72,450 to 59,916 for Space (17.3%). Dry fell from 20,202 to 19,495 (3.5%). At 15 CPU cycles per timer tick and 256 frames per block, the new dry and default chain totals correspond to 1,142 and 3,512 elapsed cycles per stereo frame. Their difference includes scheduling overlap. Inline measurements in the table isolate the effects from that overlap. The eight-voice controls and note replacements had zero xruns and worker failures.

Of 33 presets sustaining six notes and six voice copies with zero xruns on both builds, 29 took fewer ticks. The median reduction was 4.2%. A022, A024, A035 and A054 were slower by 0.1–1.3%. Eight slots had an xrun in the final Unsafe sweep, including a new one on A044. The six-note test overrides Poly and includes mono, unison and arpeggiated patches. Keep the existing guard weights and voice limits.

An earlier candidate (27035B82) reset during A005. The retained PC was in the platform timer interrupt. The root cause is unconfirmed. Single-core fallback readings were discarded. Separating modulation scratch storage reduced the compiled main render frame from 4,576 to 1,620 bytes. The next two dual-core bank sweeps completed without a repeat. The final firmware matched the original Full Pipeline PCM for all 66 presets at five simulated worker timings using a deterministic host clock. Wall-clock runs showed occasional nonrepeatable differences under host load.

### Patch gain

At +6 dB the isolated LEVEL conversion took 26–29 host TSC ticks per preparation (x86, cc -O2, four runs of one million conversions). Zero trim bypasses the dB conversion. One cached float serves every voice. All output paths use the existing gain ramp before limiting, with no additional sample loop or compressor admission cost. FM-1 timing remains unmeasured.

## External chord keyboard

The device build uses 553,940 bytes of image space and 424,144 of 475,136 SRAM bytes, including 278,332 bytes of pool. The 64-event queue holds 192 bytes of events. The UI processes gestures at panel scan rate, adding up to one frame of input latency under normal load. No voice DSP changes. Hardware timing remains unmeasured.

## Held chords and heavy attacks

Build 3F641CA1 uses 554,644 bytes of image space and 427,984 of 475,136 bytes of packed SRAM. Versus the source baseline, staging and diagnostics add 704 bytes of image and 3,840 bytes of SRAM. RAM code remains 32,752 bytes and pool use remains 278,332 bytes. The device has 47,152 bytes free including the reserve.

At 360 MHz, the [hardware comparison](benchmarks/live-switch.md) measured 156 → 6 xruns across 40 six-note switches, 7 → 2 across the 66-preset Unsafe sweep and 0 → 0 across Safe. The worst switch fell from 178,732 to 141,834 ticks, or 10,473 to 8,311 elapsed cycles per frame. The deadline is about 8,163 cycles per frame. Earlier stealing is the main improvement. No polyphony increase is justified. On matched nonzero loads without misses, median ticks changed by −0.52% across 56 Unsafe fixtures and +0.72% across 61 Safe fixtures. The isolated host PCM comparison matched all 66 presets at five simulated worker timings.

## Eight heavy presets, Unsafe only

[Build 18508D33](benchmarks/heavy-unsafe.md) uses 556,148 bytes of flash and 430,196 bytes of packed SRAM, up 1,504 and 2,212 bytes respectively. RAM code uses 32,896 bytes, data and BSS 118,968 bytes and pool 278,332 bytes. The device has 44,940 bytes free including the reserve. At 360 MHz the worst direct switch fell from 205,319 to 143,685 ticks (12,030 to 8,419 elapsed cycles per frame). Across 80 attacks, 80 switches and 30 bursts the device recorded 74 → 36 xruns. No voice ceiling or admission adjustments. A060 needs more work.

### Caption-free splash and separate factory bank

The local 1.0.0 release build uses 556,132 of 581,564 flash bytes, 118,968 bytes of packed static RAM and 278,332 bytes of pool. Removing the overlay saved 384 flash bytes. Factory data stays in the installer with no added audio work.

### Legato velocity

The device build uses 557,620 B of image space and 430,312 B SRAM including the 278,336 B pool. Each voice adds two floats and one counter. The companion reserves one extra parameter and four more settings bytes.

Host C11 -O2, six unison sine voices, 5,000 blocks of 256 frames alternating MIDI 48 and 60, voice bus only. Equal velocities took 130 ns/frame and alternating 127 and 1 took 252 ns/frame. The latter forces a new ramp every block and uses the general renderer. The optimized paths resume on the next block after settling. Across 100 full-to-soft transitions with one sine voice, the largest absolute boundary step fell from 0.79325 with instantaneous gain to 0.01837. Host timings do not establish device ticks or xrun headroom. Voice limits unchanged.

### Custom arpeggiator slides

Device image 557,892 B, SRAM 430,312 B. A sliding step runs the existing note picker and one note-on followed by one note-off, reusing the sounding voice. No additional per-sample processing beyond existing glide and velocity ramps. Device timing remains unmeasured.

### Bluetooth Auto Connect

Device image 562,004 B and SRAM 431,564 B (43,572 B free). The remembered controller uses two reserved store sectors at 0xD9000–0xDAFFF. The main loop processes advertisements, schedules retries and saves changed peer records. No new audio callback work. Radio contention and device ticks during scans remain for hardware verification.
