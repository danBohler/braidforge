# BRAIDFORGE User Guide

This guide describes the v1.0.1 candidate. The firmware and preset workflow passed offline checks; physical approval of v1.0.1 is still pending. The v1.0.0 baseline and its audio update were tried successfully on the development Codex Modulex UBraids.

## Getting started

### Make a basic patch

1. Connect a sequencer or keyboard pitch CV to **V/OCT**.
2. Connect **AUDIO OUT** to a mixer or audio interface input. Start with the mixer level low.
3. Select a voice from `SHAP` (see [Encoder and navigation](#encoder-and-navigation)).
4. Play a few notes. Turn the panel **TIMBRE** and **COLOR** controls to explore the selected voice.
5. Patch envelopes, LFOs or stepped CV into the matching **TIMBRE CV** and **COLOR CV** inputs to animate the sound.
6. Use **TRIG** for a pluck, percussion strike or phase reset when the selected voice responds to it.

### Controls and connections

| Label | What it does |
|---|---|
| **V/OCT** | Pitch CV input. Calibrate the module and set its pitch-range preference for your system. |
| **FM** | Frequency modulation input. The amount and musical result depend on the current settings and voice. |
| **TIMBRE CV** | CV for the selected shape’s TIMBRE macro. |
| **COLOR CV** | CV for its COLOR macro. |
| **TRIG** | Trigger/event input. A voice may use it to start an articulation or synchronise phase; it is not a universal gate input. |
| **TIMBRE / COLOR knobs** | Manual macro controls. Each voice maps them differently; see [SHAPES.md](SHAPES.md). |
| **FINE** | Fine pitch adjustment. It also has a specific position during the audio update procedure. |
| **AUDIO OUT** | Main audio output. |
| **Encoder and display** | Navigate shapes, presets and preferences; the display shows the current page or selection. |

Keep CV within the range expected by your module. Calibration and pitch-range settings affect V/OCT tracking. Some voices smooth or quantise macro changes internally, so try both slow and stepped modulation.

## Encoder and navigation

![Turn, click and hold: the action depends on the current page](docs/images/encoder-gestures.svg)

The encoder is the only menu control. The firmware treats a **short click as a press shorter than 800 ms** and a **hold as 800 ms or longer**. Once a hold is recognised, releasing the encoder does not also send a click.

| Gesture | General meaning |
|---|---|
| Turn | Browse a list or change the value currently being edited. Lists may stop at their ends or wrap; each page behaves according to its job. |
| Short click | Enter, select, load, confirm or leave a value editor, depending on context. |
| Hold | Run a context-specific action. It is not a universal Back command. |

![Main pages and the most common routes through them](docs/images/menu-navigation.svg)

### Main pages

After the startup animation, turn through the four-page carousel:

| Display | Short click | Hold |
|---|---|---|
| `PRST` | Open the preset browser. | Return the carousel to `PRST`. |
| `SHAP` | Open shape selection. | No separate action on this page. |
| `SAVE` | Choose a save destination. | No separate action on this page. |
| `PREF` | Open the preference list. | No separate action on this page. |

The carousel wraps as you turn. The hold action on the carousel returns its selection to `PRST`.

### Shape selection and randomisation

1. Turn to `SHAP`, then click. The display shows the current shape name or a Braids waveform glyph.
2. Turn to move through the 31 available shapes. The sound changes as the selection changes.
3. Click to return to the main-page carousel.
4. To randomise, hold while in shape selection. The display alternates between `RONE`/`RALL` and the current shape name once per second.
5. Turn to choose a mode. Click to generate a result; click again for another. Hold to leave randomisation and return to shape selection.

`RONE` keeps the current shape and randomises TIMBRE/COLOR. `RALL` chooses an available shape as well. A random result is a working sound; use `SAVE` if you want to keep it.

### Preferences (`PREF`)

Turn through the actual entries in this build:

| Display | Meaning |
|---|---|
| `WAVE` | Shape selection (the same available shape list used by `SHAP`). |
| `CURS` | CURS mode: `WLSH`, `FOUR` or `DAUB`. This mode is not stored in a snapshot. |
| `META` | Inherited meta-modulation on/off. This scans the inherited shape range, not every added engine. |
| `BITS`, `RATE` | Resolution and sample-rate settings. |
| `TSRC`, `TDLY` | Trigger source (`EXT.` or `AUTO`) and trigger delay. |
| `RANG`, `OCTV` | Pitch range and octave. |
| `FLAT`, `DRFT`, `SIGN`, `BRIG` | Flatten, drift, signature and display brightness. |
| `CAL.` | Calibration entry. Hold to begin the C2/C4 calibration sequence. |
| CV display | Live CV tester; the display shows changing level glyphs. |
| Marquee text | User message editor. Hold to open the editor. |
| `v1.9` | Inherited version/reset entry. Hold invokes the reset action. |

There is no menu item labelled `MOD` in this build; `META` is the modulation-related menu entry. Turn to choose a preference. Click an editable entry to show its value, turn to change it, and click again to return to the preference list. A hold in an ordinary preference list returns to the main pages. A hold in a value editor is not a back action.

The preference writer is unavailable in this firmware build. Treat preference edits, CURS mode, marquee changes and calibration as session-only; do not rely on them being saved. The calibration and reset actions may end at `FAIL`/storage unavailable. A fully unconfigured module also needs valid board-specific settings/calibration before preset saving is enabled.

## Preset management

![Empty and saved slot labels](docs/images/preset-labels.svg)

There are 64 slots, numbered 01 through 64:

| Display | Meaning |
|---|---|
| `EM01`–`EM64` | Empty slot; no preset is stored there. |
| `PR01`–`PR64` | Stored preset. |
| `UNAV` | A stored legacy preset uses a shape unavailable in this firmware. It is not redirected to another sound. |

Completely erased preset banks show as 64 empty slots. The firmware does not fill or erase preset banks on boot. A successful firmware update preserves valid stored presets.

### Browse and load a preset

1. On the main pages, turn to `PRST` and click.
2. Turn to browse. A saved slot alternates between its `PRnn` label and its shape name; an empty slot stays visibly `EMnn`. Turning alone does **not** load a preset.
3. Click a `PRnn` slot to load it immediately. There is no second confirmation. The browser stays open.
4. Hold to leave the browser and return to the main pages.

The browser starts at the active stored preset when possible, otherwise at the first playable preset or slot 01. It stops at 01 and 64 rather than wrapping. A loaded preset recalls its shape and macro values. Subsequent knob/CV movement changes the working sound, not the stored record. Loading another preset replaces unsaved changes without a separate warning.

### Start a sound in an empty slot

1. In `PRST`, turn to `EMnn` and click. The output mutes because an empty slot has no sound settings.
2. Hold to leave the browser. The main carousel returns at `PRST`.
3. Turn to `SHAP` and click, then turn to choose a shape. This starts an unsaved sound for the selected empty slot.
4. Play and adjust TIMBRE/COLOR. The slot remains labelled `EMnn` until a save succeeds.
5. Open `SAVE` and follow the save steps below.

You can also build a sound in `SHAP` first and choose an empty destination only when you are ready to save.

### Save a new preset or overwrite one

![Preset workflow from browsing through immediate loading, or destination selection and confirmation](docs/images/preset-workflow.svg)

1. On the main pages, turn to `SAVE` and click. The destination list opens. It starts at the active slot when there is one, otherwise at slot 01.
2. Turn to an `EMnn` destination for a new preset, or a `PRnn` destination to overwrite it. The list stops at 01 and 64.
3. Click. The confirmation display starts at `NO`.
4. Turn once to change `NO` to `YES`, then click to save. To cancel before the write, hold from the destination or confirmation page to return to the main pages. Clicking `NO` returns to destination selection.
5. Wait for `BUSY` to finish. A successful save returns to the main pages at `PRST`; reopen the browser to see the slot as `PRnn`.

Confirming `YES` on a `PRnn` destination overwrites that preset. There is no separate erase or undo. Do not remove power while `BUSY` is shown. Keep modulation steady when saving if you want predictable macro values.

The preset stores its shape, TIMBRE, COLOR and a short name. It does not store a recording of your CV/sequencer or every global preference. Power cycling preserves saved records, but does not automatically load one; open `PRST` and click the desired `PRnn` slot. CURS mode is not part of the snapshot.

Unsaved changes are tracked internally, but the four-character slot label has no separate dirty marker. A slot changes from `EMnn` to `PRnn` only after a successful save.

### Storage messages

- `FAIL`: save or storage operation failed.
- `UNC`: the result is uncertain; do not assume either copy is active.
- `NOBK`, `CNFL`, `BAD`: no usable bank, conflicting banks or damaged data. These are not empty slots and are never silently cleared.
- `SPIF`, `HOLD`, `FPEC`: storage/audio-interface fault indications.

Stop and note the message if one appears. There is no clear-all-presets command in the UI. Do not try to clean presets by repeatedly saving a basic sound or by resetting preferences. The optional [preset-only maintenance procedure](INSTALLATION.md#your-presets-stay-yours) is separate and needs a verified backup and explicit authorisation.

## Sound engines and patch ideas

See [SHAPES.md](SHAPES.md) for all 31 voices and their control mappings. CV follows the selected voice’s TIMBRE or COLOR macro; TRIG is voice-dependent.

- **INHR:** send a slow envelope to TIMBRE to move from harmonic to inharmonic partials; use stepped COLOR for changing partial balance.
- **FMBS:** sequence V/OCT and send triggers for bass notes or hits. Move TIMBRE to alter FM structure.
- **2XM:** patch V/OCT and slow TIMBRE CV for the move from SEM voice into drive/fold; use COLOR for filter character.
- **KSTR:** sequence pitch and trigger plucks. Modulate TIMBRE brightness and COLOR damping/resonator balance.
- **EBSM:** use pitch CV for bass lines and TRIG for new sample articulations. Accent COLOR for nonlinear weight.
- **BASM:** trigger individual hits; explore low TIMBRE for weight and high regions for metallic operators. COLOR shapes decay/drive character.
- **CURS:** select `WLSH`, `FOUR` or `DAUB` in `PREF` > `CURS`, then patch irregular triggers for phase sync. Mode is not snapshot-stored.
- **ZDRV:** hold TIMBRE where its resonant voice sits, then raise COLOR for the ring-modulated edge.

TRIG is an event input, not a universal held gate. For a sustained sound, check that the shape itself supports gate sustain; do not assume a long TRIG pulse will hold every engine.

## Troubleshooting

### I cannot find a shape

Open `SHAP` and turn through the list. Only 31 selectable shapes are shown; reserved IDs do not appear as silent placeholders. Legacy snapshots with unavailable shapes show `UNAV` and are not mapped to another engine.

### A preset appears empty

`EMnn` is intentionally empty. Clicking it selects the slot and mutes audio until you choose a shape. It does not load a default waveform. Select a shape, then save if you want to keep the sound.

### I clicked a preset but did not hear a change

Turning in the browser only previews the slot label/name. Click a playable `PRnn` to load it. An empty `EMnn` mutes; an `UNAV` legacy record cannot play in this firmware.

### My changes disappeared

Knob/CV changes are unsaved working edits. Loading another preset replaces them. Save to a `PRnn` or `EMnn` destination and confirm `YES` to keep them across power cycles.

### I cannot exit a page

Check the context: click leaves a value editor; hold leaves the preset browser; click leaves shape selection; hold from randomisation returns to shape selection; and a hold from the ordinary preference list returns to the main pages. A hold in an ordinary value editor has no back action.

### A save shows an error

Do not power-cycle during `BUSY`. Record the exact message (`FAIL`, `UNC`, `NOBK`, `CNFL`, `BAD`, `SPIF`, `HOLD` or `FPEC`) and stop making storage changes. Never respond by mass-erasing flash.

## Firmware updates

For the normal compatible update, use the [audio-update guide](INSTALLATION.md#update-through-audio). It explains the FM connection, playback setup, `RDY`, page progress and recovery. SWD is a separate advanced service method. An update does not require `SAVE` and should preserve valid presets.
