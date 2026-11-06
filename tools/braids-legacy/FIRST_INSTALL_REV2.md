# Primera instalación en Magpie microBraids Rev 2: preparación offline

Este documento prepara una futura intervención. **No autoriza ni ejecuta ninguna conexión, borrado o programación.** El proyecto conserva el bootloader de audio, el ATmega328P del OLED y la calibración del STM32. SAVE físico permanece deshabilitado. El plan requiere una revisión presencial de la placa y una copia completa comprobada antes de cualquier escritura.

## Conexión prevista y comprobaciones previas

El esquema Rev 2 identifica JP2 como conector de depuración del **STM32F103CBT6**, 2 × 5 pines, paso 1,27 mm. El ISP del ATmega es otro conector y no participa en esta operación. El esquema numera JP2 así:

| JP2 | Señal de la placa | ST-LINK/V2 original, CN3 de 20 pines | Uso previsto |
| --- | --- | --- | --- |
| 1 | +3V3 | 1, VAPP | Referencia de tensión del objetivo; no inyectar 5 V |
| 2 | JTMS/SWDIO | 7, TMS_SWDIO | Datos SWD |
| 3, 5, 7, 9 | GND | GND, por ejemplo 4, 6, 8 o 10 | Masa común |
| 4 | JTCK/SWCLK | 9, TCK_SWCLK | Reloj SWD |
| 6 | JTDO/SWO | 13, TDO_SWO | Opcional; no necesario para lectura |
| 8 | JTDI | Sin conexión SWD | No conectar |
| 10 | RESET/NRST | 15, NRST | Reset del STM32 |

**Orientación pendiente:** el número 1 del esquema no confirma la orientación del conector montado, la serigrafía de esta unidad ni el cable. Antes de conectar, identificar físicamente pin 1 y verificar continuidad de GND, +3V3, SWDIO, SWCLK y NRST contra la placa real; comprobar el mapeo del adaptador 20 pines 2,54 mm a 10 pines 1,27 mm y su cable IDC. Confirmar la revisión de PCB, la tensión real de alimentación y que la conexión no alimenta accidentalmente el módulo por una segunda vía. El pin 19 de CN3 es una salida de 3,3 V del ST-LINK/V2 original y **no sustituye** a VAPP del pin 1. Los clones pueden tener otro pinout: verificar el modelo concreto, sin aplicar esta tabla a ciegas.

Fuentes: [esquema Rev 2 de Magpie](https://github.com/MagpieModular/microBraids/blob/master/Hardware/ubraids_v2_schem.pdf) y [ST UM1075, tabla de CN3](https://www.st.com/resource/en/user_manual/um1075-stlinkv2-incircuit-debuggerprogrammer-for-stm8-and-stm32-stmicroelectronics.pdf).

## Inventario y copia de seguridad futuros: solo lectura

1. Con el cableado ya verificado, identificar dispositivo, tamaño de Flash, alimentación y estado de RDP/WRP con una herramienta ST en **modo de consulta**. Registrar la identificación y los option bytes sin modificarlos. Si la protección de lectura impide el volcado, **detenerse**: quitar RDP puede producir borrado masivo. No utilizar recuperación automática, cambio de option bytes ni conexión que pida desbloquear el dispositivo. Véase [ST PM0075, §2.4](https://www.st.com/resource/en/programming_manual/pm0075-stm32f10xxx-flash-memory-microcontrollers-stmicroelectronics.pdf).
2. Leer dos veces, de forma independiente, exactamente `0x20000` bytes desde `0x08000000`. Conservar los dos archivos originales de 128 KiB, sin editarlos. Registrar hora, identificador y SHA-256 de cada uno; comparar byte a byte. Una lectura de solo 4 KiB **no** sirve como copia para recuperar bootloader y aplicación.
3. Conservar ambos volcados en ubicaciones independientes y verificar que vuelven a leerse con el mismo hash. Respaldar además cualquier ajuste/firmware AVR por separado si se decide intervenir en el ATmega; el volcado STM32 no lo contiene. Esta instalación no requiere programador AVR porque no se modifica el ATmega.
4. Analizar los 4 KiB `0x0801F000–0x0801FFFF` con la herramienta existente. Exigir selección inequívoca del último registro antiguo válido de 100 bytes, sus 96 bytes `SettingsData` exactos y los 20 bytes de calibración en posiciones 20–39. Comprobar también los registros 10, 20 y 30, que cruzan páginas. La suma antigua y las comprobaciones de rango permiten verificar conservación y plausibilidad, pero no prueban la precisión física de la calibración. Si el historial o los bytes de calibración no son verificables, detenerse.

Ejemplo **solo con archivos sintéticos** (estos comandos no se conectan al módulo):

```sh
python3 -B tools/braids-legacy/inspect.py /tmp/sintetico_lectura_1.bin --compare /tmp/sintetico_lectura_2.bin
python3 -B tools/braids-legacy/prepare_installation.py /tmp/sintetico_lectura_1.bin /tmp/sintetico_lectura_2.bin --app-elf build/braids/braids.elf --app-bin build/braids/braids.bin --output-dir /tmp/braids_sintetico_preparado
```

La ruta concreta del ELF/BIN depende de la compilación; ambos deben ser del mismo enlace. `prepare_installation.py` exige dos archivos completos distintos e idénticos, vectores plausibles del bootloader, formato antiguo inequívoco, SHAPE global aún disponible, ELF/BIN coincidentes y fin de aplicación antes de `0x0801F000`. Bloquea huellas de bancos nuevos o migración parcial: en esos casos se necesita diagnóstico con la copia completa, no una primera instalación automática. El directorio de salida debe ser nuevo.

## Productos offline y significado

La herramienta produce `settings.bin` (96 bytes originales), `manifest.json` (orígenes, hashes, direcciones, generación y orden), cuatro `*.stage.bin` y cuatro `*.expected.bin` de 1024 bytes, más `storage.expected.bin` de 4096 bytes. Las imágenes `stage` dejan `0xFFFF` en la marca de confirmación; las `expected` contienen las marcas finales. Son **referencias para una futura verificación**, no imágenes que deban escribirse completas en un solo paso. En particular, la marca de confirmación se programa únicamente tras leer y verificar toda la página previa. El marcador de migración completa se añade al final de la secuencia. Antes de usar cualquier imagen, verificar sus SHA-256 contra el manifiesto y comparar `settings.bin` con los 96 bytes extraídos del primer volcado.

**No programar el ELF directamente:** el enlace ARM medido tiene `.text` en `0x08004000`, pero su primer segmento `PT_LOAD` físico empieza en `0x08000000` y abarca el área del bootloader. El manifiesto registra los segmentos y marca `elf_direct_programming_unsafe`. La futura programación selectiva debe partir exclusivamente del BIN comprobado contra `.text` y la imagen inicial de `.data`, con base explícita `0x08004000`.

La primera copia global se sitúa en F000 o F800 según el último registro antiguo elegido. Debe ser una página que no contenga **ninguno de sus 100 bytes**, incluso si el registro cruza un límite. La segunda copia global se crea después de verificar la primera. Solo entonces se preparan los bancos de snapshots vacíos. Si se interrumpe una etapa, suspender y diagnosticar la Flash leída frente a ambos originales y al manifiesto; no repetir un borrado a ciegas.

## Mapa y plan selectivo para una futura intervención

| Intervalo STM32 | Tamaño | Contenido | Política futura |
| --- | ---: | --- | --- |
| `0x08000000–0x08003FFF` | 16 KiB | Bootloader original | No borrar ni programar; comparar hash antes/después |
| `0x08004000–0x0801EFFF` | 108 KiB | Aplicación y espacio reservado para crecer | Programar solo páginas de aplicación necesarias, a la base `0x08004000`; verificar BIN, ELF, límite y lectura posterior |
| `0x0801F000–0x0801F3FF` | 1 KiB | Global A | Migración controlada; nunca tratar como aplicación |
| `0x0801F400–0x0801F7FF` | 1 KiB | Snapshots A | Inicialización controlada; nunca tratar como aplicación |
| `0x0801F800–0x0801FBFF` | 1 KiB | Global B | Migración controlada; nunca tratar como aplicación |
| `0x0801FC00–0x0801FFFF` | 1 KiB | Snapshots B | Inicialización controlada; nunca tratar como aplicación |

El ATmega328P y su firmware OLED están fuera del espacio STM32. El flujo futuro deberá usar operaciones **selectivas por página**, con selección explícita de dirección y verificación. El primer banco global sigue el orden calculado en `manifest.json`; después: segundo global, snapshot A, snapshot B y marcas finales de migración completa. En cada página: borrar únicamente la página designada; programar los datos sin marca de confirmación; leer y comparar; programar la media palabra de confirmación; releer y validar con los lectores del firmware. Al final, releer 128 KiB y comprobar bootloader intacto, aplicación idéntica al BIN en su intervalo, páginas finales idénticas a `storage.expected.bin`, ambas copias globales con los 96 bytes originales y calibración idéntica. Comprobar además que los option bytes no cambiaron; el ATmega debe quedar sin intervención.

Las páginas antiguas cuyos bytes no se han migrado no deben borrarse hasta tener al menos una copia nueva completa y verificada. La programación selectiva de la aplicación debe limitar el borrado a las páginas cubiertas por su imagen; no tocar la región de 4 KiB ni el bootloader. El orden entre aplicación y migración requiere un procedimiento operativo ensayado con fallos y recuperación: el equipo no debe arrancar normalmente en un estado intermedio sin una ruta de diagnóstico. **No usar** `upload_jtag` del makefile (incluye mass erase y usa una base errónea), mass erase por ningún otro medio, ni actualización por audio: el bootloader de audio no impone el límite de almacenamiento.

Una actualización posterior es otro caso: conservar los 4 KiB existentes byte por byte y actualizar únicamente las páginas necesarias de la aplicación, tras comprobar que ambos formatos nuevos son coherentes. No regenerar bancos vacíos, no reiniciar generaciones y no reutilizar el procedimiento de primera migración.

## Recuperación y capacidades tras la primera instalación

Una recuperación depende **exclusivamente de los dos volcados originales verificados**. Ante cualquier fallo: detener escrituras, obtener lectura de diagnóstico si RDP lo permite y cotejarla con los volcados y con las imágenes preparadas. Si es necesario restaurar, preparar un plan selectivo a partir del volcado original para cada página afectada, con readback byte a byte, sin tocar option bytes. Restaurar un volcado incompleto o de otra unidad no conserva calibración ni bootloader. Si el estado de la memoria impide determinar qué página contiene la única copia de calibración válida, detener la operación y no borrarla. No se adjunta ningún comando de recuperación ejecutable.

Con las 64 ranuras inicializadas como vacías y SAVE físico deshabilitado, se pueden evaluar arranque, motor, algoritmos disponibles, controles, CV, navegación y mensajes de error. No se puede cargar un snapshot válido ni guardar, renombrar persistentemente o probar recuperación real de presets. Un intento de SAVE debe informar fallo; no puede aparentar éxito. Los ensayos de sonido con CV y la pila/interrupciones siguen requiriendo validación posterior antes de uso en directo.

## Condiciones de parada antes del primer ST-LINK

- Falta confirmar en la placa concreta revisión, pin 1, continuidad, adaptador, cable y alimentación.
- No hay aún dos lecturas reales independientes y coincidentes; falta verificar RDP, WRP, chip y calibración real.
- No hay procedimiento físico de migración y reanudación tras cortes validado con los artefactos de esta unidad; las imágenes offline no sustituyen esa prueba.
- Debe validarse la lectura posterior de cada página, el orden de confirmación y la restauración selectiva sin mass erase.
- Debe revisarse el riesgo de ejecución, pila e interrupciones para el firmware que se instalaría; la compilación offline no demuestra funcionamiento eléctrico ni temporal.

Hasta resolver estas condiciones, **no realizar la instalación**.
