# KSTR Runtime Fix — referencia instalada

Esta rama conserva la fuente usada para generar la imagen instalada en el µBraids:

- SHAPE 51: String Forge / KSTR, integrado en el ID histórico de PLK2.
- BIN: 104.352 bytes; SHA-256 `853d65eedbe90a002ecb6c0c1073c49e1f91e4496d0d3b4bfe6892eae4a03d7e`.
- FLASH completa verificada tras instalar: SHA-256 `39a59b54d412735060ac8b108ac8027df919671bd888d68aa7882d28be28892a`.
- Build registrado: ARM GCC 4.8.3, `-O2`; no se recompiló durante esta consolidación.
- Margen informado por el enlace: 6.240 B de FLASH y 544 B de SRAM no asignada; la reserva de pila de 1.024 B está incluida en el uso estático informado.

## Prueba física

El usuario confirmó que KSTR funciona con notas graves, TIMBRE alto (50–100 %), modulación simultánea de pitch/TIMBRE/COLOR y retriggers rápidos; también indicó que los demás SHAPES comprobados suenan bien. No reportó crujidos, cortes ni silencios audibles.

El contador ligero global de underruns (`audio_block_tracker`, RAM `0x200004ac`) pasó de 1 antes de la prueba a 58 al final: diferencia +57. La lectura final se tomó después de la prueba de KSTR y de comprobar los otros SHAPES, por lo que no puede atribuirse exclusivamente a KSTR. Las lecturas SWD detienen brevemente el núcleo. No se usó perfilador global ni se midieron ciclos DWT; la ausencia de fallos audibles no demuestra margen temporal ni cero underruns durante KSTR.

La prueba conservó bootloader, sectores persistentes y Option Bytes. No se ejecutó SAVE. Los BIN, ELF, MAP, WAV, volcados completos de FLASH, logs y demás artefactos de instalación se conservan en el backup privado, no en este repositorio.
