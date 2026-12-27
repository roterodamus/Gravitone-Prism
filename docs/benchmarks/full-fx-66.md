<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Full FX on the FM-1 with the 66-preset factory bank

Compare 47f91c4 with build 44CBB192 on the same FM-1 at the standard 360 MHz. The USB audio input stream was open throughout the measurements. The device used 44.1 kHz, 256 frames, Full oscillators and FX, Fast clip, standard PM, Unsafe guard and an eight-voice ceiling. For each six-note test the runner set Poly to six and sent MIDI notes 53–58 at 22 ms intervals. It sampled the device counters 540 ms after the note sequence and again after a 460 ms hold.

Total time is the change in accumulated render time divided by measured blocks, in 24 MHz timer ticks. Each block has about 139,320 ticks available. Averages can hide attack peaks. The xrun counter covers the whole trial including note attacks. The control counter now includes any voices rendered during effects, so compare totals across builds.

## Results

- Across 48 matched nonzero loads with zero xruns, 43 took fewer ticks. Median reduction was 3.4%.
- Across 33 matched six-note, six-voice loads with zero xruns, 29 took fewer ticks. Median reduction was 4.2%.
- Before, 11 of 66 patches had xruns (11 total). 33 sustained all six requested notes with the expected voice count and zero xruns.
- After, 8 of 66 patches had xruns (8 total). 35 sustained all six requested notes with the expected voice count and zero xruns.

## Six-voice controls

The chain enables F3 (cutoff 67, resonance 45, drive 20, key 37), distortion type 4 (intensity 55, mix 60), chorus, phaser, delay and reverb (each mix 45), plus compression. The default chain uses the default reverb selection. The dry, default chain, Hall chain and Space chain Pipeline figures are medians of three runs. Other figures are single runs. Positive savings mean fewer total ticks.

| Fixture | Inline before | Inline after | Pipeline before | Pipeline after | Pipeline savings |
| --- | ---: | ---: | ---: | ---: | ---: |
| dry | 20,018 | 19,745 | 20,202 | 19,495 | +3.5% |
| moog-res | 21,858 | 21,837 | 21,839 | 21,530 | +1.4% |
| chorus | 31,562 | 32,007 | 30,243 | 27,304 | +9.7% |
| phaser | 26,935 | 27,251 | 26,856 | 27,626 | -2.9% |
| delay | 29,270 | 28,384 | 27,884 | 26,642 | +4.5% |
| reverb | 29,705 | 30,082 | 29,432 | 27,064 | +8.0% |
| compressor | 26,165 | 25,697 | 26,010 | 23,960 | +7.9% |
| f3 | 29,995 | 30,292 | 35,666 | 35,216 | +1.3% |
| distortion | 27,881 | 27,613 | 27,568 | 27,671 | -0.4% |
| full-chain | 69,310 | 68,398 | 73,598 | 59,934 | +18.6% |
| plate | 30,869 | 29,279 | 29,405 | 26,881 | +8.6% |
| plate-chain | 69,223 | 68,349 | 73,232 | 59,265 | +19.1% |
| hall | 29,734 | 30,753 | 28,882 | 26,746 | +7.4% |
| hall-chain | 68,892 | 67,859 | 73,943 | 60,060 | +18.8% |
| room | 29,350 | 30,140 | 29,628 | 28,795 | +2.8% |
| room-chain | 69,226 | 68,851 | 73,607 | 59,144 | +19.6% |
| spring | 30,508 | 31,692 | 29,648 | 27,326 | +7.8% |
| spring-chain | 68,747 | 68,863 | 73,640 | 60,176 | +18.3% |
| space | 29,697 | 29,987 | 28,832 | 26,701 | +7.4% |
| space-chain | 69,020 | 68,828 | 72,450 | 59,916 | +17.3% |

## Eight-voice Pipeline stress

A second trial replaces held notes with notes 89–96 at 10 ms intervals. Times are for the candidate only.

| Fixture | Replacements | Ending notes/voices | Total ticks | Xruns |
| --- | --- | ---: | ---: | ---: |
| dry | no | 8/8 | 24,498 | 0 |
| dry | yes | 8/8 | 25,629 | 0 |
| full-chain | no | 8/8 | 64,954 | 0 |
| full-chain | yes | 8/8 | 66,796 | 0 |
| hall-chain | no | 8/8 | 65,486 | 0 |
| hall-chain | yes | 8/8 | 65,868 | 0 |
| space-chain | no | 8/8 | 65,890 | 0 |
| space-chain | yes | 8/8 | 68,582 | 0 |

## Factory presets with Pipeline

Counts are sounding notes/voice copies. An arrow marks a change between the two readings. The savings column excludes silent, changing, unmatched or xrun-affected loads. Lower-count results provide context only. Each slot was tested once per build. Small differences can reflect run-to-run variation.

| Slot | Preset | Before count | After count | Before ticks | After ticks | Xruns before → after | Savings |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A000 | Spanish Polder | 4/4 | 4/4 | 88,245 | 83,193 | 0 → 0 | +5.7% |
| A001 | Spangen | 1/1 | 1/1 | 75,470 | 49,425 | 0 → 0 | +34.5% |
| A002 | The Maint | 1/2 | 1/2 | 74,888 | 69,687 | 0 → 0 | +6.9% |
| A003 | Overs Key | 4/4 | 4/4 | 99,430 | 90,696 | 1 → 0 | — |
| A004 | Head Of South | 4/4 | 3/3 | 106,206 | 92,566 | 1 → 1 | — |
| A005 | Hoboken | 6/6 | 6/6 | 98,518 | 91,159 | 0 → 0 | +7.5% |
| A006 | Unity Square | 6/6 | 6/6 | 127,465 | 110,374 | 0 → 0 | +13.4% |
| A007 | Shop Gutter | 4/4 | 6/6 | 87,353 | 112,938 | 0 → 0 | — |
| A008 | Coal Harbor | 1/2 | 1/2 | 91,733 | 87,565 | 0 → 0 | +4.5% |
| A009 | Mark Thal | 6/6 | 6/6 | 104,897 | 100,270 | 0 → 0 | +4.4% |
| A010 | White Ville | 6/6 | 6/6 | 96,212 | 91,185 | 0 → 0 | +5.2% |
| A011 | Museum Park | 4/4 | 4/4 | 100,506 | 94,016 | 1 → 0 | — |
| A012 | Sky Brook | 6/6 | 6/6 | 109,560 | 107,105 | 0 → 0 | +2.2% |
| A013 | The Heave | 6/6 | 6/6 | 100,299 | 96,136 | 0 → 0 | +4.2% |
| A014 | North Island | 4/4 | 4/4 | 95,637 | 87,682 | 1 → 0 | — |
| A015 | Blaaak | 6/6 | 6/6 | 99,892 | 97,461 | 0 → 0 | +2.4% |
| A016 | Cross Cade | 6/6 | 6/6 | 106,144 | 103,002 | 0 → 0 | +3.0% |
| A017 | Hay Plate | 6/6 | 6/6 | 104,690 | 96,895 | 0 → 0 | +7.4% |
| A018 | Sun Field | 6/6 | 6/6 | 95,270 | 88,213 | 0 → 0 | +7.4% |
| A019 | Line Lane | 6/6 | 6/6 | 99,581 | 93,622 | 0 → 0 | +6.0% |
| A020 | Sharlow's Radio | 6/6 | 6/6 | 99,855 | 95,335 | 0 → 0 | +4.5% |
| A021 | Flower Court | 6/6 | 6/6 | 95,555 | 93,087 | 0 → 0 | +2.6% |
| A022 | Great Church | 6/6 | 6/6 | 67,719 | 68,589 | 0 → 0 | -1.3% |
| A023 | Per Nice | 6/6 | 6/6 | 99,289 | 97,225 | 0 → 0 | +2.1% |
| A024 | Swan&#96;s Neck | 6/6 | 6/6 | 84,248 | 84,450 | 0 → 0 | -0.2% |
| A025 | Stock Exchange | 1/1 | 1/1 | 73,194 | 41,683 | 0 → 0 | +43.1% |
| A026 | Sky Quay | 6/6 | 6/6 | 63,870 | 62,920 | 0 → 0 | +1.5% |
| A027 | South Plane | 6/6 | 6/6 | 100,517 | 95,067 | 0 → 0 | +5.4% |
| A028 | Cat's End Wreck | 6/6 | 6/6 | 111,744 | 105,255 | 0 → 0 | +5.8% |
| A029 | Chapel On Ice | 6/6 | 6/6 | 100,223 | 94,870 | 0 → 0 | +5.3% |
| A030 | Hepta Camp | 3/6 | 3/6 | 88,040 | 87,003 | 0 → 0 | +1.2% |
| A031 | Om Murder | 1/2 | 1/2 | 87,415 | 83,388 | 0 → 0 | +4.6% |
| A032 | Crawlinger Kick | 4/4 | 4/4 | 91,359 | 89,645 | 0 → 0 | +1.9% |
| A033 | South Park Snare | 1/1 | 1/1 | 56,465 | 54,693 | 0 → 0 | +3.1% |
| A034 | High Fleet HiHat | 4/4 | 5/5 | 85,959 | 115,507 | 0 → 0 | — |
| A035 | Clay Way Kick | 6/6 | 6/6 | 60,163 | 60,239 | 0 → 0 | -0.1% |
| A036 | Sling Snare | 3/3 | 3/3 | 107,890 | 100,652 | 1 → 1 | — |
| A037 | Cool Closed Hat | 6/6 | 6/6 | 49,247 | 47,622 | 0 → 0 | +3.3% |
| A038 | OldMass Open Hat | 6/6 | 6/6 | 49,260 | 47,097 | 0 → 0 | +4.4% |
| A039 | Excelcior | 6/6 | 6/6 | 81,874 | 80,179 | 0 → 0 | +2.1% |
| A040 | East Flank | 6/6 | 6/6 | 110,575 | 108,258 | 0 → 0 | +2.1% |
| A041 | Africa Plaza | 6/6 | 6/6 | 101,085 | 94,136 | 0 → 0 | +6.9% |
| A042 | Agnes Hood | 4/4 | 4/4 | 88,773 | 92,280 | 0 → 0 | -4.0% |
| A043 | Farmers Hole | 4/4 | 3/3 | 109,258 | 102,715 | 1 → 1 | — |
| A044 | This Is Sparta | 1/4 | 1/3 | 111,475 | 108,363 | 0 → 1 | — |
| A045 | Marconi's Mishap | 4/4 | 4/4 | 98,110 | 92,367 | 1 → 0 | — |
| A046 | Penn Dreck | 4/4 | 4/4 | 82,504 | 82,201 | 0 → 0 | +0.4% |
| A047 | Happv Ville | 6/6 | 6/6 | 112,410 | 102,765 | 0 → 0 | +8.6% |
| A048 | Mass Flats | 3/6 | 3/6 | 117,884 | 115,970 | 0 → 0 | +1.6% |
| A049 | Ye Prince&#96;s Land | 6/6 | 6/6 | 95,845 | 95,440 | 0 → 0 | +0.4% |
| A050 | Bot Leg | 4/4 | 6/6 | 88,293 | 118,828 | 0 → 0 | — |
| A051 | Ice Mouth | 0/0→1/1 | 1/1→0/0 | 80,482 | 57,174 | 0 → 0 | — |
| A052 | Hilly Lock | 6/6 | 6/6 | 105,980 | 105,049 | 0 → 0 | +0.9% |
| A053 | The Tub | 1/2 | 1/2 | 55,134 | 53,602 | 0 → 0 | +2.8% |
| A054 | Pump Castle | 6/6 | 6/6 | 92,598 | 92,943 | 0 → 0 | -0.4% |
| A055 | Herring Flight | 1/2 | 1/1 | 97,464 | 66,796 | 0 → 0 | — |
| A056 | The Ash | 6/6 | 6/6 | 103,902 | 95,922 | 0 → 0 | +7.7% |
| A057 | Ahoy | 6/6 | 6/6 | 112,545 | 110,351 | 0 → 0 | +1.9% |
| A058 | Art Hall | 4/4 | 4/4 | 88,233 | 86,290 | 0 → 0 | +2.2% |
| A059 | Boy Man | 0/0 | 0/0→1/1 | 103,308 | 98,839 | 1 → 1 | — |
| A060 | Lombard Thighs | 0/0→1/2 | 0/0 | 31,402 | 36,392 | 0 → 0 | — |
| A061 | Between Dikes | 6/6 | 6/6 | 111,695 | 105,004 | 0 → 0 | +6.0% |
| A062 | Pig's Place | 1/4 | 1/4 | 101,145 | 97,530 | 0 → 0 | +3.6% |
| A063 | Old West | 4/4 | 4/4 | 95,744 | 93,470 | 1 → 1 | — |
| A064 | Nessel Land | 0/0 | 0/0 | 93,049 | 92,231 | 1 → 1 | — |
| A065 | Duckweed Wick | 4/4 | 4/4 | 106,852 | 100,303 | 1 → 1 | — |

## Additional checks on build 44CBB192

All three six-note stress cases held six voices without xruns or worker failures. Six directed PM sends took 28,261 ticks. The ten matrix routes and 32 macro assignments in [stress_routes](../../host/benchmarks/test_second_pass.py) took 46,478 ticks alone and 85,409 ticks with the full chain.

A separate Safe guard run repeated only the eight slots that had xruns in the final Unsafe sweep. All eight finished without xruns, with reduced polyphony. A059 and A064 had no sounding notes at the final reading, so the results do not establish sustainable polyphony on those two patches.

| Slot | Safe ending notes/voices | Safe ticks |
| --- | ---: | ---: |
| A004 | 2/2 | 67,394 |
| A036 | 1/1 | 63,525 |
| A043 | 1/1 | 59,206 |
| A044 | 1/1 | 67,936 |
| A059 | 0/0 | 57,708 |
| A063 | 2/2 | 54,480 |
| A064 | 0/0 | 54,446 |
| A065 | 2/2 | 60,284 |
