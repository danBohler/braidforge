# BRAIDFORGE Recovery: base estable y auditoría de recursos

Fecha: 2026-11-25. Auditoría offline; ninguna operación sobre el STM32. «Estable» significa aquí **BIN instalado y reproducible**, no aprobación auditiva de cada SHAPE.

## Referencia y reproducción

- Rama limpia: `braidforge/recovery-base`, worktree privado `/home/bohler/proyectos/braidforge-recovery-baseline`; commit de código `0e0deda05971bff452b7d50f21638ecae73658fa`; tag anotado local `braidforge-recovery-20261124`. Sin push. El worktree operativo `feature/preset-banks` conserva sus cambios sin commit y su respaldo anterior `stable-recovery-20261124-mjiojyv4/preservation/operative.tar`; no se mezcló con la base.
- Recovery compilado **sin cambiar DSP**: BIN 99.200 B, SHA-256 `973bd2e1072ac576fed563a1cf804c64e2134f85036ee14251533f203878c656`, idéntico al BIN instalado. SHA-256 de FLASH completa instalada `a1d6aaed23e70a1f645aa1f8b08de7c1b484071c20e9901024e9db239f2fad40`; incluye datos del módulo y no es el hash del BIN.
- Toolchain ARM GCC 4.8.3 del respaldo `stable-recovery-20261124-mjiojyv4/toolchain/arm-4.8.3/`; `stmlib` commit `9b75e3eca2509552d699236e38a45f2eb97e3c2e`. `braids/makefile`: `-O2`; CPPFLAGS `-fno-exceptions -fno-rtti -fstack-usage`. Recursos versionados; comando exacto en `BRAIDFORGE_RECOVERY_BASELINE.md`. `build/` ignorado. BIN, ELF, MAP y hashes de referencia y enlaces diferenciales: `/home/bohler/backups/braidforge-private/recovery-baseline-audit-20261125/manifest.json`.
- Límite de aplicación `0x08004000`–`0x0801EFFF` = 110.592 B. `.text` 99.192 B, `.data` 8 B, BIN 99.200 B: **11.392 B FLASH libres**. `.data + .bss` 19.600/20.480 B: **880 B SRAM sin asignar**. La `.bss` incluye la reserva estática de pila de 1.024 B; el margen de pila real y anidamiento IRQ no se deducen del enlace. La unión de retardos de 16.384 B sigue necesaria para PLUK/COMB.

## Inventario Recovery

`D` disponible en SHAPE/RANDOM; `L` oculto pero reproducible desde snapshot antiguo; `R` retirado/no disponible; `I` interno. «Sección» es solo el símbolo de render enlazado, **no** el ahorro marginal. `n/m` = no medido en Recovery. Los recursos compartidos no pueden atribuirse dos veces. Los IDs y el formato persistente no se renumeran.

| ID | SHAPE | Estado | Motor, FLASH propia observada y dependencias | Ahorro marginal Recovery / SRAM |
|---:|---|:---:|---|---|
| 0 | CSAW | D | Analógico; osciladores/tablas comunes | n/m; estado común |
| 1 | MORPH | D | Analógico; render y tablas comunes | n/m; estado común |
| 2 | SAW/SQUARE | D | Analógico; render y tablas comunes | n/m; estado común |
| 3 | SINE/TRIANGLE | D | Analógico; render y tablas comunes | n/m; estado común |
| 4 | BUZZ | D | Analógico; `RenderBuzz` 120 B; osciladores comunes | n/m; estado común |
| 5 | SQUARE_SUB | D | Analógico; `RenderSub` compartido con 6 | n/m; estado común |
| 6 | SAW_SUB | D | Analógico; `RenderSub` compartido con 5 | n/m; estado común |
| 7 | SQUARE_SYNC | D | Analógico; `RenderDualSync` compartido con 8 | n/m; estado común |
| 8 | SAW_SYNC | D | Analógico; `RenderDualSync` compartido con 7 | n/m; estado común |
| 9 | TRIPLE_SAW | D | Analógico; `RenderTriple` compartido 9–12 | n/m; estado común |
| 10 | TRIPLE_SQUARE | D | Analógico; `RenderTriple` compartido 9–12 | n/m; estado común |
| 11 | TRIPLE_TRIANGLE | D | Analógico; `RenderTriple` compartido 9–12 | n/m; estado común |
| 12 | TRIPLE_SINE | D | Analógico; `RenderTriple` compartido 9–12 | n/m; estado común |
| 13 | RING | D | Digital original; renderer 352 B; infraestructura digital común | n/m; unión común |
| 14 | SAW_SWARM | D | Digital original; renderer 592 B; tablas comunes | n/m; unión común |
| 15 | SAW_COMB | D | Digital original; renderer 280 B; delay común | n/m; unión común |
| 16 | TOY | R | Original; DSP fuera del enlace | 0 adicional; — |
| 17 | ZLPF | L | Filtro digital original; renderer compartido con 18–20 | n/m; unión común |
| 18 | ZDRV | D | Variante ZPKF; renderer común 880 B con 17/19/20 | n/m; unión común |
| 19 | ZBPF | L | Filtro original; renderer compartido con 18 | n/m; unión común |
| 20 | ZHPF | L | Filtro original; renderer compartido con 18 | n/m; unión común |
| 21 | VOSM | R | Original; DSP fuera del enlace | 0 adicional; — |
| 22 | VOWL | R | Original; DSP fuera del enlace | 0 adicional; — |
| 23 | VFOF | R | Original; DSP fuera del enlace | 0 adicional; — |
| 24 | HARM | D | Aditivo original; renderer 488 B; estado en unión | n/m; unión común |
| 25 | FM | D | FM original; renderer 240 B; fase común | n/m; unión común |
| 26 | FBFM | D | FM original; renderer 340 B; fase común | n/m; unión común |
| 27 | WTFM | D | FM caótica original; renderer 284 B; fase común | n/m; unión común |
| 28 | PLUK | D | Karplus original; renderer 692 B; delay de unión | n/m; unión de 16.384 B permanece |
| 29 | BOWD | D | Arco original; renderer 780 B y LUT propias | **2.796 B / 0 B**; pérdida de BOWD |
| 30 | BLOW | D | Soplo original; renderer 520 B y LUT comunes | n/m; unión común |
| 31 | FLUT | R | Original; DSP fuera del enlace | 0 adicional; — |
| 32 | BELL | D | Percusión original; renderer 432 B; estado aditivo | n/m; unión común |
| 33 | DRUM | D | Percusión original; renderer 780 B y tablas pequeñas | **824 B / 0 B**; pérdida de DRUM |
| 34 | KICK | D | Percusión original; renderer 1.000 B; recursos comunes | n/m; unión común |
| 35 | CYMB | D | Percusión original; renderer 1.448 B; recursos comunes | n/m; unión común |
| 36 | SNAR | R | Original; DSP fuera del enlace | 0 adicional; — |
| 37 | WTBL | R | Original; renderer fuera del enlace; `wt_waves` retenida por 40 | 0 adicional; — |
| 38 | WMAP | R | Original; renderer fuera del enlace; `wt_waves` retenida por 40 | 0 adicional; — |
| 39 | WLIN | R | Original; sin fallback a WMAP; `wt_waves` retenida por 40 | 0 adicional; — |
| 40 | WTx4 | D | Wavetable original; renderer 1.194 B; **único usuario activo de `wt_waves` 33.024 B** y `mini_wave_line` 33 B | **34.356 B / 0 B**; pérdida de WTx4 |
| 41 | NOIS | R | Original; DSP fuera del enlace | 0 adicional; — |
| 42 | TWNQ | R | Original; DSP fuera del enlace | 0 adicional; — |
| 43 | CLKN | R | Original; DSP fuera del enlace | 0 adicional; — |
| 44 | CLOU | R | Original; DSP fuera del enlace | 0 adicional; — |
| 45 | PRTC | R | Original; DSP fuera del enlace | 0 adicional; — |
| 46 | QPSK | R | Original; DSP fuera del enlace | 0 adicional; — |
| 47 | ???? | I | Ruta meta interna, no selector; renderer 476 B | no retirar sin revisar meta; unión común |
| 48 | INHR | D | Motor inarmónico propio; código y estado pequeños embebidos | n/m; SRAM embebida |
| 49 | FMBS | D | Motor FM propio; código y estado embebidos | n/m; SRAM embebida |
| 50 | 2XM | R | ID reservado; Industrial B ausente de Recovery | 0 actual; — |
| 51 | PLK2/KSTR | R | ID reservado; ni PLK2 ni String enlazados | 0 actual; — |
| 52 | EBSL | D | EBMB propio; `EbmbDsp` compartido con 54 | n/m; estado común |
| 53 | EBCM | R | Variante retirada; `EbmbDsp` retenido por 52/54 | 0 o despacho residual; n/m |
| 54 | EBIN | D | EBMB propio; `EbmbDsp` compartido con 52 | n/m; estado común |
| 55 | PKCL | R | ID reservado; sin DSP enlazado | 0 actual; — |
| 56 | PKMT | R | ID reservado; sin DSP enlazado | 0 actual; — |
| 57 | EBSM | D | PCM8, wavetable y subarmónico; motor/muestras propios | n/m; estado embebido; **conservar** |
| 58 | PMRF | R | ID reservado; ondas IME y DSP no enlazados | 0 actual; — |
| 59 | Basimilus | R | ID reservado; DSP no enlazado | 0 actual; — |

### Ahorro real ordenado: enlaces dirigidos contra esta base exacta

Mismo fuente Recovery y ARM GCC 4.8.3 `-O2`; prueba privada, sin retirar SHAPES de la rama de referencia. Se excluyeron tanto selector/RANDOM como puntero de despacho y se midió el BIN enlazado. `.data + .bss` permaneció en 19.600 B en todos los casos.

| Exclusión experimental | BIN | Ahorro real | FLASH libre | Consecuencia |
|---|---:|---:|---:|---|
| 40 WTx4 | 64.844 B | **34.356 B** | 45.748 B | Desaparece `wt_waves`; snapshots ID40 no disponibles. |
| 29 BOWD | 96.404 B | **2.796 B** | 14.188 B | Pierde BOWD; LUT propias eliminadas. |
| 33 DRUM | 98.376 B | **824 B** | 12.216 B | Pierde DRUM. |
| 40+29+33 | 61.216 B | **37.984 B** | 49.376 B | Pierde los tres; +8 B de alineación frente a la suma. |
| Ya retirados 16/21–23/31/36–39/41–46/50–51/53/55–56/58–59 | — | **0 B adicional demostrable** | — | Sus DSP no están enlazados o la ruta común permanece. |

`wt_waves` no puede contarse como ahorro de WTBL/WMAP/WLIN, ya retirados: WTx4 lo usa. SRAM de osciladores físicos, buffers de audio y pila son compartidas; la ausencia de delta estático no garantiza margen de pila en ejecución. Retirar cualquier SHAPE disponible exige decisión musical, comprobación de snapshots afectados y enlace/regresión de la nueva combinación.

## Motores nuevos: memoria, CPU y viabilidad

Costes históricos procedentes de otros enlaces `-Os` y otras bases. **No son incrementos exactos sobre Recovery `-O2`**; no deben sumarse como si fueran una medición de una candidata nueva. La última combinación privada con los cuatro motores y retiradas anteriores enlazó en 110.572 B, solo 20 B FLASH y 612 B SRAM libres; posteriormente falló físicamente por rendimiento. No demuestra que la combinación con todos los sonidos de Recovery quepa.

| Motor | Coste enlazado previo y recursos | DWT físico previo (media/máximo ciclos por 24 muestras) | Obstáculo actual |
|---|---|---:|---|
| 2XM Industrial B (50) | Cambio D→B optimizado: +152 B netos aproximadamente sobre aquella base, +20 B SRAM; coste absoluto contra Recovery **no medido** | 26.076 / 29.225 | Supera 18.000; filtro SEM, BLEP y drive/fold. |
| String Forge KSTR (51) | Q15 de tres voces: +1.800 B FLASH / +176 B SRAM sobre una base **sin PLK2**; resonadores B +784 B / +52 B; mapeo posterior +208 B / +4 B. Líneas Q15 7.680 B dentro de unión ya existente. Coste total contra Recovery **no medido** | 36.123 / 49.196 | Exceso grande; tres voces, resonadores y fold; además instantáneas ID51 cambiarían de sonido. |
| PMRF A (58) | +8.664 B FLASH históricos, incluidas ondas IME privadas 8.224 B; SRAM marginal histórica pequeña/no transferible | 23.413 / 25.221; diagnóstico dirigido 21.262 / 23.202 | Underruns y salida casi muda en prueba; integración/CPU pendiente. Ondas no publicables sin permiso. |
| Basimilus Q31 (59) | Motor inicial +6.272 B FLASH / +4 B SRAM; cambio Q31 −136 B en esa base. Estado del motor exige revisar superposición segura con unión. | 53.564 / 81.640 | Mayor exceso CPU; pila no acotada; origen de código privado/no publicable. |

El diagnóstico anterior observó 789.126 underruns adicionales con los cuatro motores. DWT incluía `RenderBlock`/`CompleteRender`, IRQ que interrumpen el bloque y sobrecarga de perfilador no aislada; TIM1 ~7.036 ciclos medidos aparte puede solaparse y **no se suma otra vez**. El diagnóstico PMRF dirigido confirmó PCM no nulo antes y después del procesamiento común, pero 272.865 underruns acumulados y todos los bloques >18.000. Por tanto el cuello principal es el plazo de audio, aunque no queda demostrado que cada silencio concreto tenga una única causa. Los máximos reales, pila e IRQ de una nueva candidata tendrían que medirse de nuevo.

### Escenarios de capacidad (FLASH únicamente, orientativos)

- Recovery conserva todo lo disponible: 11.392 B FLASH y 880 B SRAM sin asignar. Un PMRF histórico de +8.664 B **podría** dejar ~2.728 B FLASH; Basimilus Q31 a coste histórico ~6.136 B **podría** dejar ~5.256 B. Ambos juntos excederían aproximadamente 3.408 B antes de integración/alineación. Estas restas mezclan `-O2` y `-Os`: no son un enlace ni validan tiempo real.
- Retirar BOWD+DRUM daría ~3.620 B en enlaces individuales, apenas el déficit aritmético PMRF+Basimilus; es una regresión musical significativa y queda sin aprobar. WTx4 ofrece 34.356 B reales y permitiría espacio FLASH amplio, pero se perdería un SHAPE original que el usuario desea conservar. Ninguna de esas retiradas reduce por sí misma los ciclos del motor activo.
- 2XM y KSTR aislados probablemente caben en FLASH por sus costes previos, pero falta diferencial exacto contra Recovery; **ambos fallaron el presupuesto temporal** en la diagnóstica. La combinación de los cuatro solo se demostró enlazable en otra base que ya retiraba sonidos originales y dejó 20 B libres: sin margen robusto, sin CPU y sin pila validados.
- La unión de 16.384 B admite reutilización únicamente entre motores mutuamente excluyentes y con inicialización comprobada. Los dos resonadores String B deben coexistir con las tres cuerdas; no se pueden superponer a sus 7.680 B de líneas. EBSM y los SHAPES conservados mantienen sus recursos.

## Riesgo de compatibilidad y siguiente rama

`IsShapeSelectable` controla selector/RANDOM; `IsShapePlayable` permite también 17/19/20 para snapshots antiguos. Los IDs retirados se muestran como `UNAV`, sin redirigir el sonido ni cambiar los datos/CRC. Cualquier retirada adicional deja sus presets inaccesibles musicalmente, aunque los registros permanecen. KSTR reutilizaría 51 y cambiaría el sonido de snapshots PLK2; requiere política explícita antes de publicarlo. No retirar `wt_waves` mientras WTx4 siga disponible. Mantener recursos IME y código Basimilus únicamente en copias privadas por derechos de redistribución no acreditados.

**Primera rama experimental propuesta:** desde el tag Recovery, introducir un solo motor en una copia privada, sin retirar SHAPES, con perfil de DWT/pila/underruns y prueba auditiva corta; empezar por **2XM Industrial (50)**, que tuvo el menor exceso medido entre los cuatro, y resolver el coste total del bloque antes de incorporar KSTR/PMRF/Basimilus. No hay GO para instalar ningún motor nuevo ni para retirar sonidos.
