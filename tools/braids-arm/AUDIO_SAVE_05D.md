# 05D — Silencio controlado de SAVE y prioridad de LOAD

Fecha: 2026-11-03. Compilación y pruebas offline. **SAVE físico sigue deshabilitado.** Esta tarea no accede al STM32 ni modifica páginas FLASH. La ruta LOAD conserva su respuesta directa.

## Implementación

`braids/audio_save_transition.h/.cc` contiene la máquina de estados sin memoria dinámica ni acceso a FLASH. Al confirmar YES, `Ui::ConfirmSave()` toma una pareja coherente de lecturas ADC combinadas, fija ranura, nombre, SHAPE y TIMBRE/COLOR **efectivos** en un candidato de 18 B y entra en BUSY. Como potenciómetros y CV ya están combinados por el ADC, esa captura puede contener la fase de CV del instante de confirmación; no se infiere un valor base independiente. La captura no modifica el snapshot activo ni `SettingsData`. En `APPLICATION` nunca se llama a `SnapshotWriter` ni a `FpecController`; la simulación termina en FAIL incluso si su temporizador llega a cero.

| Estado | Trabajo | Salida |
| --- | --- | --- |
| IDLE/CAPTURE | Sonido normal; congelar candidato tras YES | FADE_OUT |
| FADE_OUT | `TIM1_UP_IRQHandler` reduce ganancia 128/32768 por muestra durante 256 muestras | PARK_REQUESTED |
| PARK_REQUESTED/AUDIO_PARKED | Hilo principal detiene actualización TIM1, limpia pendiente y comprueba `SPI2.BSY=0` y `TXE=1`; la última muestra ya escribió el punto medio DAC | STORAGE_SIMULATED o SPI_FAULT |
| STORAGE_SIMULATED/VERIFY_SIMULATED | Espera simulada parametrizable, sin controlador FLASH; la aplicación usa 75 ms | FADE_IN con resultado no persistido |
| FADE_IN | Limpiar buffers y flags de trigger, rellenar dos bloques antes de reactivar TIM1 y subir ganancia en 256 muestras | ERROR/UNCERTAIN/COMPLETE |
| ERROR/UNCERTAIN/COMPLETE | Vaciar eventos, presentar FAIL/UNC según resultado, rearmar la máquina | IDLE |

`Abort()` revierte una rampa en curso o recupera desde silencio para errores ordinarios. Un timeout SPI entra en SPI_FAULT, mantiene TIM1 aparcado y exige pulsación larga más nueva transferencia del código central verificada antes de FADE_IN. Durante BUSY, SysTick sigue actualizando el reloj y el OLED; `Ui::Poll()` consume encoder sin encolar acciones y `Ui::DoEvents()` descarta eventos pendientes. No se conserva un clic corto al soltar una pulsación larga o una pulsación hecha durante BUSY. TIM1 sigue activo durante FADE_OUT y FADE_IN; solo se detiene tras alcanzar silencio digital. No se ejecuta CRC, borrado, programación ni validación de página en la ISR de audio.

La parada de TIM1 suspende además el escaneo ADC externo y puede perder flancos TRIG; al reanudar se descarta el estado de borde acumulado. El audio seleccionado y sus bases virtuales no se sustituyen. El punto medio digital 32768 necesita validación analógica en la placa; la simulación no demuestra ausencia de clic, retención del DAC ni estabilidad con CV/TRIG activos. La espera SPI está acotada en iteraciones, no en tiempo real. Si falla, no se reanuda el audio automáticamente ni se afirma silencio analógico. Un fallo de SysTick o de CPU durante el aparcamiento no puede demostrarse recuperable offline.

## LOAD separado

`Ui::OnClick()` en el navegador toma una pareja ADC coherente mediante `ReadCvPair()` y llama a `SnapshotEngine::LoadSlot()` desde el hilo principal. La navegación solo usa `InspectSlot()` y no cambia sonido. LOAD lee un registro de 15 B del banco seleccionado, comprueba CRC y SHAPE, y actualiza el estado editable en el mismo hilo que `RenderBlock()`; TIM1 solo reproduce buffers ya calculados. No pasa por `AudioSaveTransition`, no atenúa, no espera 75 ms y no escribe FLASH. Un rechazo conserva el sonido anterior. La selección de bancos completa ocurre en el arranque, fuera de audio.

No hay medida temporal de LOAD en STM32. Desde la **detección del clic al soltar**: SysTick detecta la liberación en el siguiente muestreo de 1 ms, después intervienen la cola y el hilo principal, y los parámetros nuevos llegan al siguiente `RenderBlock()`. Cada bloque tiene 24 muestras a 96 kHz (**0,25 ms**); la cola circular puede añadir aproximadamente dos bloques (**0,5 ms**) hasta oírlo, más el tiempo de decodificación y renderizado. Es una **estimación estructural**, sin cota máxima garantizada si el hilo principal se retrasa. La pulsación requiere antes unas ocho muestras de antirrebote para reconocerse; la latencia perceptiva desde el gesto completo sigue pendiente de hardware. No se añadieron fundidos a LOAD. Cualquier clic entre SHAPES se medirá en hardware; solo si aparece se estudiará una rampa mínima exclusiva del cambio de algoritmo.

La espera de SAVE es independiente: **256/96000 = 2,667 ms** de bajada, **75 ms** de almacenamiento simulado en la aplicación y **2,667 ms** de subida; total nominal **80,33 ms**, más sondeo, alineación al milisegundo, limpieza y renderizado previo. Las pruebas de la clase cubrieron también 40, 100 y 200 ms (totales nominales 45,33, 105,33 y 205,33 ms). Ninguno de esos valores es la duración física de un borrado/programación. 05B estimó 39,72–74,51 ms solo de operaciones FLASH; falta medir el SAVE completo real.

## Pruebas offline

- ASan/UBSan de `AudioSaveTransition`: 40/75/100/200 ms × cinco resultados × 50 repeticiones, captura congelada, rampa de 256 muestras, inversión por error a mitad de rampa, silencio al aparcar y reinicio tras error: **PASS**. La prueba comprueba continuidad de la envolvente para muestra constante de amplitud 12.000; no representa el DAC analógico.
- ASan/UBSan de `SnapshotEngine` con página simulada: 38 cargas sucesivas de SHAPES permitidos, parámetros coherentes y rechazo de ranura vacía sin cambiar identidad: **PASS**. Prueba de motor offline con ASan: 114 renderizados/transiciones (38 × 3), 64 bloques por SHAPE: **PASS**.
- El motor original, con UBSan de recuperación, informa desplazamientos a la izquierda de valores negativos en `analog_oscillator.cc` y `digital_oscillator.cc`, además de desbordamientos con signo en `digital_oscillator.cc` y `stmlib/utils/dsp.h`. Con `-fno-sanitize-recover=undefined` se detiene en `analog_oscillator.cc:182`. Estas operaciones heredadas impiden declarar que el DSP completo pasa UBSan; 05D no altera algoritmos.
- Compilación ARM GCC 4.8.3 en Docker: **PASS**. `nm` del ELF operativo no contiene `FpecController`, `SnapshotWriter::SaveSlot`, `ParsimoniousSave` ni funciones de borrado/programación FLASH. La aplicación no genera imagen de instalación en este procedimiento.

Las pruebas temporales estaban en `/tmp/braids-05d-20261103` y se retiraron. El rechazo real de eventos UI, el valor analógico del DAC, las interrupciones y la latencia de clic requieren instrumentación física; los tests de estado no los demuestran.

## Memoria y pila

Enlace operativo ARM con `-fstack-usage`, GCC 4.8.3, contenedor `braids-arm-audit:4.8.3`; comparación con 05C:

| Medida | Antes (05C) | 05D | Cambio |
| --- | ---: | ---: | ---: |
| `.text` (incluye `.rodata`) | 92.356 B | 93.536 B | +1.180 B |
| `.data` | 812 B | 812 B | 0 |
| `.bss` (incluye pila) | 19.272 B | 19.308 B | +36 B |
| Imagen cargable | 93.168 B | **94.348 B** | +1.180 B |
| SRAM asignada | 20.084 B | **20.120 B** | +36 B |
| Margen hasta `0x0801F000` | 17.424 B | **16.244 B** | −1.180 B |
| SRAM libre sobre `.bss` | 396 B | **360 B** | −36 B |

Imagen desde `0x08004000` hasta `0x0801B08C`. `_sstack=0x2000032C`, `_estack=_sbss=0x2000072C`, `_ebss=0x20004E98`; fin de SRAM `0x20005000`. Primer vector MSP = `0x2000072C`. La reserva de pila de **1.024 B** está entre `.data` y el resto de `.bss`, sin superposición estática; el espacio alto de 360 B no amplía la pila. `audio_save_transition` ocupa 26 B de `.bss`, más contador/referencia y alineación.

Marcos `.su` medidos: `TIM1_UP_IRQHandler` 24 B, `RenderBlock` 48 B, `ServiceAudioSaveTransition` 24 B, `Ui::ConfirmSave` 32 B, `AudioSaveTransition::BeginCapture` 24 B, `Ui::Poll` 24 B, `Ui::RefreshDisplay` 64 B. Ruta de captura en hilo: ~136 B; con SysTick y TIM1 anidados, ~272–280 B. Renderizado normal con anidamiento razonable: ~460–468 B. El rellenado antes de reanudar añade 24 B de `Service` a la ruta de renderizado, pero TIM1 está parado; estimación ~428–436 B con SysTick. El cálculo parte de 05C y de `.su`; no prueba máximo real. La ruta SAVE **física** no está enlazada y su pila no se ha medido. La cota de aceptación previa de 05C (≤768 B con margen ≥256 B) permanece pendiente, incluidas excepciones, llamadas indirectas e instrumentación física.

Para reproducir el enlace sin generar BIN ni WAV: montar el repositorio solo lectura en `/src`, un `BUILD_ROOT` externo en `/audit`, ejecutar el objetivo `/audit/build/braids/braids.elf` de `braids/makefile` en `braids-arm-audit:4.8.3` con `/opt/arm-4.8.3/bin/arm-none-eabi-gcc/g++` y `-fstack-usage -Wno-error`; consultar `arm-none-eabi-size -A`, `nm` y el MAP. Los scripts de envoltura temporales se retiraron junto con los tests.

## Dictamen y siguientes verificaciones

**PREPARADO PARA PRUEBA EN HARDWARE de la transición de silencio; SAVE físico permanece BLOQUEADO.** Antes de conectarlo: comprobar con osciloscopio que el DAC queda realmente en centro y que la rampa no hace clic con los 38 SHAPES; medir LOAD desde clic hasta primer bloque audible, transición entre SHAPES, tiempo de parada/reinicio TIM1, CV/TRIG perdidos, latencia del OLED, mínimo MSP y pila con interrupciones, y duración/fallos FPEC bajo alimentación controlada. El controlador físico debe permanecer desconectado hasta verificar las copias externas y el procedimiento de instalación de 04H.2. La simulación SysTick nunca debe convertirse en timeout físico de FLASH.

## Actualización 05D.3 — timeout SPI y referencias CV

El diagnóstico de 05D.2 detectó y corrigió el orden de bloques al reanudar: ahora los bloques 0 y 1 precargados son los primeros reproducidos. 05D.3 añade `kSpiFault` y `kSpiRecoveryRequested`. Ante timeout de `BSY=0/TXE=1`, TIM1 queda parado; la pantalla alterna `SPIF` y `HOLD`. Una pulsación larga solicita **un** reintento acotado. Primero se comprueba que SPI está libre; después se transmite `32768` y se espera otra vez su finalización. Cualquier fallo regresa a `SPIF` sin reanudar. No se afirma que el DAC esté analógicamente silenciado mientras SPI permanezca bloqueado. Ninguna de estas rutas altera el snapshot activo ni accede a FPEC.

LOAD reutiliza `Ui::ReadCvPair()`, ya usado por SAVE. El contador de secuencia alrededor de `UpdateCv()` evita combinar TIMBRE de un barrido ADC y COLOR de otro cuando TIM1 interrumpe la lectura. No añade fundido ni espera temporizada. Si el ADC cambia **después** de capturar la pareja, el movimiento posterior sigue modulando los valores virtuales con la diferencia correspondiente; esto no se puede eliminar sin separar físicamente potenciómetro y CV.

Pruebas temporales ASan/UBSan: sondeo SPI que termina, timeout de 1.000 lecturas antes de confirmar silencio, periférico persistentemente ocupado, nuevo timeout tras intentar transmitir el centro, pulsación larga de la UI que solicita recuperación y conservación del candidato; **PASS**. Se compiló y probó el `Ui::ReadCvPair()` real con 1.000 parejas completas; una página simulada comprobó dos LOAD consecutivos, cambio ADC entre captura y carga, navegación sin cambio sonoro y rechazo de ranura vacía; **PASS**. Esto no simula fielmente registros SPI, IRQ simultáneas ni nivel analógico del DAC.

Enlace ARM GCC 4.8.3 posterior: `.text` 94.024 B, `.data` 812 B, `.bss` 19.308 B; imagen **94.836 B**, fin `0x0801B274`, margen FLASH **15.756 B**. SRAM asignada **20.120 B**, libre arriba **360 B**, reserva MSP **1.024 B**. `ServiceAudioSaveTransition()` conserva marco `.su` de 24 B y `Ui::ReadCvPair()` 4 B. La ruta física de SAVE sigue sin enlazarse ni medirse. El ELF operativo no contiene FPEC ni escritor de snapshots. Las pruebas y objetos temporales de 05D.3 se retiraron.
