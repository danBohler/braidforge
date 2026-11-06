# µBraids 07B5 — candidata offline

Fecha: 2026-11-05. Esta revisión **no se ha instalado** en el STM32.

## Cambios

- El carrusel sigue mostrando `PSET`. Al entrar, el navegador inicia en la ranura activa válida; sin ella, en la primera ocupada; sin ranuras ocupadas, en `E01`. No carga audio al entrar. Se retiró el estado visual `NONE`. El candidato y la ranura cargada continúan separados; los límites de 1–64 y la alternancia de 1 s para ranuras ocupadas no se cambiaron.
- INHR (ID 48) y FMBS (ID 49) se incorporaron al motor desde los prototipos 07B4. ID 47 continúa reservado y no seleccionable. Los 38 IDs anteriores y sus renderizadores se conservan. El estado nuevo ocupa 68 + 56 = 124 B; no se añadieron buffers de audio.
- TIMBRE/COLOR y pitch se aplican por bloque. `Strike()` activa las envolventes nuevas. Los cambios de controles no reinician la fase; entrar en uno de los motores nuevos sí dispara un ataque. Los nuevos IDs están en WAVE, editor SHAPE, RANDOM ALL y códec de snapshots. TCOL no cambia SHAPE.
- La rama META conserva su multiplicador original de 48; INHR y FMBS se renderizan directamente si están seleccionados, sin sustituirlos silenciosamente por otro algoritmo. En estos dos motores, META CV no cambia el algoritmo. La lectura normal de V/OCT, FM, TIMBRE, COLOR y TRIG permanece en la ruta existente.
- El registro persistente sigue midiendo 15 B, con SHAPE en seis bits. CRC, generación, confirmación y direcciones de bancos no cambian. Tras guardar ID 48/49, un firmware antiguo que tenga `kMaxShape=46` no podrá aceptar esa página sin respaldo previo. La copia completa actual debe preservarse para cualquier reversión.

2XM sigue como prototipo por el aliasing del oscilador saw/pulse sin antialiasing. PLK2 sigue como prototipo porque su peor tiempo en el STM32 real aún no se ha medido. Ninguno aparece en la aplicación.

## Medición ARM GCC 4.8.3

Compilación: `docker run --rm --network none --user "$(id -u):$(id -g)" -v "$PWD:/src" braids-arm-audit:4.8.3 sh tools/braids-arm/build.sh`. El linker mantiene el límite `0x0801F000`.

| Magnitud | 07B4.1 instalado | 07B5 | Cambio |
| --- | ---: | ---: | ---: |
| BIN / FLASH cargable | 98.296 B | 99.800 B | +1.504 B |
| FLASH libre hasta ajustes | 12.296 B | 10.792 B | −1.504 B |
| `.text` | — | 99.796 B | — |
| `.data` | — | 4 B | — |
| `.bss`, reserva MSP incluida | — | 19.476 B | — |
| SRAM asignada | 19.356 B | 19.480 B | +124 B |
| SRAM libre por encima de `.bss` | 1.124 B | 1.000 B | −124 B |

La imagen va de `0x08004000` a `0x0801C5D8`; `_sstack=0x20000004`, `_estack=_sbss=0x20000404`, `_ebss=0x20004C18`. El vector MSP inicial vale `0x20000404`. La reserva de pila es 1.024 B; el espacio libre por encima de `_ebss` no la amplía. El enlace retiene aproximadamente 540 B de código/constantes INHR con wrapper y 764 B de FMBS con wrapper; el resto del incremento incluye despacho, UI, metadata y alineación. Los marcos GCC `-fstack-usage` nuevos llegan a 40 B en INHR SetControls y 48 B en FMBS Render. `RenderBlock` informa 64 B y `MacroOscillator::Render` 24 B. Estas cifras no demuestran el máximo de MSP con ISR anidadas.

El presupuesto nominal de 24 muestras a 96 kHz y 72 MHz es 18.000 ciclos por bloque. **No se han medido ciclos del STM32**: el ensamblador confirma bucles acotados (cinco parciales por muestra INHR, cuatro fases FMBS), pero el coste del bloque completo, esperas de FLASH e interrupciones exige medición DWT en placa antes de declarar tiempo real seguro.

## Pruebas offline

- `SnapshotReader` abrió la imagen verificada de 07B4.1: generación 8, siete ranuras válidas P01–P06/P09 y 57 vacías. La programación simulada de ID 48 y luego 49 en una ranura vacía, seguida de reapertura, instancia nueva del lector (reinicio simulado) y lectura, conservó los otros 63 registros. ASan/UBSan: PASS. No se escribió flash física.
- Los 40 SHAPES seleccionables, incluidos INHR y FMBS, produjeron muestras no nulas bajo ASan. ID 47 se omite en la selección; los límites del editor se probaron. El recorrido completo con UBSan se detiene en `analog_oscillator.cc:182`, desplazamiento de un valor negativo heredado, ya registrado antes de 07B5. Las rutas nuevas aisladas pasaron ASan/UBSan.
- 450 combinaciones de motor, pitch y extremos/intermedios de TIMBRE/COLOR: pico 32.740, cero muestras a escala completa y sin errores ASan/UBSan. El margen INHR en extremos es pequeño. Se generaron seis WAV mono PCM 16 bit, 96 kHz, de dos segundos, en `backups/microbraids-revision-07b5-20261105/wavs/`. Los cuerpos DSP de producción coinciden con los prototipos offline salvo namespace e inclusión; se retiró un auxiliar exclusivo de 2XM. La entrada desde MacroOscillator se probó por separado. `braids_test` vuelve a enlazar con los nuevos motores.
- La ausencia de `NONE` en `ui.cc/ui.h`, selección inicial y separación candidato/activo se revisaron en código; el comportamiento real del encoder/OLED debe comprobarse en hardware. No se midieron transitorios analógicos ni aliasing acústico.

Artefacto candidato: `/home/bohler/backups/microbraids-revision-07b5-20261105/braids.bin`, SHA-256 `31419d84e9c08ea8aaf0740dc0e8d35ac89838d02d86e3b8daf248f48e745e00`. ELF, MAP y `SHA256SUMS` están en la misma carpeta. No se ha ejecutado flashing, SAVE físico, commit ni push.
