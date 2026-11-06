# 07B4–07B6: motores experimentales offline

Estos archivos no figuran en `braids/makefile`, no tienen ID SHAPE y no forman
parte de la imagen STM32. Son exploraciones de control y sonido a 96 kHz,
separadas del PLUK original y del prototipo PLK2 ya existente en este directorio.

## Controles y reutilización

| Motor | TIMBRE | COLOR | Recursos compartidos | Estado |
| --- | --- | --- | --- | --- |
| INHR | Morfología de cinco parciales, desde relaciones armónicas hasta inarmónicas | Brillo de parciales superiores y duración | Tabla seno de Braids | Exploratorio |
| FMBS | Relación e índice de modulación FM | Duración del cuerpo y de la modulación | Tabla seno de Braids; estudiar reutilizar rutinas FM originales | Exploratorio |
| 2XM | Desafinación y ancho de pulso | Filtro multimodo LP/notch/HP | Aritmética de fase de Braids | Exploratorio; aliasing pendiente |
| PLK2 | DAMP por voz | DECAY por voz | Cuatro líneas de retardo ya reservadas por PLUK | Prototipo anterior; CPU real pendiente |

FMBS usa cuatro fases, con dos moduladores en cascada, portadora y un ataque
breve; no pretende reproducir una voz DX100/TX81Z ni sus patches. 2XM usa dos
VCO digitales, pulse-width, desafinación, hard sync opcional y un filtro de dos
estados. Tampoco emula el circuito analógico. INHR no reutiliza un prototipo
previo: no se encontraron notas o código INHR en este repositorio antes de este
trabajo. PLK2 sí conserva el código y las mediciones documentadas en
`README.md`.

Referencias de arquitectura: [manual oficial TX81Z de Yamaha](https://usa.yamaha.com/files/download/other_assets/9/316769/TX81ZE.pdf)
y [descripción oficial del 2-XM de Behringer](https://www.behringer.com/en/products/0718-ABA).
Se usaron para delimitar la inspiración de controles; no se copiaron patches
ni código de esos productos.

## Reproducción offline

Desde la raíz del repositorio:

```sh
c++ -std=c++11 -O1 -g -fsanitize=address,undefined \
  -fno-omit-frame-pointer -I. \
  tools/braids-arm/prototypes/render_experimental.cc \
  tools/braids-arm/prototypes/experimental_dsp.cc braids/resources.cc \
  -lm -o /tmp/braids_experimental_render
/tmp/braids_experimental_render \
  tools/braids-arm/prototypes/experimental_wavs/inhr_timbre.wav \
  tools/braids-arm/prototypes/experimental_wavs/inhr_color.wav \
  tools/braids-arm/prototypes/experimental_wavs/fmbs_timbre.wav \
  tools/braids-arm/prototypes/experimental_wavs/fmbs_color.wav \
  tools/braids-arm/prototypes/experimental_wavs/2xm_timbre_sync.wav \
  tools/braids-arm/prototypes/experimental_wavs/2xm_filter.wav
```

Cada WAV tiene cuatro segmentos de un segundo (0, 8192, 22000, 32767 para el
control barrido), mono PCM 16-bit, 96 kHz. Son pruebas de escucha de controles,
no presets escritos en el módulo.

| WAV | Pico absoluto | RMS global | Muestras saturadas |
| --- | ---: | ---: | ---: |
| `inhr_timbre.wav` | 25.780 | 1.195 | 0 |
| `inhr_color.wav` | 32.734 | 1.647 | 0 |
| `fmbs_timbre.wav` | 30.967 | 3.709 | 0 |
| `fmbs_color.wav` | 29.542 | 4.466 | 0 |
| `2xm_timbre_sync.wav` | 17.167 | 6.399 | 0 |
| `2xm_filter.wav` | 20.063 | 6.020 | 0 |

Una prueba adicional de 10.000 bloques por motor cambió controles, pitch,
triggers y sync con semilla fija. ASan y UBSan no informaron errores en estos
prototipos. El barrido no demuestra calidad sonora, afinación ni tiempo real.
El pico de INHR COLOR está a 33 cuentas de escala completa: debe revisarse
el margen antes de aumentar ganancia o número de parciales. Los osciladores
naive de 2XM producirán aliasing a frecuencias altas; la reducción de aliasing
puede aumentar mucho el coste de CPU. La envolvente y niveles de FMBS son
aproximaciones iniciales.

## Coste ARM preliminar

Objetos compilados con GCC ARM 4.8.3, `-O2 -mcpu=cortex-m3 -mthumb
-ffunction-sections -fdata-sections -fstack-usage`. Son tamaños de secciones
de objeto, **no** crecimiento de la aplicación enlazada. La tabla seno ya
está en Braids. El estado sería propiedad del llamador.

| Motor | Código de objeto | Constantes nuevas | Estado | Mayor frame de función |
| --- | ---: | ---: | ---: | ---: |
| INHR | ~472 B | 36 B | 68 B | 40 B |
| FMBS | ~684 B | 0 B | 56 B | 40 B |
| 2XM | ~508 B | 0 B | 36 B | 56 B |
| PLK2 | 1.212 B | 132 B | 28 B controlador, 192 B cuatro voces | 64 B |

Las cuatro voces PLK2 ocupan menos que la unión de estado de oscilador
existente (196 B), y las cuatro líneas de 1.025 muestras ya están reservadas.
Esto sugiere que puede evitarse SRAM adicional de retardos; la integración
requiere comprobaciones de tamaño y aliasing de uniones en el enlace real.

El presupuesto teórico completo es 18.000 ciclos por bloque de 24 muestras
(72 MHz / 96 kHz). INHR calcula cinco parciales por muestra; FMBS cuatro
consultas al seno; 2XM dos VCO y dos estados de filtro. El bucle acotado de
PLK2 puede hacer hasta 200 escrituras de retardo por bloque para estados
válidos (véase `README.md`). Ni estos recuentos ni las pruebas Ubuntu miden
ciclos del STM32. Antes de integrar cualquiera se necesitan mediciones DWT
del bloque entero, incluidos audio, CV e interrupciones.
