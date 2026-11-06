# 07B2 — Revisión de aplicación µBraids Rev 2

**Preparado offline. No se ha conectado ni programado el STM32 en esta tarea.**
La primera prueba de SAVE físico requiere una nueva lectura completa antes de
permitir cualquier borrado. Este procedimiento actualiza solo la aplicación;
conserva intactos bootloader, bancos globales, snapshots y ATmega. El BIN
contiene FPEC y puede guardar snapshots solo tras YES y audio aparcado. La
seguridad temporal y analógica de SAVE sigue pendiente de medición física.

Paquete: `/home/bohler/backups/microbraids-revision-07b2-20261104`.
`manifest.json` contiene SHA-256 y tamaño de cada archivo. La imagen anterior
esperada tiene SHA-256
`0057003e259dd15bd755040b04e42b13fb3ba466cf972d49fb60a74c5bb152de`.
El nuevo `braids.bin` mide **98.568 B**, SHA-256
`efe410e8d810de33043668d139fbf23f9aedea002fd8040f48e9faf1a726f3b9`;
termina en `0x0801C107` (siguiente dirección `0x0801C108`). El hash esperado
de FLASH completa tras la actualización es
`aa27c9fa1be7d38a56943554cb9a94ec04ea9563a3f5556a866c32bfc51eb6e8`.
El verificador offline `verify_revision_07b2.py` comprueba ELF/BIN, límite de
aplicación, integridad del paquete y cada byte de una lectura de 128 KiB.

| Zona | Dirección | Sectores 1 KiB | Tratamiento |
| --- | --- | --- | --- |
| Bootloader | `0x08000000–0x08003FFF` | 0–15 | Solo verificar |
| Aplicación | `0x08004000–0x0801EFFF` | 16–123 | Borrado selectivo, programación BIN, verificación |
| Global A / snapshots A / Global B / snapshots B | `0x0801F000–0x0801FFFF` | 124–127 | Solo verificar |

El borrado de los 108 sectores de aplicación deja `0xFF` hasta `0x0801EFFF`.
El BIN comienza en `0x08004000`; el resto permanece borrado. No programar el
ELF directamente: contiene segmentos cuya dirección de carga no corresponde
a una actualización selectiva simple. No usar `upload_jtag`, actualización
por audio, mass erase, desbloqueo RDP, cambio de Option Bytes ni escritura
sin `--skipErase` tras el borrado selectivo.

## Sesión futura, pendiente de revisión y autorización

El bloque siguiente es **un borrador de procedimiento para ejecutar más
adelante**, no se ha ejecutado. Las líneas con `-e` y `-w` **modifican FLASH**.
Usar Bash en Ubuntu y una carpeta nueva de lecturas; `set -euo pipefail`
detiene la secuencia ante cualquier error. Comprobar visualmente el resultado
de `-ob displ`: Device ID `0x410`, 128 KiB, RDP/WRP desactivados. Si no se
confirma exactamente esta identificación, detenerse antes del bloque de
escritura. Registrar tensión de alimentación estable y no tocar el ATmega.

```bash
set -euo pipefail
CLI=/home/bohler/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI
PKG=/home/bohler/backups/microbraids-revision-07b2-20261104
VERIFY=/home/bohler/proyectos/braids-presets/tools/braids-legacy/verify_revision_07b2.py
READS=/home/bohler/backups/microbraids-revision-07b2-readbacks
test ! -e "$READS" || { echo 'STOP: carpeta de lecturas ya existe' >&2; exit 2; }
mkdir -m 700 "$READS"
read_flash() {
  test ! -e "$2" || { echo "STOP: lectura ya existe: $2" >&2; return 2; }
  "$CLI" -c port=SWD mode=UR -r 0x08000000 0x20000 "$2"
  python3 -B "$VERIFY" check --package "$PKG" --stage "$1" --readback "$2"
}

# SOLO LECTURA. Revisar manualmente ID, tamaño, RDP y WRP antes de continuar.
"$CLI" -c port=SWD mode=UR -ob displ | tee "$READS/options.before.txt"
read_flash before "$READS/before_a.bin"
read_flash before "$READS/before_b.bin"
cmp "$READS/before_a.bin" "$READS/before_b.bin"
sha256sum "$READS/before_a.bin" "$READS/before_b.bin"

# PARADA MANUAL obligatoria: el script no borra sin esta confirmación.
read -r -p 'Tras comprobar ID 0x410, 128 KiB, RDP/WRP OFF y ambos PASS, escribe REV2-VERIFICADO: ' CONFIRMACION
test "$CONFIRMACION" = REV2-VERIFICADO || { echo 'STOP: preflight no aprobado' >&2; exit 2; }
# FLASH: borrar exclusivamente sectores 16–123. Nunca 124–127 ni 0–15.
"$CLI" -c port=SWD mode=UR -e $(seq 16 123)
read_flash erased "$READS/erased.bin"

# FLASH: no permitir borrado implícito en el comando de programación.
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/braids.bin" 0x08004000 -v
read_flash programmed "$READS/programmed_a.bin"
read_flash programmed "$READS/programmed_b.bin"
cmp "$READS/programmed_a.bin" "$READS/programmed_b.bin"
"$CLI" -c port=SWD mode=UR -ob displ | tee "$READS/options.after.txt"
cmp "$READS/options.before.txt" "$READS/options.after.txt"
```

No asumir que `-v` verifica todo el chip: las lecturas completas son el control
obligatorio. Si la salida textual de Option Bytes incluye líneas variables,
la comparación textual puede fallar sin cambio real; **detenerse y revisar**,
no omitir silenciosamente el control. No encadenar un borrado después de un
fallo de lectura o un resultado de SAVE incierto.

## Recuperación

Si falla una etapa, conservar el volcado de diagnóstico y detener nuevas
escrituras. Las páginas 124–127 y el bootloader deben compararse con
`flash.before.bin` antes de cualquier recuperación. Si difieren, detenerse:
la causa ya no es una actualización limitada a la aplicación.

La recuperación de la aplicación usa **solo**
`application.previous.bin` (110.592 B), que es el recorte exacto del respaldo
previo `0x08004000–0x0801EFFF`. Tras diagnóstico y autorización, borrar
selectivamente sectores 16–123, comprobar la etapa `erased`, programar ese
archivo en `0x08004000` con `--skipErase` y comparar dos lecturas completas
con la etapa `before`. Nunca recuperar desde un respaldo de otra unidad.
Ningún comando de recuperación se ejecuta automáticamente.

```bash
# Borrador de recuperación manual futura; solo después del diagnóstico.
"$CLI" -c port=SWD mode=UR -e $(seq 16 123)              # FLASH
read_flash erased "$READS/recovery_erased.bin"
"$CLI" -c port=SWD mode=UR --skipErase -w "$PKG/application.previous.bin" 0x08004000 -v  # FLASH
read_flash before "$READS/recovery_a.bin"
read_flash before "$READS/recovery_b.bin"
cmp "$READS/recovery_a.bin" "$READS/recovery_b.bin"
```

## Primera prueba posterior

Tras un `PASS programmed` y antes de SAVE, comprobar audio y OLED sin CV,
mostrar `NONE`, entrar en SAVE AS y confirmar una ranura descartable. Leer
después los 128 KiB con el módulo detenido y comprobar que únicamente cambió
la página de snapshots inactiva. Repetir SAVE para alternar bancos y verificar
la generación, CRC, nombre y los 63 registros no tocados. Medir con equipo
adecuado nivel del DAC, duración de silencio, alimentación, MSP mínimo y
comportamiento con CV. Un primer fallo de FPEC, `UNC`, `FPEC`, discrepancia de
calibración o anomalía de audio detiene las pruebas de escritura.
