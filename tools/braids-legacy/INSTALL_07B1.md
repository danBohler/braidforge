# 07B.1 — Primera instalación manual de microBraids Rev 2

**Estado:** paquete preparado offline. Ninguna orden de este documento se ha
ejecutado sobre el STM32 durante 07B.1. Las líneas marcadas `FLASH` borran o
programan memoria y solo se usarán en una intervención posterior autorizada.
No usar `upload_jtag`, mass erase, actualización por audio, ELF directo, cambio
de Option Bytes ni comandos de desbloqueo. No conectar el ATmega.

## Paquete congelado y condiciones de entrada

Paquete: `/home/bohler/backups/microbraids-install-07b1-20261104`.
Aplicación: `braids.bin`, **95.176 bytes**, SHA-256
`22e8b5dcd53c054f353b339762a7570765316a6c3bf5c212855c8fcca066b0d8`.
Base `0x08004000`, último byte `0x0801B3C7`, límite `0x0801F000`.
Páginas de aplicación que se borran: **16–108 inclusive** (93 páginas). El
último borrado deja 56 bytes `0xFF` después del BIN. Las páginas 109–123 se
conservan tal como estaban; la verificación las compara con el respaldo.

La aplicación se recompiló desde los fuentes actuales con GCC ARM 4.8.3 y
`-B -o braids/resources.cc -o braids/resources.h`: esto reconstruye los objetos
y el enlace conservando los dos recursos ya generados. `make -B` sin esas dos
exclusiones intentó regenerar recursos y falló porque el contenedor no contiene
NumPy. No se cambió código del firmware para superar ese fallo. El nuevo BIN
coincidió byte a byte con el medido en 07A.1. PLK2 reside solo en `prototypes/`
y no está enlazado; SAVE físico permanece fuera del ELF de aplicación.

Comando de compilación usado desde la raíz del repositorio (solo host):

```sh
docker run --rm --network none --user "$(id -u):$(id -g)" -v "$PWD:/src" \
  braids-arm-audit:4.8.3 sh -c \
  'make -B -o braids/resources.cc -o braids/resources.h -f braids/makefile TOOLCHAIN_PATH=/opt/arm-4.8.3/ build/braids/braids.elf build/braids/braids.bin'
```

Originales A y B: 131.072 bytes cada uno, SHA-256 idéntico
`be3d4c4efe4dd636a039a04ea26a943acb52a6161f0c54eec45a0c7dba1c55c5`.
El registro antiguo seleccionado es el 16, en `0x0801F640`. Los 96 bytes
originales están en `settings.bin` (SHA-256
`5395b4c02ff12eba6c78d6beb33912ef24c7d6badcedbcbe4a10a11f28b4984f`);
sus bytes 20–39 de calibración tienen SHA-256
`a7767164d395a1d8552d64c86f3a80a0f0ba9a20aefbd626281817077e09de60`.

`package_manifest.json` enumera tamaño y SHA-256 de los demás archivos y
el SHA-256 de cada una de las 17 imágenes esperadas de Flash completa. La
imagen final `flash.expected.bin` mide 131.072 bytes y tiene SHA-256
`0057003e259dd15bd755040b04e42b13fb3ba466cf972d49fb60a74c5bb152de`.
La región final de almacenamiento `storage.expected.bin` mide 4.096 bytes y
tiene SHA-256 `b668a3d4b66ac1ccedc9b62e3fb53e7210dbda1b0ac8f42482e8506f7f752231`.

| Archivo de 1.024 bytes | SHA-256 |
| --- | --- |
| `global_a.stage.bin` | `f2e8cd6df4b949b6a04a5662c2fe7247bdf37cd1cc9c4e9cd0878d2911161cee` |
| `global_a.expected.bin` | `c106f0c44318cbd8b4134bc54a22197d7115a557e4e266628c30627a4bff79aa` |
| `global_b.stage.bin` | `5780620e0da04b75d8652d8f47043af94e42df3b25f9352388195210257d9988` |
| `global_b.expected.bin` | `92ceded48c9121901f0ce954d2c1c2c60bcb3b548d47c8753d21850bfc431014` |
| `snapshot_a.stage.bin` | `421b4672f248e8289370ac263e292cebd05dbb0c6b4839a7efe8d7ad04269a7c` |
| `snapshot_a.expected.bin` | `431d5824b91adf920dc17a57731eab321b8010e3a87fd7ca7d7202d7d9b8bd81` |
| `snapshot_b.stage.bin` | `ffd82a68c61f5eb8ff28586e9af41464894fcc17d4ed0939c5a32558ee338aea` |
| `snapshot_b.expected.bin` | `b6b759b1dd147a0e6b7801a25e9fd95ed5f228b42e142a0764af2e99d2c163c7` |

Los artefactos auxiliares del paquete tienen estos SHA-256: `braids.elf`
`1b4c527bcf7e0944f8a52304e480898166454057090f95ace1fd74e0d26a5774`,
`braids.map`
`f0376b895f516e48344ab25de5c81d5e9aec0ba282b6778b5c7561ba76c1f588`,
`manifest.json`
`0ed270e38a296b3702f6263449d1cd5e53af38934a99cd006d15f9851b947aa3`
y `package_manifest.json`
`08ea05f20165b80d77c29c0a755d96f3cc2d0f379aa6c12f7c4f39acc2ade856`.

Antes de comenzar, comprobar otra vez la unidad y su cableado, Device ID
`0x410`, 128 KiB, RDP/WRP desactivados, dos respaldos intactos, alimentación
estable y hashes del paquete. Detenerse si cualquier dato difiere. Conservar
ambos respaldos sin modificarlos y no permitir un arranque normal entre una
etapa fallida y su diagnóstico.

## Preparación de la sesión manual futura

Las órdenes siguientes **no se han ejecutado**. Las órdenes `-ob displ` y `-r`
son de lectura; `-e`, `-w` y `-w16` **modifican FLASH**. Ejecutar una etapa cada
vez. La función `check_stage` vuelve a leer **los 128 KiB** y sale con error
ante cualquier byte inesperado, incluido el bootloader. Requiere una lectura
real nueva; `-v` por sí solo no comprueba páginas ajenas a la escritura.

```sh
set -e
CLI=/home/bohler/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI
PKG=/home/bohler/backups/microbraids-install-07b1-20261104
ORIG=/home/bohler/backups/microbraids-original/flash_original_A.bin
VERIFY=/home/bohler/proyectos/braids-presets/tools/braids-legacy/verify_install_07b1.py
READS=/home/bohler/backups/microbraids-install-readbacks-07b1
mkdir -p "$READS"
python3 -B "$VERIFY" check "$PKG" "$ORIG" original \
  /home/bohler/backups/microbraids-original/flash_original_B.bin
check_stage() {
  stage="$1"
  test ! -e "$READS/$stage.bin" || { echo "STOP: lectura ya existe: $stage" >&2; return 2; }
  "$CLI" -c port=SWD mode=UR -r 0x08000000 0x20000 "$READS/$stage.bin"
  python3 -B "$VERIFY" check "$PKG" "$ORIG" "$stage" "$READS/$stage.bin"
}

"$CLI" -c port=SWD mode=UR -ob displ
check_stage original
```

**Parar** si WRP/RDP no coinciden con lo observado, si la lectura original no
produce `PASS`, si el identificador/tamaño no corresponde o si el programador
propone modificar Option Bytes. Cada bloque posterior requiere `PASS` en su
última línea antes de copiar el siguiente. En zsh, `{16..108}` expande los 93
códigos de sector; comprobar visualmente el registro de CubeProgrammer.

## Etapa 1: aplicación primero

```sh
# FLASH: borrar exclusivamente sectores 16–108.
"$CLI" -c port=SWD mode=UR -e {16..108}
check_stage application_erased

# FLASH: --skipErase evita un segundo borrado implícito.
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/braids.bin" 0x08004000 -v
check_stage application
```

Si se interrumpe esta etapa, la configuración antigua y el registro 16 siguen
intactos. Restaurar selectivamente la aplicación desde el respaldo antes de
continuar o completar y verificar el BIN nuevo. **No migrar almacenamiento
hasta que `application` pase.**

## Etapas 2–5: páginas de almacenamiento

La imagen `stage` deja la marca de confirmación a `0xFFFF`. Programar `0xA55A`
con `-w16` solo después de comparar los 128 KiB completos. `-w` ordinario sin
`--skipErase` está prohibido: podría borrar la página que acaba de validarse.

```sh
# FLASH: Global A, sector 124. El registro antiguo 16 permanece en F400.
"$CLI" -c port=SWD mode=UR -e 124
check_stage global_a_erased
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/global_a.stage.bin" 0x0801F000 -v
check_stage global_a_stage
"$CLI" -c port=SWD mode=UR -w16 0x0801F078 0xA55A
check_stage global_a_commit

# FLASH: Global B, sector 126. Verificar la segunda copia antes de tocar F400.
"$CLI" -c port=SWD mode=UR -e 126
check_stage global_b_erased
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/global_b.stage.bin" 0x0801F800 -v
check_stage global_b_stage
"$CLI" -c port=SWD mode=UR -w16 0x0801F878 0xA55A
check_stage global_b_commit

# FLASH: Snapshots A, sector 125. ESTE BORRADO DESTRUYE EL REGISTRO ANTIGUO 16.
"$CLI" -c port=SWD mode=UR -e 125
check_stage snapshot_a_erased
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/snapshot_a.stage.bin" 0x0801F400 -v
check_stage snapshot_a_stage
"$CLI" -c port=SWD mode=UR -w16 0x0801F7D8 0xA55A
check_stage snapshot_a_commit

# FLASH: Snapshots B, sector 127.
"$CLI" -c port=SWD mode=UR -e 127
check_stage snapshot_b_erased
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/snapshot_b.stage.bin" 0x0801FC00 -v
check_stage snapshot_b_stage
"$CLI" -c port=SWD mode=UR -w16 0x0801FFD8 0xA55A
check_stage snapshot_b_commit
```

Antes de F400, `global_a_commit` y `global_b_commit` deben haber pasado por
lectura completa. Tras F400, la recuperación automática usa las dos copias
globales; si alguna etapa falla, no repetir borrados sin una nueva lectura de
diagnóstico. Los bancos de snapshots están vacíos deliberadamente. SAVE físico
sigue deshabilitado y debe mostrar fallo, nunca éxito.

## Etapa 6: marcadores finales

Solo después de `snapshot_b_commit` y de validar ambos bancos globales y ambos
bancos de snapshots:

```sh
# FLASH: medias palabras finales; no borrar ninguna página.
"$CLI" -c port=SWD mode=UR -w16 0x0801F07A 0xA55A
check_stage complete_a
"$CLI" -c port=SWD mode=UR -w16 0x0801F87A 0xA55A
check_stage complete_b
```

`complete_b` exige coincidencia de los 128 KiB con `flash.expected.bin`, SHA
`0057003e259dd15bd755040b04e42b13fb3ba466cf972d49fb60a74c5bb152de`.
La comparación cubre el bootloader original, los bytes de aplicación, las
páginas 109–123 intactas, los cuatro bancos nuevos y la calibración. Volver a
mostrar Option Bytes **solo en modo lectura** y comprobar que no cambiaron.

## Corte, diagnóstico y restauración

Ante un corte o cualquier `FAIL`: **detenerse**. Leer otra vez 128 KiB bajo
reset, guardar el volcado sin sobrescribir respaldos, compararlo con las etapas
esperadas e identificar qué página está parcial. Una página a medio borrar o
programar no debe reutilizarse a ciegas. La aplicación puede mostrar `ERR`
durante la migración incompleta; no hace reparación automática. El modelo
offline de 07A.2 comprobó cortes en cada media palabra, pero no reproduce
fallos eléctricos reales.

Si se decide volver al original después de migrar F400, restaurar **primero**
el sector 125 desde el respaldo y verificarlo, luego 124, 126 y 127. Solo
después restaurar la aplicación original. Si solo falló la aplicación y el
almacenamiento sigue original, basta restaurar las páginas 16–108. No tocar el
bootloader ni Option Bytes.

Ejemplo documentado para restaurar **F400** desde el respaldo verificado:

```sh
dd if="$ORIG" of="$READS/original-sector-125.bin" bs=1024 skip=125 count=1 status=none
# FLASH: ejecutar solo tras diagnosticar y decidir la restauración.
"$CLI" -c port=SWD mode=UR -e 125
"$CLI" -c port=SWD mode=UR --skipErase -w "$READS/original-sector-125.bin" 0x0801F400 -v
"$CLI" -c port=SWD mode=UR -r 0x0801F400 0x400 "$READS/restored-sector-125.bin"
cmp "$READS/original-sector-125.bin" "$READS/restored-sector-125.bin"
```

Aplicar el mismo patrón a los sectores 124/F000, 126/F800 y 127/FC00, uno a
uno, verificando cada página. Para la aplicación antigua, extraer del respaldo
93 páginas desde el sector 16 **después de restaurar el almacenamiento**:

```sh
dd if="$ORIG" of="$READS/original-app-16-108.bin" bs=1024 skip=16 count=93 status=none
# FLASH: borrar y restaurar solo la aplicación original.
"$CLI" -c port=SWD mode=UR -e {16..108}
"$CLI" -c port=SWD mode=UR --skipErase -w "$READS/original-app-16-108.bin" 0x08004000 -v
"$CLI" -c port=SWD mode=UR -r 0x08000000 0x20000 "$READS/original-restaurado.bin"
cmp "$ORIG" "$READS/original-restaurado.bin"
sha256sum "$READS/original-restaurado.bin"
```

La recuperación concluye únicamente cuando el SHA-256 total vuelve a ser
`be3d4c4efe4dd636a039a04ea26a943acb52a6161f0c54eec45a0c7dba1c55c5`.
Si no se puede leer o verificar una copia, detenerse y conservar los datos
restantes; ninguna orden de este documento cambia RDP/WRP.

## Límite de la preparación

Las pruebas físicas previas confirmaron `-e 127`, `-w16` y `--skipErase` en la
unidad, con restauración posterior idéntica al original. No se ha ejecutado la
secuencia completa de 93 sectores ni se ha arrancado esta nueva aplicación en
el módulo. Cada comparación `PASS` es una condición de avance, no una garantía
de funcionamiento musical o analógico. El firmware del ATmega OLED permanece
intacto.
