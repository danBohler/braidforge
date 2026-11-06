# µBraids 07B4–07B6: interfaz y motores experimentales

## 07B4: interfaz compilada offline

La pantalla principal identifica el sonido por `P01`–`P64`, usando la ranura
activa de `SnapshotEngine`. El carrusel tiene cuatro posiciones: `Pxx → SHAP →
SAVE → SET`. Ya no hay una opción `SAVE AS` separada. Desde `Pxx`, clic corto
abre PRESET; girar mueve el candidato sin cargarlo; clic corto carga ese
candidato **y permanece en PRESET**; pulsación larga sale al carrusel. Las
pantallas del navegador alternan número de ranura con SHAPE guardado o estado
`EmPt`, `BAD`, `UNAV`, `NOBK`/`CNFL`. El sonido solo cambia tras un LOAD válido.

Desde `SAVE`, la selección empieza en la ranura activa (P01 si aún no hay
identidad). El usuario puede elegir otro destino, entra en confirmación `NO`
por defecto y debe escoger `YES` explícitamente. `NO` vuelve a la selección;
una pulsación larga cancela. Una escritura correcta cambia la ranura activa al
destino y muestra su `Pxx`; un error o cancelación no cambia identidad. El
formato de 15 bytes, los IDs originales y los nombres ya almacenados no se
alteran. RANDOM `TCOL`/`ALL` sigue accesible mediante pulsación larga desde
el editor SHAPE, sin escrituras automáticas.

El guardado simulado capturó los valores efectivos de TIMBRE/COLOR a partir
de una pareja ADC coherente. El guardado físico usa la misma ruta de transición
de audio existente; 07B4 no añade una nueva llamada a FPEC. La lectura ADC
combina potenciómetro y CV, por lo que la captura sigue pudiendo incluir CV
presente al confirmar. La política de guardar el sonido efectivo se conserva.

Prueba temporal ASan/UBSan: recorrido circular del carrusel y del índice de
64 ranuras,
candidato sin efecto sobre audio, LOAD P03 permaneciendo en PRESET, cancelación,
SAVE a P07 con NO/YES, conservación de otras ranuras, marcador de cambios y
RANDOM desde SHAPE. Pasó. El test temporal se retiró. No se probó todavía en
el hardware ni se releyeron los P01–P05 físicos en esta microtarea.

Compilación ARM: Docker `braids-arm-audit:4.8.3`, GCC 4.8.3. La imagen offline
está en `/home/bohler/backups/microbraids-revision-07b4-20261105`:

| Medida | Valor |
| --- | ---: |
| BIN / `.text + .data` | 97.408 B |
| SHA-256 BIN | `ea41b3c944851eb9ac4470a28e36fbb5c763681074bd006ea9eaa3e1de4c1a36` |
| Carga / fin exclusivo | `0x08004000` / `0x0801BC80` |
| Margen hasta `0x0801F000` | 13.184 B |
| `.data` / `.bss` | 4 B / 19.348 B |
| SRAM estática asignada, incluida pila reservada | 19.352 / 20.480 B |
| Pila reservada | 1.024 B |
| SRAM libre sobre `.bss` | 1.128 B |

La reserva de pila no prueba por sí sola el máximo dinámico con interrupciones.
Esta imagen es un artefacto offline, no un paquete autorizado para instalar.
Antes de una futura actualización física: dos volcados completos actuales
idénticos, validación P01–P05, aplicación del procedimiento selectivo ya
establecido y comparación de los 128 KiB finales esperados. No se ejecutó
ninguna operación sobre el módulo en 07B4.

## Glitches del OLED

El driver STM32 (`braids/drivers/display.cc`) entrega patrones de 14 segmentos
para cuatro posiciones, con barrido desde SysTick. El código original de
Magpie (`Display Code/mbraidsv3/mbraidsv3.ino`) reconstruye cada patrón por
lecturas sucesivas de un multiplexor, actualizando bits individuales de
`character[4]`; redibuja el SSD1306 cada ~20 ms. No hay publicación de una
captura completa de cuatro caracteres antes de dibujar. Ese desfase puede
mostrar una mezcla transitoria de patrones cuando cambia la pantalla. No
demuestra que sea la causa de los glitches físicos ya presentes antes de 07B1.
También quedan pendientes alimentación y temporización de las señales del
puente. No se cambió el firmware ATmega ni la señalización STM32. Un
diagnóstico futuro debe comparar un patrón estático y transiciones observadas
con capturas lógicas de las líneas de multiplexado y de alimentación.

## Presupuesto y orden propuesto

El proyecto conserva 38 SHAPES seleccionables. El BIN actual deja 13.184 B
de margen de aplicación. El presupuesto de CPU es 18.000 ciclos por bloque de
24 muestras a 72 MHz/96 kHz, compartidos con síntesis, ADC, interfaz e ISR.
Las cifras por motor en `prototypes/EXPERIMENTAL_07B4.md` son tamaños de
objeto, no tamaños de enlace final, y no incluyen despachador, tablas de
metadatos, pruebas de shape ni cambios de interfaz. No se asignó un nuevo ID.

| Prioridad | Revisión sugerida | Razón | Condición de entrada |
| --- | --- | --- | --- |
| 1 | 07B5: INHR | Estado pequeño; cinco parciales; reutiliza seno existente | Escucha comparativa, control de picos y DWT del bloque entero |
| 2 | 07B5/07B6: FMBS | Bajo FM compacto y controlable | Afinación/envolventes, niveles, DWT y pruebas de CV/TRIG |
| 3 | 07B6: PLK2 | Prototipo previo de cuatro voces y memoria de retardos ya reservada | DWT del peor caso con cuatro voces; prueba de robo y pila |
| 4 | Posterior: 2XM | Filtro y PWM útiles; aliasing de osciladores naive | Diseñar antialiasing y medir su coste antes de integrar |

La recomendación es orden de exploración, no autorización para integrar. La
medición DWT debe incluir bloques de peor caso, transiciones de SHAPE,
interrupciones y margen frente a underrun; comparar PCM y funciones originales
antes/después de cada integración. Los 38 IDs actuales deben permanecer
inalterados y las nuevas IDs deben añadirse sin cambiar el formato persistente
de los snapshots.

Los sonidos nuevos se pueden proponer para P06–P09 **solo después** de integrar
los motores y confirmar que esas ranuras están libres en el volcado actual:
P06 `INHR` metal seco, P07 `INHR` textura larga, P08 `FMBS` bajo percusivo,
P09 `FMBS` bajo áspero. P10 podría reservarse para PLK2 y P11 para 2XM, si
superan sus validaciones. Ningún preset fue escrito; P01–P05 siguen siendo
datos físicos que deben preservarse.

## Plan de integración posterior

1. Validar 07B4 en simulador de eventos y, tras respaldo y autorización
   separados, en hardware: PRESET, SAVE, RANDOM y OLED. No mezclar con una
   modificación DSP.
2. Medir ciclos máximos del firmware actual por SHAPE en el STM32 mediante
   DWT, con CV/TRIG activos y detector de underrun, para obtener margen real.
3. Elegir un único motor. Añadir ID nuevo sin renumeración, reutilizar
   recursos existentes, enlazar, medir flash/SRAM/pila y comparar PCM de los
   38 SHAPES previos. Mantenerlo fuera del menú si falla el plazo.
4. Repetir integración motor por motor; PLK2 exige prueba específica del
   peor caso de cuatro voces y 2XM exige control de aliasing.
