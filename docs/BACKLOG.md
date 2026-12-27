<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Backlog

- Revisit FM and distortion oversampling only with a new approach. Previous spectral and timing results are in [the budget](BUDGET.md).
- M8 / Add explicit oscillator sync sources and independent oscillator pans. Preserve the existing hard-sync model, unison spread and routing behavior. Verify external sync aliasing and stereo filter memory cost before exposing these options.
- Modulation / Test selective smoothing on audible destinations. The four-step host trial added work with little change in boundary RMS. Lower-zone member pressure is already available through MPE.
- M8 / Revisit reduced-rate delay bandwidth and time if memory permits, and profile the full M5 chain on hardware. Compressor uses manual makeup. Editable chain order remains a v2 option.
- M8 / Prototype lane-local phase sharing for equal-state, zero-detune FM 2OP and Formant copies. Require identical accumulated phase and feedback state, exact PCM through disqualification, and a matched six-copy FM-1 gain.
- Performance macros / Add assignment feedback showing the destination, depth and audible range while editing.
- Sound design / Curate original MPE and macro performance patches, audition at six voices and publish separately.
- Repeat the dry seven/eight-note test after changes to voice admission. The latest burst passed.

- Full FX candidate — measure six-voice inline and Pipeline timing, verify the provisional Safe reserve and profile remaining F3, distortion and compressor work against the 25% device target. Check resonances and wet balance on hardware before promotion.
