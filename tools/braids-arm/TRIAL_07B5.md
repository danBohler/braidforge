# 07B5: preparación de prueba controlada de INHR y FMBS

Fecha: 2026-11-05. **Solo trabajo offline. No se ha accedido ni programado el STM32.**

## Dos imágenes distintas

| Imagen | BIN | SHA-256 | Último sector ocupado | SRAM asignada |
| --- | ---: | --- | ---: | ---: |
| 07B5 normal | 99.800 B | `31419d84e9c08ea8aaf0740dc0e8d35ac89838d02d86e3b8daf248f48e745e00` | 113 | 19.480 B |
| 07B5 diagnóstica | 100.720 B | `d5464cef148546e9094d180fd657cdb1f0bfed09b893f1f8777cfba9f219070e` | 114 | 19.640 B |

La build diagnóstica está en `/home/bohler/backups/microbraids-profile-07b5-20261105-05/build/braids/`, con ELF, BIN, MAP y ficheros `.su`. Su `manifest.json` contiene los símbolos. El BIN normal sigue siendo `/home/bohler/backups/microbraids-revision-07b5-20261105/braids.bin`; su SHA-256 no cambió al añadir instrumentación condicionada. El límite de la aplicación es `0x0801F000`. La compilación diagnóstica termina en `0x0801C970`, con 9.872 B libres. Ambas variantes dejan intactas las cuatro páginas `0x0801F000–0x0801FFFF`.

La instrumentación cuenta ciclos DWT alrededor de `RenderBlock()`, acumula número, suma de 64 bits, máximo y bloques que superan 18.000 ciclos. Separa INHR, FMBS, algoritmos anteriores y cambios de SHAPE. La medida **incluye las interrupciones que preemptan el renderizador**; el coste de registrar el resultado queda fuera del intervalo, pero afecta al tiempo total de la aplicación. Un bloque de 24 muestras a 96 kHz dispone nominalmente de `72.000.000 × 24 / 96.000 = 18.000` ciclos. La duración efectiva y los ciclos reales solo se conocen en el STM32.

La pila se pinta una sola vez, antes de activar TIM1/SysTick. Se conservan 64 B debajo del MSP actual para no tocar marcos vivos; GCC 4.8.3 informa 24 B para `Initialize()` y 4 B para `PaintRange()` en esta build. El barrido cada 100 ms se hace en el bucle principal. El resultado es la **máxima profundidad observada por escritura**, un límite inferior; no demuestra por sí mismo el peor caso posible. `stack_low_guard_intact` debe permanecer verdadero. La reserva va de `_sstack=0x20000004` a `_estack=0x20000404` (1.024 B); `.bss` termina en `0x20004CB8`. Quedan 840 B de SRAM por encima de `.bss`, que no amplían la reserva MSP. TIM1 tiene prioridad de preempción 0; SysTick y otras interrupciones pueden añadir marcos. El aviso `-fstack-usage` de `core_cm3.c:__get_PSP` indica que GCC no pudo calcular ese marco y no sustituye la observación real.

El informe ocupa 152 B en RAM, en el símbolo `braids::profile_07b5::report`; la diferencia total de `.bss` frente a 07B5 normal es 160 B. Se lee **con el MCU detenido por un depurador que se adjunte sin resetear**, desde la dirección que indique `manifest.json` (en esta build, `0x200049F0`) y longitud `0x98`. Por ejemplo, una vez conectado y detenido GDB, `dump binary memory report.bin 0x200049f0 0x20004a88`; `python3 tools/braids-arm/decode_profile_07b5.py report.bin` interpreta el resultado. Un attach que reinicie el MCU invalida la muestra. Para limpiar solo los contadores antes de un escenario, escribir `0x42355253` en `report.reset_request` (offset 148) mediante el depurador y dejar correr hasta que vuelva a cero; anotar por separado el contador acumulado de underruns. No se escribe FLASH.

## Matriz de medida física pendiente

Registrar versión de BIN, fuente/alimentación, temperatura aproximada, escenario, tiempo, número de bloques, media, máximo, máximo SHAPE, bloques >18.000, delta de underruns, pila tocada y estado del guard. No aprobar un escenario con contador DWT inactivo, guard alterado, underruns nuevos o pérdida de audio. Objetivo inicial conservador para pila: profundidad observada ≤768 B, dejando al menos 256 B dentro de la reserva; si se acerca a ese valor, detener y estudiar el caso con traza, no declarar margen.

1. Basal: diez minutos de algoritmos originales, primero sin CV y después con V/OCT, FM, TRIG, TIMBRE y COLOR activos.
2. INHR y FMBS por separado: notas graves y agudas; cuatro esquinas TIMBRE/COLOR (`0/32767`) y posiciones medias; ataques repetidos, sostenidos y cambios rápidos de controles.
3. Alternar INHR ↔ FMBS ↔ algoritmos originales y observar la categoría `shape change`, los picos y los underruns.
4. Repetir escenarios con actividad de encoder/OLED y CV/TRIG simultáneos para excitar anidamiento de interrupciones. Probar LOAD de presets sin SAVE.
5. Comparar la respuesta musical con el BIN normal en una etapa **posterior y autorizada**. La build diagnóstica añade coste y no debe considerarse equivalente temporal al firmware definitivo.

Las medias por categoría no sustituyen el máximo. El máximo observado tampoco prueba un peor caso absoluto. Un contador superior a 18.000 no identifica por sí solo la causa; correlacionarlo con los underruns y el SHAPE registrado.

## WAV existentes: inspección cuantitativa offline

Se conservan los seis originales en `/home/bohler/backups/microbraids-revision-07b5-20261105/wavs/`; los hashes y métricas están en `wav_metrics.json` junto a la build diagnóstica. Todos son PCM16 mono, 96 kHz, 2 s y no tienen muestras a escala completa. INHR_2 alcanza 32.738 (−0,01 dBFS), con 216 muestras por encima del 95 % de escala y salto adyacente máximo 35.006. FMBS_2 alcanza 29.856 (−0,81 dBFS) y salto 18.641. Los saltos principales coinciden con intervalos de 125 ms del banco de pruebas, por lo que son compatibles con nuevos ataques o cambios impuestos; **no se ha aislado la causa**. No hay evidencia suficiente para descartar aliasing, transitorios audibles ni inestabilidad bajo CV real. Es necesaria escucha comparativa y, para aliasing, barridos controlados y análisis espectral por escenario. No se cambió el DSP.

## Preparación de instalación y vuelta atrás

Esta sección es un plan para una autorización posterior; **ningún comando de programación se ha ejecutado en esta tarea**. El ejecutable `prepare_trial_07b5.py` solo procesa archivos. Exige dos lecturas completas idénticas, aplicación instalada 07B4.1 exacta, bootloader original verificado, ambos bancos globales/snapshots con CRC y confirmación válidos, calibración igual a la lectura confiable de 07B4.1 y P01–P06/P09 presentes. Enumera todos los slots ocupados, calcula imágenes completas esperadas después de borrado y programación para los BIN normal/diagnóstico, y una imagen de retorno a 07B4.1. Nunca contacta al hardware.

Uso **solo después de obtener dos nuevos volcados de 128 KiB** en carpeta exclusiva:

```sh
python3 tools/braids-arm/prepare_trial_07b5.py \
  --read-a /RUTA_NUEVA/flash_A.bin --read-b /RUTA_NUEVA/flash_B.bin \
  --original-backup /home/bohler/backups/microbraids-original/flash_original_A.bin \
  --trusted-07b41 /home/bohler/backups/microbraids-07b41-install-20261105-8efy290y/final_A.bin \
  --installed-bin /home/bohler/backups/microbraids-revision-07b4-1-alt1000-20261105/braids.bin \
  --release-bin /home/bohler/backups/microbraids-revision-07b5-20261105/braids.bin \
  --profile-manifest /home/bohler/backups/microbraids-profile-07b5-20261105-05/manifest.json \
  --output /RUTA_NUEVA/preflight
```

Antes de cualquier escritura futura: identificar STM32F103CBT6/128 KiB por SWD, leer Option Bytes y detenerse si RDP/WRP está activo o ha cambiado; guardar sus logs. Las dos lecturas se hacen por separado (comando de solo lectura conocido: `STM32_Programmer_CLI -c port=SWD mode=UR -r 0x08000000 0x20000 ARCHIVO.bin`). Comparar byte a byte y SHA-256. Si falla cualquier preflight, **no escribir**. La carpeta de salida es nueva y no se reutiliza.

Con nueva autorización explícita, **desde 07B4.1** la build normal requeriría borrar **solo sectores 16–113** y la diagnóstica **solo 16–114**; el número 112 de la instalación anterior sería insuficiente. Si se instala primero la diagnóstica y después se desea pasar a la normal, obtener otras dos lecturas completas y repetir el preflight con `--source profile`: en ese caso el borrado llega hasta **114** para retirar todo el código diagnóstico. Tras el borrado selectivo, leer 128 KiB y comparar con `*_expected_erased.bin`, programar solo el BIN correspondiente en `0x08004000` con `--skipErase`, leer de nuevo dos veces y comparar byte a byte con `*_expected_final.bin`. Comparar Option Bytes, bootloader, sector 115 en adelante y páginas 124–127 con los respaldos. No hacer mass erase, unlock, reintentos destructivos, actualización por audio ni SAVE en la primera prueba. Si hay discrepancia, detener y conservar lecturas/logs.

El retorno a 07B4.1 requiere nueva decisión y lectura completa previa. Borrar 16–114 si se instaló el diagnóstico, programar el BIN 07B4.1 verificado en `0x08004000` y comparar con el plan de rollback reconstruido **a partir del respaldo actual del momento de retorno** con `--source profile`, conservando los bancos existentes. El `rollback_expected_final.bin` del preflight inicial solo representa volver a programar 07B4.1 sobre 07B4.1. El hash de la FLASH completa tras rollback puede diferir del anterior por residuos antiguos eliminados en sectores 113/114; el BIN 07B4.1 y el almacenamiento deben coincidir exactamente. No guardar presets con SHAPE 48/49 antes del retorno: 07B4.1 no los reconoce. Cualquier recuperación de calibración o bancos se estudia aparte usando los dos respaldos completos, sin automatizar borrados.

## Validación realizada aquí

- Build ARM GCC 4.8.3 diagnóstica y build normal: PASS; hash normal sin cambios.
- Prueba host ASan/UBSan de clasificación de ciclos, contador, pinta y barrido de pila: PASS.
- Decodificador de 152 B: PASS con datos sintéticos válidos e inválidos.
- Preflight offline sobre los dos volcados históricos idénticos tras instalar 07B4.1: PASS. Reconoce siete slots P01–P06/P09, generaciones snapshots A=8/B=7 y calibración igual a la confiable. Los hashes esperados de esta simulación histórica no son los hashes definitivos de una instalación futura.
- Transición simulada de imagen diagnóstica a normal y a 07B4.1: PASS; ambos planes borran hasta el sector 114.
- Preflight rechaza dos lecturas distintas, aplicación alterada, bootloader alterado, página global alterada y snapshots alterados: PASS. No se crearon ficheros temporales en el repositorio.

Pendiente físico: ciclos, underruns, profundidad MSP bajo todas las interrupciones, alimentación, salida analógica, ruido/clics y condiciones reales de depurador. El guard no convierte un máximo observado en garantía universal.
