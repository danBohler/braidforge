# 04G.1 — Auditoría de pila, SRAM e interrupciones

Fecha: 2026-11-03. Auditoría estática y compilación offline del árbol de trabajo actual. No se ha usado hardware ni se ha generado una imagen para grabación. Los bloqueos de migración ya indicados en `tools/braids-legacy/MIGRATION_SIM.md` siguen abiertos.

## Método y alcance

Compilación limpia del objetivo `braids.elf` con la imagen Docker `braids-arm-audit:4.8.3`, `-fstack-usage` añadido a `CCFLAGS` y salida fuera del repositorio. El GCC 4.8.3 avisa de que no puede calcular la pila de `__get_PSP` en `core_cm3.c`; se añadió `-Wno-error` solo para permitir esa unidad. `__get_PSP` no figura entre los símbolos retenidos. Se analizaron los `.su`, el mapa, símbolos y desensamblado del ELF, incluyendo saltos finales `b.w` y las tablas de punteros de renderizado. Las llamadas indirectas del renderizador se modelaron contra todos los renderizadores enlazados, de forma conservadora. No se ha demostrado un límite superior formal: código ensamblador, biblioteca, anidamiento real y optimización al conectar almacenamiento requieren más validación.

Repetición independiente: GCC `4.8.3 20140228`, 52 ficheros `.su`, compilación limpia con `/src` montado en solo lectura y `BUILD_ROOT=/audit/build/` fuera del repositorio. Los envoltorios temporales de `CC` y `CXX` añadieron `-fstack-usage -Wno-error` al final de cada comando; se solicitó exclusivamente el objetivo ELF. `.text`, `.data`, `.bss` y los símbolos de límites coincidieron exactamente con el ELF anterior. La diferencia de hash del ELF se limita a que incluye rutas y metadatos de depuración distintos; esta comparación no demuestra identidad binaria de ejecución. Los ficheros temporales se retiraron tras la auditoría.

Una compilación aparte de `ui.cc` y `snapshot_engine.cc` sin `APPLICATION` midió las ramas de SAVE habilitado, pero **no** es el firmware final ni está enlazada con un backend físico. El análisis de estrés temporal comprobó aritmética de SRAM y anidamientos y no añadió código al firmware. No se encontraron ciclos recursivos en el grafo de llamadas directas enlazado ni en las tablas de renderizado examinadas. Ningún `.su` analizado declara reserva dinámica.

## Memoria del ELF enlazado

| Medida | Bytes | Detalle |
| --- | ---: | --- |
| `.text` (código, vectores y constantes) | 92.356 | Inicio `0x08004000` |
| `.data` | 812 | SRAM `0x20000000–0x2000032b`; también ocupa flash |
| `.bss` | 19.272 | Incluye 512 bytes reservados para pila |
| SRAM estática total | **20.084 / 20.480** | Quedan 396 bytes por encima de `_ebss` |
| Imagen cargable en flash | **93.168 / 110.592** | Termina en `0x0801abf0` exclusivo; quedan 17.424 bytes antes de `0x0801f000` |

`_sstack=0x2000032c`, `_estack=_sbss=0x2000052c`, `_ebss=0x20004e74`, fin físico de SRAM `0x20005000`. La pila principal crece desde `_estack` hacia `.data`; los 396 bytes libres por encima de `_ebss` no amplían la pila. El arranque no borra la reserva de pila: inicia SP en `_estack` y pone a cero desde `_sbss`. Los principales objetos retenidos son `osc` 16.976 B (`0x4250`), `ws` 1.028 B, `audio_samples` 192 B, `sync_samples` 96 B, `ui` 216 B, `settings` 100 B y `snapshot_engine` 60 B. Las tablas de punteros de funciones en `.data` ocupan 72, 280 y 384 B para osciladores analógico, digital y macro, respectivamente. No hay dos páginas de snapshots de 1 KiB en RAM; el lector usa vistas de flash.

El enlazador descarta `snapshot_writer::SaveSlot`, `global_storage::Save`, `storage_migration_sim::Migration::Advance` y el backend FPEC físico. El `SaveSlot` de `APPLICATION` devuelve `kSnapshotSaveDisabled`, y `Settings::Save/Reset/Calibrate` devuelven error sin escritura. Las cifras finales de flash y SRAM **no** incluyen una ruta de escritura física conectada.

## Cadenas de pila

Los valores son suma de marcos `.su` para una ruta concreta, sin contar todavía interrupciones salvo donde se indica. No son máximos demostrados en hardware.

| Operación | Cadena representativa más profunda | Bytes en hilo | Interrumpible |
| --- | --- | ---: | --- |
| Audio, cota conservadora por máximos indirectos | `main(16) → RenderBlock(48) → Macro::Render(16) → [macro máximo: RenderSawComb(32)] → Digital::Render(40) → [digital máximo: RenderCymbal(168)] → ComputePhaseIncrement(4)` | **324** | Sí; combina máximos que no ocurren juntos |
| Audio, ruta factible identificada | `main(16) → RenderBlock(48) → Macro::Render(16) → RenderDigital(12) → Digital::Render(40) → RenderCymbal(168) → ComputePhaseIncrement(4)` | **304** | Sí |
| ADC externo y DAC | `TIM1_UP_IRQHandler(20)`, con DAC, puerta, `Adc::PipelinedScan` y `Ui::UpdateCv` integrados | 20 + 32 de entrada de excepción | TIM1 prioridad máxima configurada; no hay ISR ADC |
| ADC interno | ADC1 continuo con DMA1 canal 1, sin IRQ habilitada | Sin marco de ISR ADC | La DMA escribe el global `internal_adc` |
| SysTick/display | `SysTick_Handler(0) → Ui::Poll(24) → Encoder::Debounce(24)` | 48 + 32 de entrada de excepción | TIM1 puede interrumpirlo |
| Navegación y carga | `main(16) → DoEvents(24) → OnClick(40) → LoadSlot(48) → ReadSlot(8) → DecodeRecord(64) → RecordCrc(4)` | **204** | Sí |
| NAME | `main(16) → DoEvents(24) → OnClick(40) → SetName(64) → EncodeRecord(56) → RecordCrc(4)` | **204** | Sí |
| SAVE / SAVE AS actual | `main(16) → DoEvents(24) → OnClick(40) → ConfirmSave(16) → SaveSlot(0)` | **96** | Sí; ambos devuelven «deshabilitado» |
| RANDOM TCOL / ALL | `main(16) → DoEvents(24) → OnClick(40) → GenerateRandom(40) → ApplyRandomized(20)` | **140** | Sí; ALL añade bucles de selección, no más pila en esta ruta |
| Validación de bancos en arranque | `main(16) → Init(48) → Settings::InitFromMemory(88) → Reader::OpenMemory(40) → ValidatePage(8) → ValidatePageContent(56) → DecodeRecord(64) → RecordCrc(4)` | **324** | Antes de habilitar TIM1/SysTick |
| Escritura transaccional hipotética | `main(16) → DoEvents(24) → OnClick(40) → ConfirmSave(24) → Engine::SaveSlot(96) → Writer::SaveSlot(112) → Reader::OpenMemory(40) → ValidatePage(8) → ValidatePageContent(56) → DecodeRecord(64) → RecordCrc(4)` | **484** | Sí; **no enlazada**; cifras de `ConfirmSave` y `Engine` proceden de compilación alternativa sin `APPLICATION` |

El escritor transaccional usa un reemplazo local de 15 B y cabecera local de 24 B; `Writer::SaveSlot` declara 112 B de marco. `SnapshotEngine::SetName` usa un candidato y un registro local, con marco de 64 B. `DecodeRecord` usa un nombre temporal de 11 B, marco de 64 B. De los renderizadores enlazados, `RenderCymbal` declara 168 B y `RenderHarmonics` 152 B; `RenderSnare` y `RenderVowelFof` aparecen en los `.su` de sus objetos, pero se descartan en este enlace. `RenderSawComb` selecciona `RenderComb`, cuyo marco es 32 B; por eso la cadena de 324 B anterior es una cota conservadora y no una ejecución posible. `InternalAdc::Init` declara 96 B por estructuras de configuración locales, pero se ejecuta antes de iniciar interrupciones de audio. No hay `alloca` ni VLA visibles en estas rutas.

`Migration::Advance` (64 B), `InitializeSnapshot` (80 B), `global_storage::WriteNew` (80 B), `global_storage::Save` (40 B) y el backend FPEC (`Erase` 24 B, `Program` 32 B) están compilados en objetos pero descartados por el enlace. Su pila completa, incluyendo despacho virtual y todas las rutas de error, **no está acotada para firmware de producción**. El simulador no reemplaza una medida en el STM32.

## Prioridades y anidamiento

`System::Init` establece grupo NVIC 2 (2 bits de preempción y 2 de subprioridad) y TIM1_UP en prioridad de preempción 0, subprioridad 0. `SysTick_Config` fija SysTick en prioridad 15 (la más baja). Por tanto, TIM1 puede interrumpir tanto el hilo como SysTick; SysTick puede interrumpir el hilo, pero no TIM1. No hay otra IRQ ADC/DMA activada en este firmware. Cada entrada normal de excepción Cortex-M3 apila 32 B; la alineación puede añadir 4 B por entrada.

Modelo conservador para el enlace actual: 324 B de audio + entrada SysTick 32 B + SysTick 48 B + entrada TIM1 32 B + TIM1 20 B = **456 B**. Con dos ajustes de alineación, hasta **464 B**, dejando solo 48 B nominales dentro de la reserva. La ruta factible identificada de `RenderCymbal` suma **436–444 B** con las mismas interrupciones; no se ha demostrado que sea el máximo factible global. Para la ruta SAVE conectada, la misma cuenta sería **484 + 132 = 616 B** (hasta 624 B con alineación), al menos 104 B sobre la reserva. Esta última cifra es una proyección entre compilaciones y debe repetirse sobre el enlace real antes de activarla. La reserva actual tampoco dispone de una guarda ni de un registro de máximo uso.

## Coste aislado del código de escritura física

Se reenlazaron los mismos objetos ARM fuera del repositorio con `--gc-sections`. El enlace de control reprodujo `.text` 92.356 B, `.data` 812 B y `.bss` 19.272 B. Al forzar las tablas virtuales de `FpecController`, `GlobalBackend` y `SnapshotBackend`, `.text` subió a **93.608 B** (+1.252 B); `.data` y `.bss` no cambiaron. Forzando además `snapshot_writer::SaveSlot` y `global_storage::Save`, `.text` fue **95.488 B** (+3.132 B frente al enlace de control), imagen cargable **96.300 B**, margen de flash **14.292 B**. Esto mide solo código retenido: no instancia controladores, no sustituye la rama `APPLICATION` que rechaza SAVE y no prueba el coste de una ruta física completa ni su RAM/pila en ejecución. Una compilación separada de `ui.cc` y `snapshot_engine.cc` con `APPLICATION=FALSE` confirmó marcos de 24 B y 96 B para `ConfirmSave` y `Engine::SaveSlot` respectivamente.

## Bloqueos y correcciones propuestas

1. **Pila actual sin garantía.** Aunque la suma instrumentada de 456–464 B cae por debajo de 512 B, el margen es de 48–56 B y el análisis no cubre completamente ensamblador, biblioteca, fallos y comportamiento real. Instrumentar un patrón de agua en la reserva, medir el mínimo SP bajo todas las formas de onda, navegación e interrupciones, y revisar el desensamblado de cualquier nueva ruta. Antes de instalar, demostrar un límite superior con margen suficiente o liberar SRAM y reservar una pila mayor en una revisión posterior del linker.
2. **SAVE conectado desbordaría la reserva según el modelo.** La rama de escritura, actualmente descartada, proyecta 616–624 B con anidamiento. Reducir marcos y profundidad de validación/escritura, eliminar temporales simultáneos y recalcular sobre el enlace final; revisar explícitamente la política de interrupciones. No conectar el backend físico a SAVE en el estado actual.
3. **FLASH y audio.** `FpecController::Erase/Program/Wait` espera `FLASH_SR_BSY` en código situado en flash. [PM0075 de ST](https://www.st.com/resource/en/programming_manual/pm0075-stm32f10xxx-flash-memory-microcontrollers-stmicroelectronics.pdf) especifica que una lectura de flash durante escritura/borrado detiene el bus. La [hoja de datos STM32F103x8/xB](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf) indica 20–40 ms para borrar una página de 1 KiB y 40–70 µs para programar una media palabra. TIM1 está configurado a 96 kHz, período de 10,4 µs: incluso una sola programación excede ese período y el borrado puede bloquear miles de muestras. Los contadores de sondeo no son tiempos máximos verificados. `snapshot_writer::SaveSlot`, `global_storage::WriteNew` y la migración llamarían a esa ruta si se conectasen. Diseñar una ventana de audio controlada o una ejecución desde RAM con presupuesto real de tiempo y espacio; medir en hardware antes de habilitar escritura. El SAVE actual no escribe y no presenta este bloqueo.
4. **SRAM muy ajustada.** Solo 396 B quedan tras la asignación estática; no cabe añadir buffers de páginas en RAM. Revisar primero el gran estado global `osc`, el `ws` de 1.028 B y las tablas de punteros en `.data`, comprobando vida útil y rendimiento antes de cualquier cambio. Mantener lectura directa de flash y buffers pequeños.
5. **Bloqueos previos de migración.** La documentación de 04F exige copia externa verificada, guardia de escrituras antiguas, recuperación tras reinicio y pruebas físicas. Esta auditoría no los resuelve ni autoriza instalar el firmware.

Resultado: **pila pendiente de validación en hardware; firmware no apto para instalación ni para activar SAVE físico**. No se modificaron linker, bootloader ni código de producción en esta auditoría.
