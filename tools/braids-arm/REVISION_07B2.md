# 07B2 — revisión tras primera prueba física de µBraids Rev 2

Estado: firmware compilado y paquete offline preparado; **no instalado**. La
intervención física y la primera operación FPEC requieren revisión previa del
informe y medición controlada. No se modificaron bootloader, linker, formato de
snapshot, motor DSP, calibración ni ATmega.

## Diagnóstico y cambios

- El encoder de Rev 2 entrega la fase opuesta a la convención de `Ui::Poll()`.
  Se invirtió el incremento solo en la aplicación. El orden y los IDs de los
  38 SHAPES se mantienen.
- `WTBL` es el ID original 37 guardado como SHAPE global en los 96 B migrados.
  No es el último algoritmo: el último seleccionable es `CLOU` (ID 44). El
  editor muestra el sonido realmente activo; forzar `CSAW` al abrirlo causaría
  un cambio audible y rompería la conservación del ajuste global. No se hizo.
- `Display::Print()` podía ser interrumpido por SysTick a mitad de copiar los
  cuatro glifos. Ahora publica la copia con interrupciones momentáneamente
  enmascaradas, preservando PRIMASK. La corrección elimina esa carrera; la
  captura asincrónica de segmentos por el ATmega y la calidad eléctrica del
  OLED siguen pendientes de comprobar en placa.
- SAVE y SAVE AS capturan en YES SHAPE, nombre y TIMBRE/COLOR efectivos de una
  pareja ADC coherente. El ADC combina potenciómetro y CV: una CV conectada
  puede quedar incorporada al valor base guardado. La pantalla muestra BUSY;
  el audio baja en 256 muestras, se confirma el centro del DAC por SPI, se
  aparca TIM1 y se enmascaran IRQ/SysTick durante FPEC. El backend tipado solo
  puede borrar/programar `F400` o `FC00`. Se verifica el banco nuevo y se
  confirma la última media palabra; éxito actualiza identidad y referencias
  ADC, error mantiene identidad y bloquea siguientes SAVE hasta reinicio.
  Resultado incierto se muestra como `UNC`. Si FLASH queda ocupada, el audio
  permanece aparcado hasta que se pueda bloquear el controlador; requiere
  recuperación explícita. Esto no demuestra silencio analógico.
- Con `NONE` y dos bancos válidos vacíos, SAVE AS ahora puede crear el primer
  snapshot con el SHAPE global, los valores efectivos y nombre inicial `P01`
  a `P64`. SAVE sin ranura activa falla. NAME edita en RAM y requiere SAVE para
  persistir. LOAD sigue siendo lectura individual sin fundido ni escritura.
- Antes de iniciar SAVE se exigen almacenamiento nuevo completo, dos bancos
  globales válidos, marcadores de migración y bytes 20–39 de calibración
  idénticos en ambas copias y en SettingsData activo. `Settings::Save()`,
  `Reset()` y `Calibrate()` permanecen bloqueados.

## Validación offline

- GCC ARM 4.8.3, Docker `braids-arm-audit:4.8.3`: compilación forzada PASS.
  ELF/BIN/MAP guardados en el paquete 07B2; `SnapshotWriter::SaveSlot` y
  `FpecController::{Erase,Program}` están realmente enlazados.
- Prueba temporal ASan/UBSan: 493 posiciones de fallo de programación y un
  guardado completo, incluidos fallos en el marcador; primera ranura desde
  NONE, sobreescritura, SAVE AS, nombre de 10 caracteres, LOAD, 64 ranuras
  ocupadas con preservación de las otras 63, rechazo de SHAPE retirado,
  preflight de calibración y fallo incierto con bloqueo de reintento: PASS.
  Los archivos temporales se retiraron.
- Verificador offline de instalación: PASS para baseline 07B1 y nueva imagen
  completa. Una mutación sintética en `0x0801F414` fue rechazada. El
  bootloader y los 4 KiB de almacenamiento, incluidas ambas copias de
  calibración, son idénticos byte a byte entre la imagen anterior y la nueva.

| Recurso | Resultado |
| --- | ---: |
| `.text` (incluye `.rodata`) | 98.564 B |
| `.data` | 4 B |
| `.bss` (incluye pila reservada) | 19.360 B |
| BIN cargable | 98.568 B |
| Margen hasta `0x0801F000` | 12.024 B |
| SRAM asignada / libre alta | 19.364 / 1.116 B |
| Reserva de pila MSP | 1.024 B |

`-fstack-usage` del GCC 4.8.3 midió 56 B en el servicio, 72 B en
`SaveCapturedSlot`, 112 B en el escritor, 40 B en reapertura, 56 B en
validación de página, 64 B en decodificación y 24/32 B en borrado/programación
FPEC. La cadena de SAVE se estima en torno a 440–470 B, con IRQ enmascaradas
durante el escritor. Es una estimación estática; faltan marca de agua de MSP,
errores/excepciones y comprobación con el firmware ejecutándose.

## Riesgos y parada

El [PM0075 de ST](https://www.st.com/resource/en/programming_manual/pm0075-stm32f10xxx-flash-memory-microcontrollers-stmicroelectronics.pdf)
establece que las lecturas de FLASH bloquean el bus durante programación o
borrado, por lo que el timeout de sondeo no es una cota temporal independiente.
La duración de SAVE, el nivel analógico del DAC, el comportamiento de OLED
durante la pausa y los fallos por alimentación requieren medición física. Un
primer `FAIL`, `UNC`, `FPEC`, corrupción de página, cambio de calibración o
anomalía de audio exige detener nuevos SAVE y conservar el volcado completo.
