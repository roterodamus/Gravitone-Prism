<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Eight heavy presets in Unsafe mode

The FM-1 ran at 360 MHz with USB stereo capture open at 44.1 kHz, Full quality, Full FX, Pipeline, standard PM and Fast clip. The timer measures 24 MHz ticks. The 256-frame deadline is about 139,320 ticks. The installed baseline was the previous session's Gravitone beta. The companion identity and factory bank matched. The device does not report a unique build hash through the version handshake.

## Reproduce

Back up the device, select a saved Bank A slot, close the preset menu and turn monitoring down. Keep USB capture open throughout. With mido and python-rtmidi installed, run the following command from the repo root.

```sh
PYTHONPATH=host:third_party/fm1-base/tools python3 host/benchmarks/live_switch.py --heavy-only --repeats 10
```

The runner forces Unsafe mode and verifies readback. Only the eight destinations below are benchmarked. Output is JSON Lines with zero-based slots. The tables use the one-based numbers shown on the instrument.

- Attack trials set Poly to six and send six notes at 22 ms intervals with an eight-copy ceiling. The selected presets include unison and arpeggiator settings. Six requested notes can produce fewer sounding notes.
- Direct switches keep the keys down and move straight to a different heavy patch with its stored Poly. Rotating the destination gives ten trials per destination and covers all 56 directed pairs at least once.
- Burst trials move from A005 through the other seven presets at 50, 75 or 120 ms intervals, alternating held and released chords. Xruns cover all seven changes. Only the final destination has a peak reading, so the table omits burst peaks.
- Matched savings are the median percentage reduction in sampled mean ticks, with eligible trial counts in parentheses. Both trials must have identical sampled start and end counts, a nonzero ending workload and timing sample, and zero xruns. Periodic sampling can miss brief changes. Peak columns include all trials. Neither voice counts nor guard thresholds were changed by the optimizations.

## Audio checks

The phase-only and formant candidates were built independently and then together. The eight Unsafe patches matched the baseline host PCM at five simulated worker timings for each build. The final candidate also matched a clean baseline when one voice-worker job was forced to replay at zero busy polls. Longer simulated busy intervals can finish all voices before dispatch, so they are excluded from the forced-failure check.

## Hardware comparison

| Build | Attack xruns | Direct switch xruns | Burst xruns | Worst direct switch |
|---|---:|---:|---:|---:|
| Installed baseline | 18 | 21 | 35 | 205,319 |
| Combined DSP 1E18BF68 | 4 | 17 | 27 | 190,374 |
| DSP and scheduling 18508D33 | 3 | 12 | 21 | 143,685 |

The final build remained installed. The original slot, live parameters, four banks and stored settings were verified after the run. The worst switch improved by 30.0% but missed the 125,000-tick target. Matched attack and direct-switch savings were 3.09% and 2.47%. A060 regressed from one switch miss to five. A064 had a higher attack peak despite better average timing. A044 had only two clean matched switch pairs. No blanket throughput improvement is implied.

## Attack trials

| Destination | Trials | Xruns before → after | Median peak before → after | Matched mean tick savings |
|---|---:|---:|---:|---:|
| A005 | 10 | 0 → 0 | 108,652 → 107,078 | +3.0% (10) |
| A037 | 10 | 0 → 0 | 110,483 → 109,256 | +4.3% (10) |
| A044 | 10 | 1 → 0 | 136,678 → 135,296 | +1.0% (9) |
| A045 | 10 | 10 → 3 | 141,506 → 137,114 | — |
| A060 | 10 | 0 → 0 | 101,984 → 105,823 | -3.9% (2) |
| A064 | 10 | 0 → 0 | 108,028 → 129,350 | +13.9% (10) |
| A065 | 10 | 7 → 0 | 139,173 → 123,252 | — |
| A066 | 10 | 0 → 0 | 97,300 → 88,902 | +1.7% (10) |

## Switch trials

| Destination | Trials | Xruns before → after | Median peak before → after | Matched mean tick savings |
|---|---:|---:|---:|---:|
| A005 | 10 | 1 → 0 | 134,746 → 131,688 | +1.8% (9) |
| A037 | 10 | 4 → 1 | 135,362 → 132,590 | +1.4% (5) |
| A044 | 10 | 6 → 5 | 147,909 → 137,906 | -17.4% (2) |
| A045 | 10 | 4 → 1 | 122,352 → 118,731 | +2.6% (6) |
| A060 | 10 | 1 → 5 | 130,987 → 133,845 | — |
| A064 | 10 | 4 → 0 | 132,423 → 115,874 | +14.3% (3) |
| A065 | 10 | 0 → 0 | 110,490 → 102,138 | — |
| A066 | 10 | 1 → 0 | 116,571 → 111,770 | +3.7% (5) |

## Burst trials

| Requested notes | Trials | Xruns before → after | Median peak before → after | Matched mean tick savings |
|---|---:|---:|---:|---:|
| 4 | 10 | 9 → 6 | — | — |
| 6 | 10 | 15 → 10 | — | — |
| 8 | 10 | 11 → 5 | — | — |
