# 04G.2 — Validación offline del OLED de microBraids Rev 2

Fecha: 2026-11-03. Solo análisis y generación de vistas offline. Se mantiene el bloqueo de SAVE físico identificado en 04G.1. No se ha conectado hardware ni se han modificado STM32, ATmega, linker o formatos persistentes.

## Fuentes y método

- STM32: `braids/resources/characters.py` y tabla enlazada `chr_characters` de `braids/resources.cc`; `Display::Refresh/Shift14SegmentsWord` en `braids/drivers/display.cc`; `Ui::RefreshDisplay/PrintPresetName/PrintNameEditor/DoEvents` en `braids/ui.cc`.
- Magpie, revisión consultada `a7cd0a501a72507d61718f584bd7b6849d092fd8`: [`mbraidsv3.ino`](https://github.com/MagpieModular/microBraids/blob/master/Display%20Code/mbraidsv3/mbraidsv3.ino) y [esquema Rev 2](https://github.com/MagpieModular/microBraids/blob/master/Hardware/ubraids_v2_schem.pdf). Los dos 74HC595 entregan los patrones al multiplexor; el ATmega lee 14 canales de cada posición y dibuja los segmentos con `testOutput()`. No recibe texto libre.
- [`oled_preview_04g2.py`](oled_preview_04g2.py) lee la tabla **generada** de 256 máscaras, traduce los bits 15…2 a los segmentos `q0…q13` y reproduce las coordenadas 128×32 de `testOutput()`. La [lámina SVG](OLED_04G2.svg) contiene 37 vistas. Es una emulación geométrica de los segmentos, no una captura real de píxeles del SSD1306 ni del muestreo eléctrico.

Pruebas offline: las 256 entradas de `resources.cc` coinciden con la generación desde `characters.py`; se verificaron las longitudes 0–10, las 64 ranuras × 15 fotogramas, los cinco estados de error, el ancho de cuatro posiciones, `P01`, `P64`, SHAPE al final del ciclo e indicador `*`. Entre los 64 símbolos permitidos para nombres hay 62 glifos distintos: únicamente `S`/`5` y `X`/`x` comparten máscara. `_` y `*` tienen máscara propia. Las pruebas temporales no quedaron en el repositorio.

## Pantallas y tiempos del código actual

| Estado | Patrón o secuencia de cuatro posiciones | Tiempo nominal | Resultado offline |
| --- | --- | --- | --- |
| Nombre principal, hasta 4 caracteres | nombre fijo | refresco UI cada ≥100 ms | Legible; nunca aparece el número de ranura tras cargar |
| Nombre de 10 caracteres, p. ej. `LEON_LIVE1` | `LEON` → `EON_` → … → `1   ` → `    ` | 350 ms por paso; ciclo 3,85 s | Los diez símbolos aparecen; el fotograma vacío separa vueltas |
| Nombre modificado | `LEO*` → `EON*` → … → `   *` | 350 ms por paso; ciclo 3,85 s | `*` ocupa siempre la cuarta posición; solo tres posiciones quedan para el nombre |
| Navegador y SAVE AS, ranura ocupada | `P01 ` → nombre desplazado → `CSAW` | 400 ms por fotograma | Para nombre de 10 caracteres: `P01 ` 0,8 s, nombre 4,4 s, SHAPE 0,8 s; ciclo **6 s** |
| Ranura vacía, corrupta o SHAPE retirado | `P64 ` → `EmPt`, `BAD ` o `UNAV` | 400 ms por fotograma | La ranura se distingue del estado; nombres y SHAPE no se inventan |
| Error de banco | `NOBK` o `CNFL` | Estable, salvo navegación | Máscaras distintas y visibles |
| Carrusel | `SHAP`, `SAVE`, `NAME`, `SET ` | Estable | Reconocibles; SAVE AS alterna `SAVE`/`AS  ` cada 700 ms |
| Edición de SHAPE | etiqueta original de cuatro posiciones, p. ej. `CSAW`, `CYMB` | Se actualiza al girar | El nombre no aparece durante la edición, conforme a la UI |
| Edición de NAME | ventana de 4 símbolos; cursor con `_`/espacio; `CHAR`; `DONE` | Cursor 300 ms; `CHAR` alterna cada 500 ms | La selección del carácter queda oculta durante la mitad del ciclo `CHAR` |
| Confirmaciones | `NO  ` inicial; `YES ` tras girar | Estable | Se distinguen; en SAVE físico deshabilitado, confirmar YES muestra `FAIL` |
| RANDOM | `TCOL` o `ALL ` | Estable | Ambos modos se distinguen |
| Otros estados | `OFF `, `NONE`, `FAIL` | Estable | Visibles, aunque algunos códigos precisan explicación |

La UI calcula los fotogramas con `system_clock.milliseconds()`, pero llama a `RefreshDisplay()` periódicamente, normalmente cada ≥100 ms sin eventos. Por ello los cambios visibles pueden retrasarse hasta aproximadamente un ciclo de refresco de UI. `Display::Refresh()` transmite una posición cada 2 ms con el brillo inicial; la sketch ATmega llama a `testOutput()` cuando `sinceDisplay > 20`, nominalmente alrededor de 21 ms más el coste de dibujar y transferir el OLED. Ninguna de estas cifras demuestra ausencia de parpadeo o captura coherente sobre la placa.

## Legibilidad y propuestas compatibles con el ATmega existente

1. **Nombres:** `S`/`5` y `X`/`x` son indistinguibles en el OLED, aunque el códec conserva los caracteres. Documentarlo al editar nombres; una posible política futura del STM32 sería avisar de colisiones o sugerir alternativas. El `*` es visible pero su forma se parece a una X; la cuarta posición fija aporta contexto.
2. **Navegador:** con diez caracteres hay que esperar 5,2 s desde `P01 ` hasta la primera pantalla SHAPE. Una futura revisión de `Ui::RefreshDisplay()` puede mostrar SHAPE antes o acortar los fotogramas de nombre. No requiere cambiar el protocolo ni el ATmega.
3. **SAVE AS:** durante los primeros 700 ms se ve `SAVE`, igual que la función SAVE. Una etiqueta inequívoca desde el primer fotograma reduciría errores de directo; requiere únicamente una decisión de texto/orden en STM32.
4. **NAME:** el aviso `CHAR` alternado tapa la ventana editable durante 500 ms de cada segundo. Reducir esa interrupción o reservarla para la entrada al modo permitiría ver mejor el carácter activo, sin cambiar el hardware.
5. **Errores:** `EmPt`, `UNAV`, `CNFL` y `NOBK` son representables pero crípticos; conviene incluir su significado en una guía breve. `NO  `, `YES ` y `FAIL` son claros.

## Dictamen

**Compatible offline** con el mapa de 14 segmentos, las cuatro posiciones, los nombres desplazados, los 64 números de ranura, los estados de menú y el indicador `*`. La geometría confirma que el OLED no ofrece capacidad adicional de texto a la UI actual. No se identifica necesidad de reprogramar el ATmega para esta primera versión.

**Pendiente de comprobación física:** orientación real del OLED, polaridad y tiempos del multiplexor, ghosting, brillo, pérdida de segmentos durante cambios rápidos, frecuencia real de refresco y legibilidad a distancia de directo. La simulación no valida el estado de pila ni autoriza SAVE físico o instalación.
