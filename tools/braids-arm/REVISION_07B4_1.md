# µBraids 07B4.1 — PSET y ranuras vacías

## Comportamiento

El primer elemento del carrusel muestra `PSET` fijo, sin desplazamiento. El número de
ranura o `NONE` se presenta al entrar en el navegador, nunca como nombre del
elemento del carrusel. Un usuario sin selección inicial ve `NONE`; el primer
giro muestra P01 o E01. La navegación sigue sin cambiar audio hasta hacer
clic. La pulsación larga vuelve al carrusel.

En el navegador, una ranura ocupada alterna número y SHAPE cada 1.000 ms.
Cada giro identifica primero al candidato; LOAD reinicia el ciclo por el
número recién cargado. `NONE` y las ranuras `Exx` permanecen fijas. El selector
SAVE conserva sus tiempos previos. La alternancia usa el reloj existente y
no espera activamente ni añade trabajo a TIM1.

Las ranuras guardadas se identifican como `P01`–`P64`; las vacías como
`E01`–`E64`. Los candidatos vacíos no se cargan como snapshots válidos. Un
clic sobre uno selecciona su destino y aplica una rampa de salida de 128
muestras hasta cero digital (aprox. 1,33 ms a 96 kHz), calculada en
`RenderBlock()` después del DSP. El DAC sigue recibiendo sus bloques normales
y termina en el código de punto medio. El primer cambio de SHAPE construye
un sonido de trabajo en RAM, con TIMBRE/COLOR capturados de la pareja ADC
coherente, y aplica la rampa inversa. Antes de editar SHAPE, SAVE devuelve
FAIL; después, SAVE mantiene su confirmación NO/YES y puede escribir en el
slot elegido. Un guardado confirmado distingue el snapshot recién creado de
la ranura vacía. Seleccionar una ranura vacía no escribe FLASH.

El índice del navegador y del selector SAVE se satura entre 0 y 63, sin
vuelta circular. `PrintSlot`, la lectura y la confirmación validan el índice
antes de acceder a registros. No hay una cadena `P069` en el formateador:
este siempre emite una letra, dos cifras y un indicador/espacio. La
observación física de `P069` no queda explicada de forma concluyente por el
código; posibles artefactos del puente de segmentos/OLED deben investigarse
por separado.

El enlace OLED de Magpie transporta cuatro patrones de 14 segmentos. El
STM32 no envía texto libre al ATmega. `PSET` utiliza las máscaras existentes
P=`0xcc44`, S=`0xb444`, E=`0x9c44`, T=`0x8110`; S y 5 comparten máscara.
No se modificó el firmware ATmega; véase `OLED_AUDIT_04G2.md`.

## Validación offline

La prueba temporal ASan/UBSan cubrió: PSET fijo, NONE inicial, los
extremos P01/P64 y E01/E64, los 64 formateos, índices inválidos, navegación sin carga,
cancelación, carga P03,
selección vacía sin escritura, rechazo de SAVE antes de editar, edición de
SHAPE sin cambiar el SHAPE global, rampa hasta cero y recuperación, SAVE
simulado con NO/YES y preservación de otras ranuras y los 96 bytes globales.
La prueba adicional de alternancia comprobó exactamente los límites de 999,
1.000 y 2.000 ms, el reinicio tras LOAD, el candidato recorrido y la pantalla
fija `E07`. Ambas pruebas pasaron y se retiraron. Compilación GCC ARM 4.8.3
en Docker: PASS.

| Medida | 07B4 | 07B4.1 |
| --- | ---: | ---: |
| BIN | 97.408 B | 98.296 B |
| Fin exclusivo de imagen | `0x0801BC80` | `0x0801BFF8` |
| Margen hasta `0x0801F000` | 13.184 B | 12.296 B |
| `.data + .bss` (incluye pila reservada) | 19.352 B | 19.356 B |
| SRAM libre sobre `.bss` | 1.128 B | 1.124 B |

BIN definitivo instalado:
`/home/bohler/backups/microbraids-revision-07b4-1-alt1000-20261105/braids.bin`.
SHA-256: `490892d5941ca70df3a833045025019b5bea971563f49c380bdb55303392b9fc`.
La carpeta conserva ELF, MAP y manifiesto; los candidatos previos permanecen
separados.

## SRAM, pila y concurrencia

ELF/MAP: `.text` 98.292 B; `.data` 4 B en `0x20000000`; `.bss`
19.352 B en `0x20000004–0x20004B9B`, incluidos 1.024 B de pila.
`_sstack=0x20000004`, `_estack=_sbss=0x20000404`, `_ebss=0x20004B9C`,
fin de SRAM `0x20005000`; el vector MSP inicial es `0x20000404`.
La pila crece hacia `.data`; los 1.124 B posteriores a `.bss` no amplían la
reserva ni existe guarda de desbordamiento. `osc` ocupa 16.976 B, los cuatro
bloques PCM 192 B, los bloques de trigger 96 B, `ui` 212 B y
`snapshot_engine` 64 B; el firmware no mantiene una página de 1 KiB en RAM.

Los `.su` generados con GCC ARM 4.8.3 para las rutas actuales dan marcos de
`RenderBlock` 64 B, `TIM1_UP_IRQHandler` 24 B, `Ui::OnClick` 40 B,
`Ui::ConfirmSave` 72 B, `SnapshotEngine::LoadSlot` 48 B,
`SnapshotEngine::SaveCapturedSlot` 72 B, `SnapshotWriter::SaveSlot` 112 B,
`ValidatePageContent` 56 B y `DecodeRecord` 64 B. Una cadena representativa
de SAVE físico ya enlazado, desde `main` hasta `DecodeRecord`, suma alrededor
de 428 B en hilo antes de biblioteca y llamadas indirectas. Las interrupciones
TIM1/SysTick se bloquean durante la transacción FPEC y se reanudan tras
confirmar que el controlador está inactivo; fuera de ella TIM1 puede anidarse
sobre SysTick o el hilo. La ruta de audio y los errores requieren todavía una
medición de máximo MSP en placa. Ni los `.su` ni ASan/UBSan del host prueban
un máximo global menor que 1.024 B.

LOAD lee un registro fuera de TIM1 y actualiza el snapshot en el hilo; el
renderizador toma SHAPE/TIMBRE/COLOR al comenzar cada bloque. Seleccionar E07
solo cambia el estado RAM; la puerta digital aplica la rampa al final del
bloque. SAVE confirma YES y escribe el banco inactivo por FPEC con TIM1
aparcado. No hay medición física en esta revisión de mínimo MSP, ruido/clic
analógico, latencia FPEC ni tensión durante borrado. La ADC combina potenciómetro
y CV: al empezar un sonido desde una ranura vacía se toma la pareja de lecturas
coherente, que puede incluir una fase de CV.

## Instalación autorizada y verificada

Carpeta de respaldo y registros:
`/home/bohler/backups/microbraids-07b41-install-20261105-8efy290y`.
Dos lecturas iniciales idénticas (`ae13926bf783a1fa12065138930256c4ba87c29109295cb253263016e93df5d7`)
confirmaron 07B4 en aplicación, bootloader original, bancos globales
idénticos y válidos, snapshots A/B válidos (generaciones 8/7), P01–P06 y P09.
RDP y WRP0–31 estaban desactivados. Tras borrar exclusivamente 16–112, la
lectura completa coincidió con la imagen de borrado esperada. Se programó el
BIN con `--skipErase` en `0x08004000`. Dos lecturas finales completas
coincidieron byte a byte con la imagen calculada; SHA-256 final:
`b1617751a9b9a7da69ee568ef4240d6cd43a516602a51938c232048c4050d158`.
Bootloader, sectores 113–127, globales, calibración, snapshots y Option Bytes
permanecen idénticos a la lectura inicial. No hubo reintentos ni incidencias.

La rampa y el punto medio se verificaron digitalmente en simulación. La
ausencia de clic analógico, la legibilidad real de PSET/E07, el arranque,
audio y navegación tras instalar requieren comprobación posterior en el módulo.
