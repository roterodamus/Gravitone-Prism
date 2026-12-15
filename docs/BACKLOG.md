<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Backlog

- M5 / Recheck the remaining pool when sizing the delay and reverb. M3 gives each voice filter and each F3 channel its own full-range Comb delay.
- M8 / Profile an oscillator-major uncoupled renderer, interpolated filter coefficients and optional 2× oversampling for high-index phase FM and hard distortion. Keep the M3 block guard until confirmed on hardware.
- M8 / Add explicit oscillator sync sources and independent oscillator pans. Preserve the existing hard-sync model, unison spread and routing behavior. Verify external sync aliasing and stereo filter memory cost before exposing these options.
- M8 / Profile finer update rates and interpolation for the M4 control matrix and per-note rather than shared pressure. M4 advances matrix LFOs once per 256-frame audio block and uses global phases above four active voices.
- M8 / Revisit reduced-rate delay bandwidth and time if memory permits, and profile the full M5 chain on hardware. Compressor uses manual makeup. Editable chain order remains a v2 option.
- M8 / Profile the first dry ramp at seven active voices. M5 and M5.3 each logged one xrun before the timing guard brought the limit down to six.
- M8 / Prototype lane-local phase sharing for equal-state, zero-detune FM 2OP and Formant copies. Require identical accumulated phase and feedback state, exact PCM through disqualification, and a matched six-copy FM-1 gain.
