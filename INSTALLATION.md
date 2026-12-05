# Installation and Recovery

## Choose an update route

For a normal update on the verified compatible Codex Modulex UBraids, use the **audio WAV updater**. It sends firmware through the module’s FM input and does not need an STM32 programmer. The v1.0.0 update was physically successful on the development module. The v1.0.1 candidate has passed offline decoding, but has not yet been physically installed or approved.

**Advanced service only:** ST-LINK/SWD programming and recovery are separate procedures. They can erase application flash if used incorrectly. Follow the [advanced SWD section](#advanced-swd-installation-and-recovery) only with a verified image, a full backup and a board-specific plan.

The v1.0.1 candidate audio updater is [`downloads/BRAIDFORGE-v1.0.1-audio-update.wav`](downloads/BRAIDFORGE-v1.0.1-audio-update.wav) (SHA-256 `55bba6c7598da8bd51cb8d1858b1da38b322cc002adf493889eef8509b637d06`). It is mono PCM, 16-bit, 48 kHz, and 87.376 seconds. It passed offline receiver validation, but has not been physically tested; use it for the user's hardware test on the verified Codex Modulex UBraids and report any issue. Play the original file as-is.

The [v1.0.0 audio updater](downloads/BRAIDFORGE-v1.0.0-audio-update.wav) (SHA-256 `5f7ee55a45bd10d5e1f9549ed9b0a37b1c5581fe95bc9159259b537d4e87de24`) remains the physically tested fallback.

This WAV was tested on the Codex Modulex UBraids only. BRAIDFORGE's 31-shape firmware image already omits the retired algorithms; an end user does not need to delete shapes before updating. Other Braids-format units may have different bootloaders, flash maps or hardware and are not confirmed compatible. Check [hardware compatibility](HARDWARE_COMPATIBILITY.md) before proceeding.

## Update through audio

![Connect one clean mono line output to the module FM input](docs/images/audio-connection.svg)

### Prepare the rack and playback

1. Make a backup of your module before its first update. Audio update preserves persistent data but is not a backup of it.
2. Power down the modular system. Disconnect ST-LINK, remove patches from the module and mute or disconnect monitors; the update signal is data, not a listening demo.
3. Use a single, unprocessed **line output** from an audio interface and patch it to the module’s **FM** input. Do not use a speaker output. Keep other system audio off this output.
4. Set the interface and playback device to **48 kHz**. Use the supplied mono WAV as-is. Disable EQ, compression, limiting, loudness normalisation, spatial effects, resampling, pitch/speed changes, fades and crossfades. Do not loop the file.

### Ableton Live

1. Set the audio interface sample rate to 48 kHz in Live’s Audio preferences.
2. Put the supplied WAV on an audio track and route that track to one physical line output connected to **FM**.
3. Turn **Warp off** for the clip. Disable track and master effects, automation, sends, fades and looping. Keep clip gain at its imported value; do not normalise or render/export a new file.
4. Start playback only after the module shows `RDY`. Play from the very beginning through the end without stopping or moving the playhead.

Other players are fine if they play the original WAV at 48 kHz without effects, normalisation, crossfade, speed/pitch adjustment, looping or sample-rate conversion. If the player cannot guarantee that, use a DAW with these settings under your control.

### Enter the updater and send the WAV

1. Set **FINE to noon** and the **FM attenuverter fully positive**, around five o’clock.
2. Power up while holding the encoder. Keep holding until the updater is ready. The display shows `RDY` with an animated first character. If it does not, stop and power down; do not start playback.
3. Start the WAV from its beginning and let the complete file play once. Do not touch the encoder, controls or patch cable during reception.
4. Watch the received-page counter advance. For the v1.0.1 candidate it reaches **106 pages**; this is the number of received update pages, not their physical flash page IDs.
5. After the file ends, wait for the module to finish and start the application. Then check normal startup and a familiar sound at low volume.

![The updater waits at RDY, then the received-page count advances to the end](docs/images/audio-update-display.svg)

### Updater messages and recovery

| Display | Meaning | What to do |
|---|---|---|
| `RDY` | Ready to receive the update. | Start the matching WAV from its beginning. |
| `SYN` | The receiver lost or could not establish synchronisation. | Stop playback; check the direct FM connection and clean playback path. |
| `CRC` | A received packet failed its checksum. | Stop playback; check the WAV and signal path before retrying. |
| `OVF` | The receiver buffer overflowed. | Stop playback; remove interruptions or extra processing and retry only after checking the setup. |

If an error appears, stop playback and note the exact message. After correcting the cause, click the encoder once to re-arm reception and replay the **whole WAV from the beginning**. Never resume from an intermediate point. If an update is interrupted, the application may be incomplete; stay in the updater and use a separately verified recovery plan if a complete retry is not possible. Do not assume the previous application will still start.

Success means the complete page count was received, playback ended normally, and the module started BRAIDFORGE. Reinstalling the same image may leave the same firmware hash, so an unchanged hash alone does not prove that the transfer happened; observe page reception and completion.

## Presets, calibration and updates

The update WAV carries the application image only. It does not contain personal presets. A normal compatible update preserves valid snapshots, preferences and calibration; it does not ask you to press `SAVE`. See [USER_GUIDE.md](USER_GUIDE.md) for the preset workflow.

There is no “clear all presets” command in the UI. Do not erase storage to fix a normal update. An optional development-unit, preset-only cleanup is documented below as a separate maintenance operation; it is not part of firmware installation and has not been physically validated by the v1.0.1 candidate.

### Optional preset-only maintenance

This operation is for a specifically verified development unit, not a normal user update. It requires a separate explicit authorisation and two matching full-flash backups. Validate the board’s current storage layout first. Only snapshot pages **125 and 127** may be erased (`0x0801F400–0x0801F7FF` and `0x0801FC00–0x0801FFFF`). Pages 124 and 126 contain preferences and calibration. Require a complete double readback proving the two snapshot pages are erased and every other flash byte and Option Byte is unchanged before restarting. No cleanup is performed by the installer or at boot.

## Advanced SWD installation and recovery

This is a service procedure for a board whose exact STM32, bootloader, page map and storage regions are known. Prefer the WAV route for normal updates. **Never use mass erase, general unlock/unprotect, or an Option Byte operation.**

For the tested STM32F103CBT6, the application base is `0x08004000` (page 16), with 1 KiB pages. The validated application window is pages **16–122**, ending at `0x0801EBFF`. Preserve bootloader pages **0–15**, page **123**, settings/calibration pages **124/126**, snapshot pages **125/127**, and Option Bytes.

Before writing, verify device identity/protection and the approved BIN hash. Make two complete 128 KiB flash reads and require identical hashes. Keep both backups and logs outside the source checkout. Derive the exact expected full-flash image from the fresh backup, replacing only authorised application bytes and accounting for explicitly authorised erased application pages.

Keep the core halted in one persistent programming session until verification is complete. Erase only the individually authorised application pages, program the BIN at the application base, then read the complete flash twice. Both reads must equal the expected image. Check all protected pages and Option Bytes against the pre-write records. Permit startup only after those checks pass.

### Recovery after an SWD failure

If a write or verification fails, stop and retain logs plus fresh reads. Determine the actual device state before any further operation. Recovery requires a verified full backup and a separate explicit authorisation; restore only the authorised application region and verify the full image before startup. Do not write a full-device dump over the module and do not chain recovery attempts automatically.

Application BIN hashes identify firmware bytes. Full-flash hashes belong to one physical module and include its own settings and presets, so they are not interchangeable between units.

Reference: [original Braids audio-update procedure](https://pichenettes.github.io/mutable-instruments-documentation/modules/braids/manual/).
