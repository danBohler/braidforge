# BRAIDFORGE 2XM CPU Redesign — referencia de hardware

Base Git: `556a8a2` (`baseline/braidforge-recovery`). Rama de trabajo: `feature/2xm-industrial`. Esta referencia conserva 2XM Industrial en el **ID 50** y será la base prevista para integrar Karplus–Strong por separado.

## Firmware conservado

| Dato | Valor |
|---|---|
| BIN | 100.800 B; SHA-256 `e2c660079c28fe5a2743d66e19953057b102e634012aa6e422addbaab3231039` |
| Compilación original | ARM GCC 4.8.3, `-O2`; no se recompiló para esta consolidación |
| FLASH de aplicación | 100.800 / 110.592 B; **9.792 B libres** |
| SRAM | `.data` 8 B; `.bss` 19.676 B; **796 B sin asignar**, con reserva estática de pila de 1.024 B ya incluida |
| FLASH completa instalada | SHA-256 `e6173e96a5c8099bfea7921d43cdbb69b5e1abf743ba9bfd227074c9cb917084` en dos lecturas independientes |

El código de 2XM está en `braids/vintage_2xm.cc/.h`; su conexión al ID 50 está en `braids/macro_oscillator.cc/.h` y `braids/settings.h`. El código de producción de EBSM y de los demás motores no forma parte del cambio de 2XM. El ELF y el MAP originales, junto con el BIN, fuentes archivadas y hashes, se conservan en el respaldo privado `2xm-cpu-redesign-reference-20261125-3nx15axx`. Los registros físicos están en el respaldo privado `2xm-cpu-redesign-install-20261125T122548Z`.

## Prueba física del 25/11/2026

Se borraron individualmente las páginas 16–115. Dos lecturas completas verificaron la imagen final; páginas 0–15 y 116–127 y Option Bytes permanecieron idénticos al preflight. Después de arrancar, el usuario probó notas graves, medias y agudas de 2XM, recorrió TIMBRE y COLOR completos e informó de que 2XM, WTx4, EBSM, BELL y HARM funcionan. **Validación auditiva positiva**; la respuesta musical queda registrada por escucha, sin medición DWT de esta versión.

El contador ligero de underruns en RAM pasó de **1 a 5** durante la ventana de prueba: diferencia de **4**. Ambas lecturas exigieron detener brevemente el núcleo por SWD. No es posible atribuir con estas dos lecturas los cuatro eventos exclusivamente al audio ni exclusivamente al SWD. Por ello esta referencia no demuestra cero underruns ni margen de CPU o pila bajo carga máxima. No se incorporó perfilador global.

## Alcance de la futura referencia Git

El commit independiente debe incluir solamente `braids/macro_oscillator.cc`, `braids/macro_oscillator.h`, `braids/settings.h`, `braids/vintage_2xm.cc`, `braids/vintage_2xm.h` y este documento. Los cambios locales de `braids/braids.cc`, `braids/profile_07b5.h` y los scripts de perfilado pertenecen a experimentos anteriores; no se incluyen en el commit de 2XM. No se ha creado commit ni etiqueta.

BIN, ELF, MAP, WAV, volcados SWD, Option Bytes, logs, instaladores con rutas/seriales locales y recursos privados permanecen fuera de Git. Los artefactos generados ya están ignorados por `.gitignore`; seleccionar los archivos explícitamente al preparar el commit evita incorporar otros candidatos y pruebas locales.
