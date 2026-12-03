# BRAIDFORGE 1.0 User Guide

## Playing

The normal sound inputs are V/OCT pitch, TIMBRE, COLOR and an external trigger input. The first two control jacks feed the two macro parameters; pitch and the fourth ADC input are handled by the global pitch/meta settings. Input calibration and pitch-range preferences affect the exact response. TRIG is an event/edge used by the selected engine for articulation or phase synchronization. It is not a continuous gate input to every engine. A held V/OCT note alone does not make every percussive voice sustain.

TIMBRE and COLOR are macro controls, not universal physical quantities. Their roles differ by shape; consult [SHAPES.md](SHAPES.md). CV follows the same parameter path as the panel controls. Some engines smooth or quantize parameter changes internally.

## Encoder and display

- A press shorter than 800 ms is a click; holding for at least 800 ms is a long click.
- After the startup display, turn the encoder to choose one of four carousel items: `PRST`, `SHAP`, `SAVE`, or `PREF`. Click to enter. A long click on the carousel returns to its first item.
- In a value editor, turn to change the value and click to return to the menu. A long click does not act as a general “back” command in every editor.
- `SHAP` edits the current shape. Unavailable IDs are skipped. When editing an active snapshot, the edit changes that working snapshot; it does not rewrite the global shape setting.
- `PREF` opens global settings. `CURS` selects Walsh (`WLSH`), Fourier (`FOUR`) or Daubechies (`DAUB`) mode for CURS. This mode is UI-only and is not stored in a snapshot or persisted across power cycles by the current settings writer.

## Preset snapshots

The carousel's `PRST` item opens the snapshot browser. Turn to move through `PR01`–`PR64`; the display alternates between the slot number and its shape name. Click a valid slot to load it. An empty slot can be selected as a destination for a new working sound. Long click exits the browser.

`SAVE` opens a destination-slot selector. Click to proceed to the confirmation display; turn to choose `YES` or `NO`, then click to confirm. A successful save stores the snapshot record in the dedicated snapshot banks. `BUSY`, `FAIL`, `UNC`, `SPIF`/`HOLD` and `FPEC` are status or fault displays, not preset names. Do not remove power during a save operation.

Snapshot format v1 holds 64 records. Each record stores shape ID, TIMBRE, COLOR and a name of up to ten characters. Stable numeric IDs are preserved. If a record references a shape that is unavailable in this build, the browser shows `UNAV`; the record is not silently mapped to a different engine.

Global preferences are distinct from snapshots. This firmware can read the validated global settings banks, but the current `Settings::Save()` implementation reports saving as unavailable. Treat preference edits, reset and calibration changes as session-only unless a later firmware explicitly enables and validates their persistent writer. Do not confuse this limitation with snapshot saving.

## Randomization

From `SHAP`, long click enters the randomizer. Turn to choose:

- `RONE`: keep the active shape and randomize TIMBRE and COLOR.
- `RALL`: choose from selectable shapes and randomize TIMBRE and COLOR.

The display alternates the mode label with the active shape name every second. Click applies a randomization; long click returns to the shape editor. The random seed is initialized from runtime state and control readings; it is not cryptographic or persistent.

## Preferences

The available menu includes oscillator shape, CURS mode, META modulation, resolution, sample rate, trigger source and delay, pitch range and octave, VCO flatten/drift, signature, brightness, calibration, CV test, marquee and version/reset. Some inherited settings are not exposed in the menu. The actual setting names and value ranges are defined in `braids/settings.cc`.

- META applies shape modulation only across the original shape range; it does not scan the added BRAIDFORGE IDs.
- AUTO trigger behavior depends on the selected shape and settings. It is not equivalent to a continuous gate.
- The CV tester is a display utility. Calibration/reset actions can report storage unavailable in this build; no successful write should be assumed.
- The marquee editor changes the in-memory text, but global preference writes are currently unavailable.

## Audio and unavailable shapes

The selector and `RALL` only include selectable shapes. IDs are never renumbered. A legacy snapshot may display `UNAV` if its shape is absent; the firmware does not substitute another engine. Three original digital filter shapes (IDs 17, 19 and 20) remain renderable from legacy snapshots but are hidden from the normal selector.

## Before changing persistent data

The `SAVE` action writes snapshot storage. Back up the module's persistent settings/snapshot pages before firmware maintenance, and use only the verified procedure in [INSTALLATION.md](INSTALLATION.md). Never use a firmware installer as a way to alter presets.
