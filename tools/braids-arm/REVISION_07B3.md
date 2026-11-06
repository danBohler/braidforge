# µBraids 07B3: ranuras como identidad de preset

## Cambio

La pantalla principal, el navegador y SAVE AS identifican el sonido por la
ranura activa o candidata (`P01`–`P64`). El nombre de 10 caracteres se conserva
en cada registro de 15 bytes para mantener la compatibilidad binaria, pero ya
no aparece ni se edita en la interfaz. El carrusel es `Pxx → SHAP → SAVE →
SAVE AS → SET`. RANDOM permanece en la pulsación larga del editor SHAPE.

La causa del retorno visual a `P01` era mostrar el campo `name` del registro:
LOAD y SAVE AS actualizaban correctamente `SnapshotEngine::slot_`, mientras
que los registros copiados podían conservar el texto `P01`. La pantalla usa
ahora `SnapshotEngine::active_slot()`; navegar por otra ranura no altera el
sonido. LOAD, SAVE y SAVE AS correctos vuelven a la pantalla de la ranura
activa. CANCEL y los errores no cambian la identidad activa.

## Imagen compilada offline

- Paquete: `/home/bohler/backups/microbraids-revision-07b3-20261104`
- BIN: `braids.bin`, 97.524 bytes, SHA-256
  `00ca96a221463e6f8c3115d5759bca68e7c1eb24c25b0bc5b08e3fe7b15dc1d8`
- Dirección de carga: `0x08004000`; fin exclusivo: `0x0801BCF4`.
- Margen hasta almacenamiento `0x0801F000`: 13.068 bytes.
- SRAM estática: 19.352/20.480 bytes, incluida reserva de pila de 1.024 bytes.
- Esta imagen no se ha programado en el módulo.

## Antes de programar

La lectura inicial de 07B3 falló con `No STM32 target found` tras detectar
3,20 V. No se generó ningún volcado nuevo. Revisar la conexión SWD/NRST y
hacer **dos lecturas completas independientes** de 131.072 bytes. Conservar
ambos archivos y sus SHA-256. No iniciar una escritura si difieren.

Ejecutar el verificador offline sobre esas dos lecturas, usando como referencia
la imagen 07B2 leída y verificada tras su instalación:

```sh
python3 tools/braids-legacy/verify_revision_07b3.py \
  --baseline /home/bohler/backups/microbraids-07b2-readbacks-20261104-c/final_a.bin \
  --read-a /RUTA/flash_current_A.bin \
  --read-b /RUTA/flash_current_B.bin \
  --bin /home/bohler/backups/microbraids-revision-07b3-20261104/braids.bin \
  --elf /home/bohler/backups/microbraids-revision-07b3-20261104/braids.elf
```

El verificador rechaza cambios respecto de 07B2 en el bootloader, aplicación,
resto de FLASH y ambas páginas globales. Valida CRC, confirmación y generaciones
de los dos bancos de snapshots, comprueba P01/P02/P03 y calcula el SHA-256 de
la imagen completa esperada tras 07B3. La distinción de esos tres sonidos se
comprueba sobre SHAPE, TIMBRE y COLOR; sus nombres antiguos son solo metadatos.

## Plan posterior de actualización, sujeto a aprobación separada

1. Guardar las dos lecturas originales y el informe. Inspeccionar cualquier
   diferencia antes de seguir. Confirmar alimentación y conexión estable.
2. Borrar **solo** los sectores de aplicación 16–112, ambos incluidos. Aunque
   el BIN 07B3 termina en el sector 111, el 07B2 ocupa también el 112 y debe
   eliminarse su cola. Mantener intactos bootloader 0–15, sector 113 y los
   bancos globales/snapshots 124–127.
3. Leer los 128 KiB tras el borrado y compararlos con el volcado previo al que
   solo se le hayan puesto a `0xFF` los sectores 16–112. Parar ante cualquier
   diferencia.
4. Programar `braids.bin` en `0x08004000` con `--skipErase`, sin ELF, mass
   erase, `upload_jtag`, Option Bytes ni actualización por audio.
5. Leer de nuevo dos veces los 128 KiB y exigir coincidencia byte a byte con
   la imagen esperada y su SHA-256. Confirmar por separado bootloader,
   SettingsData/calibración y los dos bancos de snapshots. No iniciar pruebas
   de audio si falla una comparación.

Este documento no ejecuta operaciones sobre el STM32. El OLED con glitches
anteriores a este firmware queda fuera de 07B3.
