# 05C — Margen de pila y SRAM del STM32F103CB

Fecha: 2026-11-03. Análisis y compilación offline; SAVE físico sigue deshabilitado. Este documento complementa `STACK_AUDIT_04G1.md` y `SAVE_PHYSICAL_DESIGN_05B.md`.

## Dictamen

**BLOQUEADO para activar SAVE físico.** Se ha elevado la reserva de pila de 512 a 1.024 B sin aumentar la SRAM estática total ni la ocupación flash del firmware actual. El presupuesto estático para la ruta SAVE proyectada pasa de insuficiente a 400 B nominales de margen, pero esa ruta sigue descartada por el enlazador y falta implementar el silencio y medir la pila real. El firmware actual queda mejor preparado para una validación física controlada; no se declara seguro en tiempo real ni apto para guardar.

## Memoria y ubicación reales

La aplicación enlaza desde `0x08004000` y limita FLASH a 108 KiB. El script `stmlib/linker_scripts/stm32f10x_flash_md_application.ld` sitúa `.data` al principio de `0x20000000`, inmediatamente después la reserva de pila dentro de `.bss`, y luego los objetos `.bss`. El vector inicial de `startup_stm32f10x_md.s` usa `_estack`; el salto del bootloader en `stmlib/system/bootloader_utils.cc::JumpTo()` carga el MSP desde esa palabra. `Reset_Handler` copia `.data` y pone a cero desde `_sbss` hasta `_ebss`, dejando la reserva de pila sin inicializar. Hilo e interrupciones usan el MSP; la pila crece **hacia direcciones menores** desde `_estack` y puede corromper `.data` si sobrepasa `_sstack`. La SRAM libre por encima de `_ebss` no amplía automáticamente la pila.

| Medida ARM GCC 4.8.3 | Antes | Después | Cambio |
| --- | ---: | ---: | ---: |
| `.text` | 92.356 B | 92.356 B | 0 |
| `.data` | 812 B | 812 B | 0 |
| `.bss`, incluida pila reservada | 19.272 B | 19.272 B | 0 |
| Imagen cargable `.text + .data` | 93.168 B | 93.168 B | 0 |
| SRAM asignada `.data + .bss` | 20.084 B | 20.084 B | 0 |
| SRAM libre por encima de `_ebss` | 396 B | 396 B | 0 |
| Reserva de pila | 512 B | 1.024 B | +512 B |
| `sizeof(SignatureWaveshaper)` | 1.028 B | 514 B | −514 B |
| Margen flash hasta `0x0801F000` | 17.424 B | 17.424 B | 0 |

Los 2 B de diferencia entre la reducción del objeto y el aumento de reserva quedan absorbidos por alineación de `.bss`. Antes: `_sdata=0x20000000`, `_edata=_sstack=0x2000032C`, `_estack=_sbss=0x2000052C`, `_ebss=0x20004E74`. Después: `_sstack=0x2000032C`, `_estack=_sbss=0x2000072C`, `_ebss=0x20004E74`. Fin de SRAM: `0x20005000`. El primer vector de la imagen posterior contiene `0x2000072C`. `osc` sigue ocupando 16.976 B; los buffers de audio y trigger, 192 B y 96 B. No se han superpuesto: la reserva termina exactamente donde empiezan los objetos `.bss`; **no hay zona de guarda** entre pila y `.data`.

## Cambio local y prueba de equivalencia

`SignatureWaveshaper::Init()` almacena en `transfer_[]` el resultado de `stmlib::Mix(int16_t,int16_t,uint16_t)`, cuyo tipo de retorno es `int16_t`. Antes lo extendía con signo a `int32_t[257]`; ahora lo guarda en `int16_t[257]`. `transfer()` y `Transform()` siguen promoviendo a `int32_t` al leer. Esta representación es matemáticamente equivalente para todos los valores de la tabla y reduce su SRAM a la mitad. No se cambió la fórmula DSP ni el formato persistente.

Prueba nativa temporal con ASan: comparación de las 257 entradas de tabla para **todas las 16.384 combinaciones de bits de semilla utilizadas por `Init()`**, más las 65.536 muestras de entrada para ocho semillas representativas. Resultado **PASS**, salida idéntica. Los 52 archivos `.su` de antes/después resultaron idénticos; el cambio no aumentó marcos de pila. El `RenderBlock()` ARM conserva 1.072 B de código y sustituye dos cargas de 32 bits por dos cargas con signo de 16 bits; el conteo de instrucciones no crece, pero la latencia real no se ha medido. La prueba no reemplaza una comparación eléctrica de audio en la placa. Los archivos temporales estaban fuera del repositorio y se retiraron.

## Cadenas de pila y anidamiento

`braids/drivers/system.cc` da a TIM1_UP la prioridad de preempción más alta y `SysTick_Config` asigna a SysTick la más baja. TIM1 puede interrumpir al hilo o a SysTick; SysTick no interrumpe a TIM1. ADC externo se escanea dentro de TIM1 y ADC interno usa DMA sin IRQ habilitada en esta ruta. Cada entrada de excepción Cortex-M3 añade 32 B, más hasta 4 B por alineación. Los siguientes valores provienen de `.su` y del grafo de llamadas de 04G.1; son **estimaciones**, no máximos demostrados:

| Ruta | Hilo | Con anidamiento razonable | Margen nominal sobre 1.024 B |
| --- | ---: | ---: | ---: |
| Audio, combinación conservadora de renderizadores | 324 B | 456–464 B | 560–568 B |
| Audio, ruta factible identificada (`RenderCymbal`) | 304 B | 436–444 B | 580–588 B |
| Navegación/carga de snapshot | 204 B | 336–344 B | 680–688 B |
| NAME | 204 B | 336–344 B | 680–688 B |
| RANDOM | 140 B | 272–280 B | 744–752 B |
| Arranque, validación de bancos | 324 B | 324 B antes de TIM1/SysTick | 700 B |
| SAVE actual (`APPLICATION`, deshabilitado) | 96 B | 228–236 B | 788–796 B |
| SAVE futuro, rama no enlazada | 484 B | 616–624 B | 400–408 B |

La proyección de SAVE incluye `main → DoEvents → OnClick → ConfirmSave → SnapshotEngine::SaveSlot → SnapshotWriter::SaveSlot → Reader::OpenMemory → ValidatePageContent → DecodeRecord`. Sus marcos de `ConfirmSave` y `Engine::SaveSlot` provienen de una compilación alternativa sin `APPLICATION`; no son marcos del ELF operativo. Las llamadas virtuales a FPEC, las rutas de error, biblioteca, ensamblador, NMI/fallos y el futuro flujo de silencio no están cubiertos por un límite formal. Como criterio de aceptación previo a activar SAVE, medir una cota real de **≤768 B**, que deja al menos 256 B de margen en la reserva de 1.024 B, y revisar todos los caminos relevantes del ELF definitivo. Si no se cumple, volver a optimizar o aumentar la reserva con una nueva medición de SRAM; el simple enlace no basta.

## Escritura FLASH e interrupciones

Si se aparcan TIM1 y SysTick **antes** de escribir, la cadena SAVE proyectada de 484 B no sumaría sus marcos durante la transacción, pero el margen de 540 B restante sigue siendo una proyección: pueden existir NMI, fallos o nuevo código de estado. El aparcamiento debe comenzar al terminar la rampa de silencio y acabar después de comprobar FLASH inactiva, limpiar eventos TIM1 pendientes y rearmar audio/ADC. Bloquear solo NVIC dejando TIM1 contar conserva un evento pendiente; debe fijarse y verificarse un orden de parada/reinicio. Si SysTick se detiene, su contador no sirve de timeout ni de reloj de interfaz. Los contadores de `FpecController::Wait()` son bucles de CPU, no tiempo real; si una lectura de código FLASH queda bloqueada durante `BSY`, tampoco proporcionan una cota independiente de pared. No hay evidencia de que se pueda mantener audio continuo mientras se escribe FLASH desde este chip. La política de silencio de 05B sigue sin implementar.

## Enlace forzado y espacio futuro

La compilación ARM limpia de antes y después usó el contenedor `braids-arm-audit:4.8.3`, `-fstack-usage -Wno-error`, el repositorio montado en solo lectura y `BUILD_ROOT` fuera del repositorio. GCC informó solo de que no puede calcular `__get_PSP` en `core_cm3.c`; esa función no está retenida. La aplicación sigue enlazando las ramas de SAVE que devuelven deshabilitado. Para estimar coste de código se reenlazaron los **mismos objetos** forzando símbolos, sin instanciar ni conectar objetos de backend:

| Enlace posterior | `.text` | Imagen con `.data` | Margen FLASH | `.data + .bss` |
| --- | ---: | ---: | ---: | ---: |
| Firmware operativo | 92.356 B | 93.168 B | 17.424 B | 20.084 B |
| FPEC + SnapshotBackend + SnapshotWriter forzados | 94.280 B | 95.092 B | 15.500 B | 20.084 B |
| Además GlobalBackend + escritor global forzados | 95.488 B | 96.300 B | 14.292 B | 20.084 B |

La comparación del enlace forzado completo antes/después da los mismos tamaños; confirma que este cambio de SRAM no añade código medible. El futuro controlador y backend de snapshots, si se instancian estáticamente, añaden al menos 16 B y todavía faltan estado de silencio, diagnóstico y la rama SAVE real. Ese coste **no** está en las cifras forzadas. No se reservaron buffers de página. Hay 396 B sin asignar; al menos 16 B se consumirían con las dos instancias mencionadas. No colocar una tabla de 1 KiB ni otros buffers grandes en SRAM. Las tablas de punteros en `.data` y `osc` son oportunidades de estudio posteriores, pero se dejaron intactas por su relación con DSP y tiempo de acceso.

## Reproducción y riesgos pendientes

Para reproducir la medida, compilar el objetivo **ELF**, sin recetas de instalación, con la imagen Docker indicada y `BUILD_ROOT` externo, añadiendo `-fstack-usage -Wno-error` a GCC/G++; después consultar `arm-none-eabi-size -A`, `arm-none-eabi-nm -n` y el MAP. Los artefactos temporales de esta tarea se generaron fuera del repositorio y se eliminaron. La imagen cargable termina en `0x0801ABF0`, lejos de `0x0801F000`.

Pendiente para una fase autorizada de hardware: patrón de agua de pila sin sobrescribir marcos vivos, lectura de SP mínimo en audio y en cada error SAVE, pruebas de anidamiento de TIM1/SysTick/NMI, validación de rampa y ausencia de clics, latencia real de FPEC, alimentación y recuperación tras corte. La reserva de 1 KiB da margen nominal, pero no garantiza ausencia de desbordamiento en el código futuro. SAVE físico continúa bloqueado.
