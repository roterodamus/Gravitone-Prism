/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#ifdef PRISM_M8_TILE_DEVICE
extern unsigned prism_m8_tile_32;
#endif

#ifndef PRISM_M8_TILE_32
#define PRISM_M8_TILE_32 0
#endif

/* Set one flag per diagnostic build so the hardware deltas are attributable. */
#ifndef PRISM_PERF_MIXED
#define PRISM_PERF_MIXED 1
#endif
#ifndef PRISM_PERF_OSC
#define PRISM_PERF_OSC 1
#endif
#ifndef PRISM_PERF_FORMANT
#define PRISM_PERF_FORMANT 0
#endif
#ifndef PRISM_PERF_REVERB
#define PRISM_PERF_REVERB 0
#endif
#ifndef PRISM_PERF_COMPACT
#define PRISM_PERF_COMPACT 1
#endif
#ifndef PRISM_PERF_OVERLAP
#define PRISM_PERF_OVERLAP 0
#endif
#ifndef PRISM_PERF_DIODE
#define PRISM_PERF_DIODE 1
#endif
#ifndef PRISM_PERF_PHASER_SPLIT
#define PRISM_PERF_PHASER_SPLIT 0
#endif
#ifndef PRISM_PERF_ADAA_CACHE
#define PRISM_PERF_ADAA_CACHE 0
#endif
#ifndef PRISM_PERF_OSC_TILES
#define PRISM_PERF_OSC_TILES 1
#endif
#ifndef PRISM_PERF_SHARED_SENDS
#define PRISM_PERF_SHARED_SENDS 1
#endif
#ifndef PRISM_PERF_FADE_RESUME
#define PRISM_PERF_FADE_RESUME 2
#endif
#if PRISM_PERF_FADE_RESUME == 2
extern int prism_fade_resume_safe;
#endif
#ifndef PRISM_PERF_SHARED_RINGS
#define PRISM_PERF_SHARED_RINGS 0
#endif
#ifndef PRISM_PERF_MOOG_REGS
#define PRISM_PERF_MOOG_REGS 1
#endif
#ifndef PRISM_PERF_SIX_SPLIT
#define PRISM_PERF_SIX_SPLIT 0
#endif
#ifndef PRISM_PERF_DENSE_XIP
#define PRISM_PERF_DENSE_XIP 0
#endif
