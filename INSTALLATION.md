# Installation and Recovery

This procedure records the validated application-only workflow for the tested STM32F103-based µBraids. It is intended for a technically competent maintainer with ST-LINK/SWD access. Do not use a full-device erase or alter option bytes.

## Image and address

- Application base: `0x08004000` (flash page 16).
- BRAIDFORGE 1.0 image: 108,000 bytes; SHA-256 is in [the manifest](BRAIDFORGE_1_0_MANIFEST.json).
- The tested STM32 has 1 KiB flash pages. The validated application erase window is pages 16–122, one page at a time. Program only the image bytes starting at the application base. The image ends in page 121; page 122 is cleared as part of the application window so no stale application tail remains.
- Pages 0–15 contain the bootloader; page 123 is preserved; pages 124–127 contain global settings and snapshot storage. Option bytes are not part of this firmware update.

## Before writing

1. Confirm the target is the documented STM32F103 medium-density device and that ST-LINK can establish stable SWD communication.
2. Verify the BIN SHA-256 against the approved manifest.
3. Read the full 128 KiB flash twice into separate files. Require matching hashes and preserve both reads outside the source checkout.
4. Verify the rollback image and its hash. Record option bytes and the protected regions before the update.
5. Compute the expected complete-flash image from the fresh read, replacing only the application region and accounting for erased bytes in pages 16–122. Check all protected bytes before any write.
6. Use a tool/procedure that explicitly erases individual pages. Never use mass erase, generic unlock/unprotect, or an option-byte operation.

## Program and verify

1. Stop if device identity, backups, protection state, current-flash reads or expected-image calculations disagree.
2. Erase pages 16–122 individually using the previously validated OpenOCD/ST-LINK procedure. Program the 108,000-byte BIN at `0x08004000` only.
3. Read the full 128 KiB flash twice after programming. Require both reads to agree with the precomputed expected image, not merely with the application BIN hash.
4. Compare pages 0–15 and 123–127 and option bytes with the pre-write records. They must be unchanged.
5. Only after full readback passes, reset/boot the module and check display and audio.

The BIN hash identifies the application payload; it is not the hash of a particular module's complete flash. Complete-flash hashes are device-specific because settings and snapshots differ.

## Recovery

Keep the verified full backup and the known-good application rollback image. If any erase, program or verification step fails, stop and retain logs and fresh reads. Do not auto-recover by mass erase or chain another write attempt. Restore only after reviewing the actual flash state and using a separately confirmed, page-limited recovery procedure. Preserve pages 0–15, 123–127 and option bytes throughout.

## Do not

- Use `SAVE` or change presets as part of firmware installation.
- Erase all flash or write a full-flash image over the module.
- Change boot pins or option bytes as an installation shortcut.
- Treat a successful application readback as proof that settings, snapshots or bootloader were preserved; compare the protected regions explicitly.
- Use the archived revision-specific installers under the private history archive.
