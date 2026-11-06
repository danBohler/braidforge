#!/usr/bin/env python3
"""Fail-closed 07B2 application-only update for one verified microBraids Rev 2.

Default invocation performs offline preflight only. --execute needs an explicit
plan, its exact full-flash SHA-256, two fresh readbacks, and an operator gate.
This script never attempts recovery or retries a failed programmer operation.
"""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from prepare_installation import audit_application


PACKAGE = Path("/home/bohler/backups/microbraids-revision-07b2-20261104")
CLI = Path("/home/bohler/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI")
CLI_SHA = "d22c0b492f22e43b29f4e53379ae2cd95a527210d9675f081bd65966d661b81a"
FLASH_SIZE = 128 * 1024
PAGE_SIZE = 1024
APP_FIRST = 16
APP_START = 0x4000
STORAGE_START = 0x1F000
BASELINE_SHA = "0057003e259dd15bd755040b04e42b13fb3ba466cf972d49fb60a74c5bb152de"
BIN_SHA = "efe410e8d810de33043668d139fbf23f9aedea002fd8040f48e9faf1a726f3b9"
FINAL_SHA = {
    112: "e06b25d201a5d13b795f4d36f9eb709f18e70d3b886d2bdfd30909fb0cee73df",
    113: "aa27c9fa1be7d38a56943554cb9a94ec04ea9563a3f5556a866c32bfc51eb6e8",
}
ERASED_SHA = {
    112: "7c270f6561761e2508f8198e12974c9dd66dbccaefc5e72eaa4e0374880ebc5b",
    113: "7486a43beb53684ff1bb84cb9d8ccbf384fec3016e31cf92fa4068e292fb6717",
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, reason):
    if not condition:
        raise ValueError("STOP: " + reason)


def checked_file(path, size=None, expected_sha=None):
    data = path.read_bytes()
    if size is not None:
        require(len(data) == size, "%s: tamaño inesperado" % path)
    if expected_sha is not None:
        require(digest(data) == expected_sha, "%s: SHA-256 inesperado" % path)
    return data


def preflight(last_sector):
    manifest = json.loads((PACKAGE / "manifest.json").read_text())
    for name, info in manifest["files"].items():
        checked_file(PACKAGE / name, info["size"], info["sha256"])
    before = checked_file(PACKAGE / "flash.before.bin", FLASH_SIZE, BASELINE_SHA)
    app = checked_file(PACKAGE / "braids.bin", expected_sha=BIN_SHA)
    audit = audit_application(PACKAGE / "braids.elf", PACKAGE / "braids.bin")
    require(audit == manifest["application"], "auditoría ELF/BIN distinta del manifiesto")
    require(manifest["stages"]["before"] == BASELINE_SHA and
            manifest["stages"]["programmed"] == FINAL_SHA[113],
            "manifiesto 07B2 inesperado")
    require(len(app) == 98568 and
            (APP_START + len(app) - 1) // PAGE_SIZE == 112 and
            APP_START + len(app) <= STORAGE_START,
            "BIN ya no termina en el sector 112")
    require(last_sector in FINAL_SHA and last_sector < 124,
            "límite de borrado no autorizado")
    erase_end = (last_sector + 1) * PAGE_SIZE
    erased = bytearray(before)
    erased[APP_START:erase_end] = b"\xff" * (erase_end - APP_START)
    expected = bytearray(erased)
    expected[APP_START:APP_START + len(app)] = app
    require(digest(erased) == ERASED_SHA[last_sector] and
            digest(expected) == FINAL_SHA[last_sector],
            "cálculo de imágenes no coincide con los hashes fijados")
    require(expected[:APP_START] == before[:APP_START] and
            expected[STORAGE_START:] == before[STORAGE_START:],
            "bootloader o almacenamiento alterados")
    require(expected[erase_end:STORAGE_START] == before[erase_end:STORAGE_START],
            "algún sector fuera del plan sería alterado")
    return before, bytes(erased), bytes(expected)


def compare_flash(path, expected, label):
    actual = checked_file(path, FLASH_SIZE)
    if actual != expected:
        offset = next(i for i in range(FLASH_SIZE) if actual[i] != expected[i])
        raise ValueError("STOP: %s difiere en 0x%08X (%02X != %02X)" %
                         (label, 0x08000000 + offset,
                          actual[offset], expected[offset]))
    print("PASS %-14s %s" % (label, digest(actual)), flush=True)


def run_cli(arguments, log_path):
    # The only gateway to hardware; never called during offline preflight.
    command = [str(CLI), "-c", "port=SWD", "mode=UR"] + arguments
    result = subprocess.run(command, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, universal_newlines=True)
    log_path.write_text(result.stdout)
    require(result.returncode == 0, "STM32CubeProgrammer falló: %s (ver %s)" %
            (" ".join(arguments), log_path))
    return result.stdout


def read_flash(output, log_path, expected, label):
    require(not output.exists(), "se rechaza sobrescribir %s" % output)
    run_cli(["-r", "0x08000000", "0x20000", str(output)], log_path)
    compare_flash(output, expected, label)


def execute(last_sector, approved_sha, output_dir, before, erased, final):
    require(approved_sha == FINAL_SHA[last_sector],
            "hash final aprobado no corresponde al plan de borrado")
    require(output_dir is not None and not output_dir.exists(),
            "se necesita un directorio nuevo para lecturas")
    require(CLI.is_file(), "STM32CubeProgrammer no está en la ruta fijada")
    checked_file(CLI, expected_sha=CLI_SHA)
    output_dir.mkdir(parents=True, mode=0o700)
    # Option Bytes are displayed only. Their output is retained for review.
    options = run_cli(["-ob", "displ"], output_dir / "options.before.log")
    print(options, flush=True)
    read_flash(output_dir / "before_a.bin", output_dir / "before_a.log", before, "before A")
    read_flash(output_dir / "before_b.bin", output_dir / "before_b.log", before, "before B")
    require((output_dir / "before_a.bin").read_bytes() ==
            (output_dir / "before_b.bin").read_bytes(),
            "las dos lecturas iniciales difieren")
    # A single conscious gate after the two complete, byte-identical dumps.
    require(sys.stdin.isatty(), "se exige confirmación local interactiva")
    print("Comprueba Device ID 0x410, 128 KiB, RDP/WRP OFF, alimentación estable")
    answer = input("Para autorizar el borrado selectivo 16-%d escribe REV2-07B2-%d: " %
                   (last_sector, last_sector))
    require(answer == "REV2-07B2-%d" % last_sector,
            "confirmación local rechazada")
    sectors = [str(i) for i in range(APP_FIRST, last_sector + 1)]
    require(sectors[0] == "16" and sectors[-1] == str(last_sector) and
            all(int(s) < 124 for s in sectors), "lista de sectores peligrosa")
    run_cli(["-e"] + sectors, output_dir / "erase.log")
    read_flash(output_dir / "erased.bin", output_dir / "erased.log", erased, "erased")
    run_cli(["--skipErase", "-w", str(PACKAGE / "braids.bin"),
             "0x08004000", "-v"], output_dir / "program.log")
    read_flash(output_dir / "final_a.bin", output_dir / "final_a.log", final, "final A")
    read_flash(output_dir / "final_b.bin", output_dir / "final_b.log", final, "final B")
    require((output_dir / "final_a.bin").read_bytes() ==
            (output_dir / "final_b.bin").read_bytes(),
            "las dos lecturas finales difieren")
    options_after = run_cli(["-ob", "displ"], output_dir / "options.after.log")
    require(options_after == options,
            "la salida de Option Bytes cambió; revisar logs y detenerse")
    print("PASS imagen completa; revisar options.before/after.log antes de encender")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--last-sector", type=int, choices=(112, 113), default=112)
    parser.add_argument("--execute", action="store_true")
    parser.add_argument("--approved-final-sha")
    parser.add_argument("--readbacks", type=Path)
    args = parser.parse_args()
    try:
        before, erased, final = preflight(args.last_sector)
        print("Plan: borrar exclusivamente sectores 16-%d; BIN %d B; fin 0x%08X" %
              (args.last_sector, (PACKAGE / "braids.bin").stat().st_size,
               0x08004000 + (PACKAGE / "braids.bin").stat().st_size))
        print("FLASH antes %s; tras borrado %s; final %s" %
              (digest(before), digest(erased), digest(final)))
        if args.execute:
            execute(args.last_sector, args.approved_final_sha, args.readbacks,
                    before, erased, final)
        else:
            require(args.approved_final_sha is None and args.readbacks is None,
                    "--approved-final-sha y --readbacks requieren --execute")
            print("PREFLIGHT OFFLINE PASS: no se ha invocado STM32CubeProgrammer")
    except (OSError, ValueError, KeyboardInterrupt) as exc:
        parser.exit(2, str(exc) + "\n")


if __name__ == "__main__":
    main()
