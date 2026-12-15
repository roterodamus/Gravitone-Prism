<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Backlog

- Revisit FM and distortion oversampling only with a new approach. Previous spectral and timing results are in [the budget](BUDGET.md).
- M8 / Add explicit oscillator sync sources and independent oscillator pans. Preserve the existing hard-sync model, unison spread and routing behavior. Verify external sync aliasing and stereo filter memory cost before exposing these options.
- M8 / Profile finer update rates and interpolation for the M4 control matrix and per-note rather than shared pressure. M4 advances matrix LFOs once per 256-frame audio block and uses global phases above four active voices.
- M8 / Revisit reduced-rate delay bandwidth and time if memory permits, and profile the full M5 chain on hardware. Compressor uses manual makeup. Editable chain order remains a v2 option.
- M8 / Prototype lane-local phase sharing for equal-state, zero-detune FM 2OP and Formant copies. Require identical accumulated phase and feedback state, exact PCM through disqualification, and a matched six-copy FM-1 gain.
- Performance macros / Add assignment feedback showing the destination, depth and audible range while editing.
- Sound design / Curate original MPE and macro performance patches, audition at six voices and publish separately.
- Repeat the dry seven/eight-note test after changes to voice admission. The latest burst passed.
