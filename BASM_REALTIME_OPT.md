# BRAIDFORGE BASM — evaluación musical y tiempo real

> **Checkpoint vigente, 28/11/2026:** véase [`BRAIDFORGE_STATUS.md`](BRAIDFORGE_STATUS.md).
> La sección histórica de abajo describe la revisión de tiempo real anterior a
> Extended Sustain; no describe el BIN actualmente instalado.

## Estado del 27/11/2026

Motor BASM, ID 59, con seis operadores. Se conserva KSTR 51, 2XM 50, EBSM 57 y los demás SHAPES. PMRF 58 permanece no disponible. El selector llega a BASM omitiendo 58; snapshots e IDs no se renumeran.

El usuario aprueba la escucha: «suena bien, esta todo probado». Esta aprobación musical **no demuestra margen suficiente de tiempo real**. Se conserva el trabajo para continuar desde una referencia reproducible, sin etiquetarlo como firmware estable.

## Fuentes y recursos

Los fuentes de este commit corresponden a la imagen normal archivada, sin perfilador global. Se separan las cachés de pitch, TIMBRE y COLOR; se compactan los estados de los seis operadores y se fusiona el procesamiento nativo con la interpolación. La selección tonal 12/24 kHz depende de los parciales y del brillo, con histéresis. El estado BASM utiliza una región exclusiva del buffer compartido. Los cambios de decay mínimo a 200 ms y presión parabólica **no están incluidos**.

| Imagen archivada | BIN | FLASH libre / SRAM sin asignar | SHA-256 |
|---|---:|---:|---|
| Normal, no instalada | 108.256 B | 2.336 B / 544 B | `bc6c2ea9247bffa65fd9f69aa0e98e8015c2a52b41f4d805ccad004655404061` |
| Diagnóstica ABI v2, instalada | 109.336 B | 1.256 B / 172 B | `b49a765865e68d59cb28d16f4c0d8e78d8e2d594c2b0fc37f462ca621d7632b5` |

Reserva de pila: 1.024 B en ambas imágenes. Toolchain ARM GCC 4.8.3, `-O2`; agregador diagnóstico compilado por separado con `-Os`. No se recompiló ni modificó DSP durante esta consolidación. Para reconstruir debe usarse un árbol de compilación limpio: las cabeceras de estado afectan también a la inicialización en `braids.o`.

## Mediciones físicas

| Condición observada | OFF: duración / nuevos underruns | ON: duración / nuevos underruns | Máximo de bloque ON |
|---|---:|---:|---:|
| Grave manual, MIDI 20–36 | 15,231 s / 0 | 15,233 s / 0 | 15.202 ciclos |
| Agudo manual, MIDI 56–72 | 15,230 s / 0 | 15,230 s / 0 | 15.842 ciclos |
| Modulación y retriggers | 120,560 s / 0 | 30,240 s / 0 | **18.740 ciclos** |

Referencia física anterior: máximo BASM agudo 22.295 ciclos y underruns masivos. Las notas de las capturas nuevas no fueron idénticas ni permanecieron completamente fijas; no se presenta la comparación como repetición exacta ni como porcentaje causal de ahorro.

En agudo se registraron 37.165 actualizaciones de pitch frente a cero de TIMBRE/COLOR y siete retriggers/reconstrucciones. Con modulación: 60.870 actualizaciones de pitch, 8.348 de TIMBRE, 3.743 de COLOR y 140 triggers; se observaron ambas cadencias, 34.933 bloques a 12 kHz y 86.112 a 24 kHz.

El peor bloque modulado contenía un trigger y controles casi al máximo: 18.740 ciclos totales, render 14.808 = mapeo 121 + preparación 3.629 + muestras 11.058. Se registraron 61 bloques instrumentados por encima de 18.000, sin nuevos underruns en esa ventana. Los ciclos incluyen IRQ; el total excluye la agregación del perfilador. No se suman máximos de distintos bloques ni se resta un coste fijo para deducir el comportamiento del BIN normal.

La pila acumulada observada fue 472/1.024 B, con guardia intacta; no es una cota formal. Hubo **233 underruns entre ventanas**, sin atribución: no se descartan ni se asignan automáticamente a SWD. WTx4 y cambios de SHAPE no se midieron de nuevo en esta sesión; las regresiones offline previas permanecen archivadas. **Pendiente antes de declarar estabilidad completa:** explicar esos eventos y demostrar margen bajo modulación/retrigger, con control WTx4 y autorización separada para cualquier instalación normal.

## Integridad y conservación privada

La instalación diagnóstica se verificó mediante dos lecturas completas: SHA-256 FLASH `921de4adeca8f9ddf902a26af471eb858c7a0d82b1f4cf59aa7b29ade509562a`. Páginas 0–15 y 123–127 y Option Bytes permanecieron idénticos. No hubo SAVE ni rollback automático.

Fuentes completos normales y diagnósticos, BIN/ELF/MAP, WAV A/B, scripts, informes, lecturas FLASH y Option Bytes se conservan fuera de Git en el respaldo privado `basm-realtime-opt-20261127`, con copia completa adicional `basm-consolidation-20261127T224704Z`. El informe físico está en `install-20261127T223029Z/PHYSICAL_VALIDATION_REPORT.md` dentro del primer respaldo.

**Uso exclusivamente personal.** BASM deriva de la reconstrucción Iteritas de firmware cerrado de Noise Engineering; no se ha comprobado permiso de redistribución y no se atribuye a este motor la licencia MIT de Mutable Instruments. El usuario confirma que el remoto `personal` es privado. No publicar estos derivados, sus binarios ni recursos IME. Artefactos, instaladores locales, material original Iteritas y respaldos permanecen fuera del árbol operativo.

## Addendum: Extended Sustain instalado

La candidata Extended Sustain descrita y enlazada en el archivo privado
`/home/bohler/backups/braidforge-private/basm-extended-sustain-20261128/`
se instaló y verificó el 28/11/2026. BIN: 108.664 B,
SHA-256 `fb0b2c6f740311aa9928077f993e747804d2162e12851246aeffcd8f37686b22`.
ELF SHA-256 `b4bf26e30d1ce3fc444b1c07a203acabe7c79f62a06a32f1a5cdcb44277754bc`;
MAP SHA-256 `9d68496de8bbaa9f537b704a460138d1d1dd47e0a651e8bc0511dbd8bef5d690`.
El informe y los artefactos completos permanecen en ese respaldo privado; los
binarios, volcados de FLASH y registros del módulo no se incorporan a Git.

El estado aprobado por el usuario conserva seis operadores, TIMBRE y folding,
decay mínimo nominal de 275 ms y release nominal de 250 ms. COLOR máximo sostiene
la nota mientras BASM recibe el nivel GATE activo. La investigación física aclaró
que la prueba que parecía fallar tenía conectado solo CV/V-OCT: TRIG es un evento
y no mantiene el gate. Para sustain, conectar el gate mantenido del secuenciador a
GATE del módulo. No se cambió el DSP para esa incidencia.

La instalación se verificó con dos lecturas completas; SHA de FLASH y copias de
hardware están únicamente en el informe privado. La ventana temporizada se detuvo
por petición del usuario; no se afirma una validación formal de peor caso DWT,
underruns o pila para esta imagen normal. SRAM libre informada: 544 B; FLASH libre
por linker: 1.928 B (904 B antes de la página protegida 123). No hubo recompilación
para este checkpoint.
