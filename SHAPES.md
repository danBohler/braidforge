# Shape Catalogue — BRAIDFORGE 1.0

## Reading the catalogue

IDs are the original numeric slots 0–60. There are **61 ID positions and 31 selectable shapes** in this build. No ID is renumbered. `Selectable` means the encoder and `RALL` can choose it; `Legacy snapshot` means it is still renderable only when an older saved record selects it; `Unavailable` means it is skipped and produces no replacement sound. ID 47 is an internal system path, not a user shape. `UNAV` means a snapshot's saved ID is not available in this firmware.

TIMBRE/COLOR values enter the engines through the shared 0–32767 macro range, with global CV, snapshot base and engine-specific smoothing. V/OCT and TRIG use the common audio path; an individual shape may use TRIG as sync or as a strike. It is an event, not a general sustained gate. The descriptions below reflect the current source, not a claim that every inherited Braids algorithm is unchanged from upstream.

## All IDs

| ID | Display name | Availability | Renderer / synthesis and musical character | TIMBRE | COLOR |
|---:|---|---|---|---|---|
| 0 | CSAW | Selectable | `RenderCSaw`; analog-style saw family with a pulse-derived component. | Main analog waveform parameter. | Auxiliary waveform parameter and pulse-oscillator pitch offset. |
| 1 | MORPH | Selectable | `RenderMorph`; crossfades triangle, saw, square and sine stages. | Selects/morphs the oscillator wave stages. | Low-pass cutoff and progressively blended overdrive. |
| 2 | SAW_SQUARE | Selectable | `RenderSawSquare`; variable saw mixed with square. | Main waveform/pulse-width parameter. | Saw-to-square balance. |
| 3 | FOLD | Selectable | `RenderSineTriangle`; sine/triangle voice with folding. | Fold amount. | Sine-to-triangle balance. |
| 4 | BUZZ | Retired / unavailable | Renderer removed; preserved numeric slot, no fallback. | — | — |
| 5 | SQUARE_SUB | Selectable | `RenderSub`; square oscillator mixed with a sub oscillator. | Main pulse-width parameter. | Sub level and octave; midpoint minimizes the sub blend. |
| 6 | SAW_SUB | Selectable | `RenderSub`; variable saw oscillator mixed with a sub oscillator. | Main variable-saw parameter. | Sub level and octave; midpoint minimizes the sub blend. |
| 7 | SQUARE_SYNC | Selectable | `RenderDualSync`; hard-synced square pair. | Sync-oscillator pitch offset. | Main/sync oscillator balance. |
| 8 | SAW_SYNC | Selectable | `RenderDualSync`; hard-synced saw pair. | Sync-oscillator pitch offset. | Main/sync oscillator balance. |
| 9 | TRIPLE_SAW | Selectable | `RenderTriple`; three saw oscillators. | First interval-table coordinate. | Second interval-table coordinate. |
| 10 | TRIPLE_SQUARE | Selectable | `RenderTriple`; three square oscillators. | First interval-table coordinate. | Second interval-table coordinate. |
| 11 | TRIPLE_TRIANGLE | Selectable | `RenderTriple`; three triangle oscillators. | First interval-table coordinate. | Second interval-table coordinate. |
| 12 | TRIPLE_SINE | Selectable | `RenderTriple`; three sine oscillators. | First interval-table coordinate. | Second interval-table coordinate. |
| 13 | TRIPLE_RING_MOD | Selectable | `RenderDigital`; three sine phases combined by ring modulation. | First modulator pitch offset. | Second modulator pitch offset. |
| 14 | SAW_SWARM | Selectable | `RenderDigital`; detuned saw swarm through a high-pass filter. | Oscillator spread/detune. | High-pass spectral shaping. |
| 15 | SAW_COMB | Selectable | `RenderSawComb`; saw through the digital comb path. | Comb pitch shift. | Bipolar comb resonance. |
| 16 | TOY | Unavailable | No active renderer in this build. | — | — |
| 17 | ZLPF | Legacy snapshot only | `RenderDigitalFilter`; low-pass digital filter family. Hidden from the encoder, but legacy snapshots can render it. | Filter/resonant peak pitch relative to V/OCT. | Filter blend/resonance. |
| 18 | ZDRV | Selectable | `RenderDigitalFilter`; resonant phase-distortion voice with approved ring modulation. | Bipolar resonant peak sweep around pitch. | Increases resonance emphasis/soft knee and linearly blends ring modulation at 1.618034× the fundamental; zero preserves the base voice. |
| 19 | ZBPF | Legacy snapshot only | `RenderDigitalFilter`; band-pass digital filter family. Hidden from the encoder, but legacy snapshots can render it. | Filter/resonant peak pitch relative to V/OCT. | Filter blend/resonance. |
| 20 | ZHPF | Legacy snapshot only | `RenderDigitalFilter`; high-pass digital filter family. Hidden from the encoder, but legacy snapshots can render it. | Filter/resonant peak pitch relative to V/OCT. | Filter blend/resonance. |
| 21 | VOSM | Unavailable | Renderer removed/unavailable; no fallback. | — | — |
| 22 | VOWL | Unavailable | Renderer removed/unavailable; no fallback. | — | — |
| 23 | VFOF | Unavailable | Renderer removed/unavailable; no fallback. | — | — |
| 24 | HARM | Selectable | `RenderHarmonics`; 12-partial additive spectrum. | Position of the primary spectral peak. | Spectral width and squared secondary-peak amount. |
| 25 | FM | Selectable | `RenderFm`; sine phase modulation. | Phase-modulation depth. | Modulator pitch/ratio. |
| 26 | FBFM | Selectable | `RenderFeedbackFm`; feedback phase modulation. | Feedback modulation depth. | Modulator pitch and high-register attenuation interaction. |
| 27 | WTFM | Selectable | `RenderChaoticFeedbackFm`; chaotic feedback phase modulation. | Chaotic phase-modulation depth. | Modulator pitch/ratio. |
| 28 | PLUK | Selectable | `RenderPlucked`; stochastic, lossy delay-line pluck. | Loss and delay-update probability. | Excitation width/position. |
| 29 | BOWD | Retired / unavailable | Renderer removed; preserved numeric slot, no fallback. | — | — |
| 30 | BLOW | Retired / unavailable | Renderer removed; preserved numeric slot, no fallback. | — | — |
| 31 | FLUT | Unavailable | Renderer is not linked in this build. | — | — |
| 32 | BELL | Selectable | `RenderStruckBell`; 11 inharmonic partials with individual decay. | Partial decay / damping. | Alternating partial pitch offsets. |
| 33 | DRUM | Selectable | `RenderStruckDrum`; six tuned partials with filtered-noise interaction. | Modal decay behavior. | Cutoff, harmonic gain and high-range noise-mode contribution. |
| 34 | KICK | Retired / unavailable | Renderer removed; preserved numeric slot, no fallback. | — | — |
| 35 | CYMB | Retired / unavailable | Renderer removed; preserved numeric slot, no fallback. | — | — |
| 36 | SNAR | Unavailable | Renderer is not linked in this build. | — | — |
| 37 | WTBL | Unavailable | Renderer retired; no fallback. | — | — |
| 38 | WMAP | Unavailable | Renderer retired; no fallback. | — | — |
| 39 | WLIN | Unavailable | Renderer retired; no fallback. | — | — |
| 40 | WTx4 | Selectable | `RenderWaveParaphonic`; four-voice wavetable/chord texture. This engine was kept unchanged for the approved release. | Interpolated wavetable selection. | Interpolated chord selection. |
| 41 | NOIS | Unavailable | Renderer retired; no fallback. | — | — |
| 42 | TWNQ | Unavailable | Renderer retired; no fallback. | — | — |
| 43 | CLKN | Unavailable | Renderer is not linked in this build. | — | — |
| 44 | CLOU | Unavailable | Renderer retired; no fallback. | — | — |
| 45 | PRTC | Unavailable | Renderer is not linked in this build. | — | — |
| 46 | QPSK | Unavailable | Renderer is not linked in this build. | — | — |
| 47 | ???? | Internal only | `RenderQuestionMark`; system/legacy internal path, not selectable or snapshot-playable. | Internal. | Internal. |
| 48 | INHR | Selectable | `InhrDsp`; five fixed-point partials with harmonic-to-metal ratio movement. | Moves partial ratios from harmonic toward non-integer metallic ratios. | Changes partial balance, decay and the envelope-derived sustain floor. |
| 49 | FMBS | Selectable | `FmbsDsp`; four-operator fixed-point FM voice with amplitude, modulation and click envelopes. | FM depth and ratio structure. | Changes envelope rates and sustain target. |
| 50 | 2XM | Selectable | `Vintage2xmDsp`; two band-limited oscillators, SEM-style state-variable filter and staged drive/folding. | PWM/detune, then progressively adds drive and fold in the upper range. | Filter coefficient/morph and SEM output character. |
| 51 | KSTR | Selectable | `StringQ15`; three integer Karplus–Strong voices, filtered-noise excitation, dispersion and two resonators. Internal enum name remains `PLK2`; display name is KSTR. | Excitation brightness/dispersion and upper-range fold. | String decay/damping, body and resonator balance. |
| 52 | EBSL | Retired / unavailable | Removed; preserved numeric slot, no fallback. | — | — |
| 53 | EBCM | Unavailable | Not implemented in this build. | — | — |
| 54 | EBIN | Retired / unavailable | Removed; preserved numeric slot, no fallback. | — | — |
| 55 | PKCL | Unavailable | Not implemented in this build. | — | — |
| 56 | PKMT | Unavailable | Not implemented in this build. | — | — |
| 57 | EBSM | Selectable | Three-root ADPCM sample voice with a resonant/filter-and-effects path. Trigger selects/restarts an articulation; pitch remains continuous during that playback. | Resonance, then acid and metallic emphasis. | Saturation, overdrive and fold. |
| 58 | UNAV | Reserved / unavailable | PMRF ID reserved; no renderer. Old snapshots remain intact and display `UNAV`. | — | — |
| 59 | BASM | Selectable | Six-operator fixed-point percussion voice with additive/metallic structures, noise and pitch-envelope behavior. | Operator weighting/ratios, noise and pitch-envelope regions. | Decay and related noise/pitch rates, drive and wet amount. The minimum nominal decay is 275 ms; this build has no indefinite gate sustain. |
| 60 | CURS | Selectable | One fixed-point spectral engine with Walsh, Fourier and Daubechies table modes. | Spectral center, width and structure. | Folding and the transition toward digital Edge. TRIG requests phase synchronization. |

## Trigger, CV and limits

V/OCT, TIMBRE CV and COLOR CV follow the common parameter path. TRIG is delivered as an edge/event; oscillators that accept sync reset phase, while struck, plucked, sample and percussion engines use it as an articulation event. There is no global continuous-gate contract. KSTR, BELL and some inherited engines also have shape-specific pitch-auto-trigger behavior. The exact dispatch is in `braids/braids.cc` and `braids/macro_oscillator.cc`.

The seven selectable BRAIDFORGE additions are INHR, FMBS, 2XM, KSTR, EBSM, BASM and CURS. ZDRV is an existing digital-filter ID with an approved BRAIDFORGE modification. Original renderer code and tables remain in the inherited tree where linked; the seven explicitly retired IDs are BUZZ, BOWD, BLOW, KICK, CYMB, EBSL and EBIN. Other unavailable legacy IDs remain reserved rather than being renumbered.

Detailed coefficient laws are implementation details and can change only with a reviewed DSP release. This catalogue describes the musical mapping and states, not numerical equivalence with any commercial instrument.
