<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Held chords and heavy presets on the FM-1

Compare the installed 1.0.0-beta.1 baseline with build 3F641CA1 on the same B36014 device. The device reported 360 MHz. USB audio capture stayed open during each sweep at 44.1 kHz stereo. Full oscillators, Full FX, Pipeline, standard PM and Fast clip were selected. Each 256-frame block has about 139,320 timer ticks. A tick represents 15 CPU cycles.

## Reproduction

Use the factory Bank A with a saved A slot selected. Back up the instrument and turn down monitoring before the run. The script checks the bank, changes live parameters, sends channel 2 notes 53 upward at 22 ms intervals and drives the PRESETS encoder through the remote control service. Keep USB capture open in another terminal. Install mido and python-rtmidi in the host environment.

```sh
export PYTHONPATH=host:third_party/fm1-base/tools
python3 host/benchmarks/live_switch.py --unsafe --fresh --repeats 5
python3 host/benchmarks/live_switch.py --unsafe --bank
python3 host/benchmarks/live_switch.py --bank
python3 host/benchmarks/live_switch.py --repeats 5
python3 host/benchmarks/live_switch.py --unsafe --burst --repeats 6
```

- Fresh trials start at empty A067 with a six-copy ceiling, hold a newly played six-note chord for 240 ms and switch once. The destination keeps its own Poly, unison and arpeggiator. The first, third and fifth passes allow 180 ms of extra settling time.
- Bank trials set Poly to six and the global ceiling to eight, play six notes and hold for one second. The xrun counter includes attacks. Each slot is measured once per mode. Small timing differences can reflect sampling noise.
- Continuous Safe trials start at A006, request three, four, six or eight notes and make nine changes without replaying the chord. Some patches release or steal notes. The final rapid trial sends nine encoder changes at 75 ms intervals, alternating held chords and note-offs before browsing.
- Voice counts come from the periodically sampled diagnostics. They can lag a short transition. Zero sampled ticks means no profile sample was available. The first eight block timings are independent of this sampling.
- The host comparison renders all 66 sounds at six requested notes with a deterministic clock and five simulated worker timings. It checks ordinary playback, replacement and release. Transition stealing deliberately changes the audio when the admission rule engages.

## What changed

All 40 fresh trials reported six notes and six copies before the switch. Xruns fell from 156 to 6. The worst block fell from 178,732 to 141,834 ticks, still above the deadline. The median of trial peaks fell from 142,654 to 133,386 ticks. A037 increased from zero to two misses. A005, A045 and A060 accounted for the other four.

The primary gain comes from admitting fewer voices before an overload. The switch rule applies in dual-core full-rate Unsafe mode when more than four copies are carried into a patch with a Safe estimate of two or less, or into three modulated oscillators with distortion and effects. The normal steal policy selects which four copies survive. Reactive trimming can reduce that count further. Copies include unison layers. Stolen notes do not automatically return. The global ceiling and preset data are unchanged.

The first candidate tested compact oscillator iteration, smaller feedback copies and a different worker start heuristic. It recorded 167 misses. The next build used early admission and recorded 22. Of those, 21 came from A005. Adding the three-oscillator case brought that slot down to two misses. These measurements do not establish a general increase in DSP throughput.

## Bank and browsing results

Both Safe bank sweeps and both 180-change Safe browsing trials completed with zero xruns. The Unsafe bank sweep improved from seven misses to two, one each at A045 and A065. Both use four-layer unison. Comparing nonzero matching counts without xruns, median sampled ticks fell 0.52% in Unsafe (56 fixtures) and rose 0.72% in Safe (61 fixtures). The isolated changes are small enough that repeated sweeps would be needed to distinguish them from run-to-run variation.

The final rapid stress test recorded 21 xruns in Unsafe and 0 in Safe over 216 encoder changes per mode. Run the burst command without `--unsafe` for the Safe comparison. There is no pre-change rapid baseline. All four saved banks, saved settings, live parameters and the selected slot were verified after testing.

## Six held notes entering a heavy preset

Each row covers five switches. Slots use zero-based Bank A indices as in the previous benchmark. The panel displays one higher. Peak columns are medians of the five trial maxima in 24 MHz ticks. The last column shows the median duration of each of the first eight blocks on the new firmware.

| Index | Panel | Xruns before → after | Peak before → after | First eight blocks |
|---|---|---:|---:|---|
| 004 | A005 | 11 → 2 | 138,198 → 135,259 | 92610 107339 133945 133169 125234 104905 106547 106279 |
| 036 | A037 | 0 → 2 | 133,557 → 134,788 | 105446 110497 106806 106214 106044 105654 107163 106040 |
| 043 | A044 | 30 → 0 | 177,865 → 136,199 | 127953 109602 107323 106915 104818 107080 106086 105744 |
| 044 | A045 | 34 → 1 | 150,574 → 112,858 | 104306 112858 108386 109004 108557 111565 110689 110815 |
| 059 | A060 | 29 → 1 | 160,874 → 136,933 | 115503 136933 99948 103465 97437 97068 97137 96624 |
| 063 | A064 | 21 → 0 | 141,250 → 133,923 | 101773 106192 133923 98968 127036 97175 99360 99861 |
| 064 | A065 | 5 → 0 | 143,159 → 103,780 | 103780 92740 89222 84404 88345 95551 94578 94960 |
| 065 | A066 | 26 → 0 | 140,853 → 130,947 | 99749 104898 100386 99812 101190 100088 100358 100921 |

## Safe bank sweep

Counts show sampled notes/copies. Ticks are sampled whole-trial means, including attacks. Peak is the maximum over all blocks. Differences at unequal voice counts include admission and stealing.

| Index | Notes/copies before → after | Ticks before → after | Peak before → after | Xruns before → after |
|---|---:|---:|---:|---:|
| 000 | 2/2 → 2/2 | 46,625 → 41,690 | 62,358 → 62,874 | 0 → 0 |
| 001 | 1/1 → 1/1 | 46,696 → 47,852 | 62,956 → 63,557 | 0 → 0 |
| 002 | 1/2 → 1/2 | 63,798 → 63,458 | 103,753 → 106,221 | 0 → 0 |
| 003 | 2/2 → 2/2 | 56,700 → 52,595 | 90,607 → 89,686 | 0 → 0 |
| 004 | 2/2 → 2/2 | 62,937 → 58,348 | 105,711 → 105,978 | 0 → 0 |
| 005 | 4/4 → 4/4 | 55,774 → 60,282 | 72,825 → 72,712 | 0 → 0 |
| 006 | 3/3 → 3/3 | 68,764 → 69,753 | 82,353 → 81,718 | 0 → 0 |
| 007 | 3/3 → 3/3 | 66,621 → 62,342 | 87,842 → 87,862 | 0 → 0 |
| 008 | 1/1 → 1/1 | 71,756 → 80,509 | 95,071 → 95,274 | 0 → 0 |
| 009 | 3/3 → 3/3 | 62,378 → 64,269 | 78,539 → 79,446 | 0 → 0 |
| 010 | 4/4 → 4/4 | 57,247 → 54,493 | 94,232 → 93,745 | 0 → 0 |
| 011 | 2/2 → 2/2 | 48,250 → 53,538 | 63,596 → 64,273 | 0 → 0 |
| 012 | 3/3 → 3/3 | 67,845 → 68,249 | 86,731 → 86,508 | 0 → 0 |
| 013 | 4/4 → 4/4 | 62,995 → 61,357 | 95,846 → 97,173 | 0 → 0 |
| 014 | 2/2 → 2/2 | 47,851 → 47,379 | 56,581 → 56,455 | 0 → 0 |
| 015 | 2/2 → 2/2 | 36,703 → 41,346 | 55,859 → 55,746 | 0 → 0 |
| 016 | 4/4 → 4/4 | 67,166 → 64,170 | 98,462 → 98,754 | 0 → 0 |
| 017 | 4/4 → 4/4 | 64,128 → 58,016 | 99,212 → 99,141 | 0 → 0 |
| 018 | 4/4 → 4/4 | 57,156 → 62,499 | 90,135 → 90,398 | 0 → 0 |
| 019 | 4/4 → 4/4 | 57,567 → 63,341 | 95,155 → 94,765 | 0 → 0 |
| 020 | 4/4 → 4/4 | 63,841 → 61,038 | 80,707 → 80,924 | 0 → 0 |
| 021 | 3/3 → 3/3 | 56,853 → 59,477 | 78,467 → 76,410 | 0 → 0 |
| 022 | 5/5 → 5/5 | 52,372 → 59,462 | 72,338 → 72,911 | 0 → 0 |
| 023 | 4/4 → 4/4 | 65,666 → 63,689 | 85,976 → 85,262 | 0 → 0 |
| 024 | 3/3 → 3/3 | 52,583 → 52,689 | 71,343 → 71,421 | 0 → 0 |
| 025 | 0/0 → 1/1 | 50,302 → 50,393 | 74,567 → 74,314 | 0 → 0 |
| 026 | 5/5 → 5/5 | 46,157 → 50,202 | 59,858 → 79,656 | 0 → 0 |
| 027 | 4/4 → 4/4 | 63,663 → 62,590 | 96,441 → 95,891 | 0 → 0 |
| 028 | 3/3 → 3/3 | 69,488 → 60,811 | 84,991 → 85,506 | 0 → 0 |
| 029 | 3/3 → 3/3 | 58,361 → 61,770 | 77,549 → 77,607 | 0 → 0 |
| 030 | 2/4 → 2/4 | 54,113 → 54,575 | 66,888 → 66,773 | 0 → 0 |
| 031 | 1/1 → 1/1 | 79,611 → 85,364 | 88,424 → 88,603 | 0 → 0 |
| 032 | 2/2 → 2/2 | 53,227 → 47,947 | 58,978 → 59,294 | 0 → 0 |
| 033 | 1/1 → 1/1 | 47,683 → 49,226 | 62,594 → 63,295 | 0 → 0 |
| 034 | 3/3 → 3/3 | 75,133 → 73,318 | 91,865 → 92,069 | 0 → 0 |
| 035 | 6/6 → 6/6 | 49,838 → 52,396 | 73,578 → 73,428 | 0 → 0 |
| 036 | 1/1 → 1/1 | 62,383 → 57,015 | 72,446 → 71,787 | 0 → 0 |
| 037 | 6/6 → 6/6 | 40,847 → 39,732 | 58,227 → 58,758 | 0 → 0 |
| 038 | 6/6 → 6/6 | 42,111 → 44,706 | 60,813 → 59,988 | 0 → 0 |
| 039 | 5/5 → 5/5 | 66,357 → 70,531 | 93,468 → 94,634 | 0 → 0 |
| 040 | 3/3 → 3/3 | 64,632 → 67,592 | 84,348 → 84,232 | 0 → 0 |
| 041 | 3/3 → 3/3 | 61,715 → 59,733 | 80,039 → 81,783 | 0 → 0 |
| 042 | 2/2 → 2/2 | 50,632 → 44,991 | 66,652 → 66,468 | 0 → 0 |
| 043 | 1/1 → 1/1 | 53,356 → 54,044 | 70,822 → 70,543 | 0 → 0 |
| 044 | 1/1 → 1/1 | 60,822 → 61,386 | 73,033 → 73,336 | 0 → 0 |
| 045 | 1/1 → 1/1 | 49,260 → 54,814 | 61,335 → 61,112 | 0 → 0 |
| 046 | 2/2 → 2/2 | 40,771 → 41,064 | 52,108 → 52,716 | 0 → 0 |
| 047 | 2/2 → 2/2 | 42,958 → 43,338 | 76,078 → 75,341 | 0 → 0 |
| 048 | 1/2 → 1/2 | 44,813 → 49,653 | 80,941 → 80,784 | 0 → 0 |
| 049 | 2/2 → 2/2 | 34,541 → 36,040 | 44,503 → 45,045 | 0 → 0 |
| 050 | 2/2 → 2/2 | 50,091 → 40,809 | 82,016 → 81,551 | 0 → 0 |
| 051 | 0/0 → 1/1 | 53,373 → 55,809 | 81,705 → 82,676 | 0 → 0 |
| 052 | 2/2 → 2/2 | 51,671 → 50,850 | 79,252 → 78,842 | 0 → 0 |
| 053 | 1/1 → 1/1 | 50,469 → 52,393 | 64,436 → 64,903 | 0 → 0 |
| 054 | 4/4 → 4/4 | 57,055 → 57,226 | 69,230 → 70,172 | 0 → 0 |
| 055 | 1/1 → 1/1 | 66,113 → 64,651 | 83,223 → 82,843 | 0 → 0 |
| 056 | 2/2 → 2/2 | 35,924 → 41,146 | 55,976 → 55,762 | 0 → 0 |
| 057 | 2/2 → 2/2 | 38,932 → 45,484 | 49,948 → 51,054 | 0 → 0 |
| 058 | 3/3 → 3/3 | 79,380 → 79,842 | 95,443 → 96,472 | 0 → 0 |
| 059 | 0/0 → 1/1 | 51,430 → 51,665 | 60,155 → 60,832 | 0 → 0 |
| 060 | 0/0 → 0/0 | 38,519 → 47,499 | 60,522 → 60,264 | 0 → 0 |
| 061 | 2/2 → 2/2 | 46,419 → 46,821 | 78,538 → 79,245 | 0 → 0 |
| 062 | 1/2 → 1/2 | 63,563 → 63,137 | 96,112 → 96,274 | 0 → 0 |
| 063 | 2/2 → 2/2 | 62,514 → 55,829 | 102,442 → 99,055 | 0 → 0 |
| 064 | 0/0 → 0/0 | 45,815 → 54,588 | 59,050 → 59,649 | 0 → 0 |
| 065 | 1/2 → 1/2 | 53,860 → 53,020 | 92,671 → 92,905 | 0 → 0 |

## Unsafe bank sweep

Counts show sampled notes/copies. Ticks are sampled whole-trial means, including attacks. Peak is the maximum over all blocks. Differences at unequal voice counts include admission and stealing.

| Index | Notes/copies before → after | Ticks before → after | Peak before → after | Xruns before → after |
|---|---:|---:|---:|---:|
| 000 | 4/4 → 4/4 | 76,622 → 66,900 | 126,861 → 125,916 | 0 → 0 |
| 001 | 1/1 → 1/1 | 50,879 → 47,287 | 62,683 → 63,413 | 0 → 0 |
| 002 | 1/2 → 1/2 | 59,087 → 63,224 | 104,224 → 105,470 | 0 → 0 |
| 003 | 4/4 → 4/4 | 81,100 → 73,335 | 127,020 → 127,236 | 0 → 0 |
| 004 | 3/3 → 4/4 | 84,903 → 92,903 | 141,215 → 108,609 | 1 → 0 |
| 005 | 6/6 → 6/6 | 81,635 → 76,557 | 99,378 → 99,090 | 0 → 0 |
| 006 | 6/6 → 6/6 | 93,777 → 96,151 | 112,771 → 112,395 | 0 → 0 |
| 007 | 6/6 → 6/6 | 99,012 → 93,405 | 119,898 → 120,277 | 0 → 0 |
| 008 | 1/2 → 1/2 | 80,670 → 79,920 | 94,363 → 94,490 | 0 → 0 |
| 009 | 6/6 → 6/6 | 88,643 → 78,931 | 109,585 → 108,517 | 0 → 0 |
| 010 | 6/6 → 6/6 | 75,942 → 78,370 | 103,787 → 103,626 | 0 → 0 |
| 011 | 4/4 → 4/4 | 83,556 → 79,899 | 131,681 → 100,827 | 0 → 0 |
| 012 | 6/6 → 6/6 | 89,640 → 92,647 | 116,024 → 116,216 | 0 → 0 |
| 013 | 6/6 → 6/6 | 84,501 → 80,458 | 107,018 → 105,800 | 0 → 0 |
| 014 | 4/4 → 4/4 | 78,153 → 78,842 | 131,867 → 132,031 | 0 → 0 |
| 015 | 6/6 → 6/6 | 78,317 → 86,075 | 109,680 → 109,574 | 0 → 0 |
| 016 | 6/6 → 6/6 | 91,061 → 81,143 | 108,797 → 109,320 | 0 → 0 |
| 017 | 6/6 → 6/6 | 82,319 → 85,020 | 109,029 → 109,680 | 0 → 0 |
| 018 | 6/6 → 6/6 | 79,991 → 71,866 | 99,732 → 99,597 | 0 → 0 |
| 019 | 6/6 → 6/6 | 82,420 → 85,153 | 104,365 → 104,754 | 0 → 0 |
| 020 | 6/6 → 6/6 | 75,161 → 79,528 | 103,946 → 103,517 | 0 → 0 |
| 021 | 6/6 → 6/6 | 76,703 → 81,138 | 102,606 → 106,090 | 0 → 0 |
| 022 | 6/6 → 6/6 | 57,768 → 60,778 | 72,125 → 72,467 | 0 → 0 |
| 023 | 6/6 → 6/6 | 78,094 → 78,332 | 108,433 → 108,828 | 0 → 0 |
| 024 | 6/6 → 6/6 | 71,274 → 74,853 | 96,491 → 97,185 | 0 → 0 |
| 025 | 1/1 → 0/0 | 45,072 → 41,996 | 73,363 → 73,557 | 0 → 0 |
| 026 | 6/6 → 6/6 | 54,007 → 51,933 | 65,234 → 80,210 | 0 → 0 |
| 027 | 6/6 → 6/6 | 84,342 → 82,927 | 106,270 → 106,153 | 0 → 0 |
| 028 | 6/6 → 6/6 | 88,910 → 92,895 | 113,690 → 113,003 | 0 → 0 |
| 029 | 6/6 → 6/6 | 86,121 → 77,297 | 103,283 → 103,058 | 0 → 0 |
| 030 | 3/6 → 3/6 | 84,123 → 77,453 | 91,634 → 93,297 | 0 → 0 |
| 031 | 1/2 → 1/2 | 78,708 → 78,233 | 87,586 → 87,773 | 0 → 0 |
| 032 | 4/4 → 4/4 | 78,552 → 78,736 | 131,453 → 132,395 | 0 → 0 |
| 033 | 1/1 → 1/1 | 47,602 → 50,338 | 62,775 → 63,440 | 0 → 0 |
| 034 | 5/5 → 5/5 | 102,441 → 102,695 | 127,242 → 127,383 | 0 → 0 |
| 035 | 6/6 → 6/6 | 53,222 → 52,241 | 73,856 → 73,366 | 0 → 0 |
| 036 | 3/3 → 4/4 | 91,420 → 90,687 | 150,829 → 110,235 | 1 → 0 |
| 037 | 6/6 → 6/6 | 40,839 → 42,951 | 58,254 → 58,654 | 0 → 0 |
| 038 | 6/6 → 6/6 | 43,024 → 41,444 | 60,310 → 60,050 | 0 → 0 |
| 039 | 6/6 → 6/6 | 66,823 → 74,679 | 92,391 → 93,397 | 0 → 0 |
| 040 | 6/6 → 6/6 | 89,268 → 95,015 | 112,324 → 112,327 | 0 → 0 |
| 041 | 6/6 → 6/6 | 81,034 → 78,754 | 109,951 → 106,593 | 0 → 0 |
| 042 | 4/4 → 4/4 | 71,850 → 71,532 | 133,396 → 102,349 | 0 → 0 |
| 043 | 3/3 → 3/3 | 91,758 → 91,758 | 155,225 → 136,643 | 1 → 0 |
| 044 | 1/3 → 1/3 | 110,955 → 96,840 | 140,711 → 141,817 | 1 → 1 |
| 045 | 4/4 → 4/4 | 81,871 → 82,905 | 131,056 → 132,402 | 0 → 0 |
| 046 | 4/4 → 4/4 | 79,197 → 74,050 | 127,896 → 130,137 | 0 → 0 |
| 047 | 6/6 → 6/6 | 80,838 → 91,784 | 115,304 → 113,671 | 0 → 0 |
| 048 | 3/6 → 3/6 | 105,166 → 101,240 | 120,429 → 121,474 | 0 → 0 |
| 049 | 6/6 → 6/6 | 88,237 → 85,982 | 107,111 → 108,334 | 0 → 0 |
| 050 | 6/6 → 6/6 | 96,022 → 91,440 | 120,329 → 121,311 | 0 → 0 |
| 051 | 0/0 → 0/0 | 53,468 → 58,567 | 80,805 → 80,495 | 0 → 0 |
| 052 | 6/6 → 6/6 | 97,369 → 92,309 | 112,333 → 112,433 | 0 → 0 |
| 053 | 1/2 → 1/2 | 50,652 → 52,149 | 64,058 → 64,712 | 0 → 0 |
| 054 | 6/6 → 6/6 | 79,081 → 81,390 | 96,422 → 97,690 | 0 → 0 |
| 055 | 1/1 → 1/1 | 59,803 → 64,111 | 125,791 → 127,395 | 0 → 0 |
| 056 | 6/6 → 6/6 | 88,271 → 81,892 | 111,000 → 109,157 | 0 → 0 |
| 057 | 6/6 → 6/6 | 104,982 → 100,638 | 122,128 → 124,059 | 0 → 0 |
| 058 | 4/4 → 4/4 | 79,429 → 77,089 | 129,820 → 130,157 | 0 → 0 |
| 059 | 0/0 → 0/0 | 88,563 → 75,840 | 143,470 → 102,520 | 1 → 0 |
| 060 | 1/2 → 0/0 | 63,531 → 62,286 | 101,530 → 101,841 | 0 → 0 |
| 061 | 6/6 → 6/6 | 92,562 → 85,957 | 118,800 → 119,233 | 0 → 0 |
| 062 | 1/4 → 1/4 | 88,987 → 89,765 | 123,434 → 123,696 | 0 → 0 |
| 063 | 3/3 → 4/4 | 92,147 → 91,023 | 146,597 → 107,119 | 1 → 0 |
| 064 | 0/0 → 1/4 | 80,320 → 81,789 | 137,762 → 138,830 | 1 → 1 |
| 065 | 1/2 → 1/2 | 52,847 → 60,010 | 97,719 → 97,105 | 0 → 0 |
