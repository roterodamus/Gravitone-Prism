<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Backlog

- M4 / Add ENV3 and ENV4 as selectable F1/F2 cutoff envelope sources alongside FILTER and AMP.
- M5 / Recheck the remaining pool when sizing the delay and reverb. M3 gives each voice filter and each F3 channel its own full-range Comb delay.
- M8 / Profile an oscillator-major uncoupled renderer, interpolated filter coefficients and optional 2× oversampling for high-index phase FM and hard distortion. Keep the M3 block guard until confirmed on hardware.
- M8 / Add explicit oscillator sync sources and independent oscillator pans. Preserve the existing hard-sync model, unison spread and routing behavior. Verify external sync aliasing and stereo filter memory cost before exposing these options.
