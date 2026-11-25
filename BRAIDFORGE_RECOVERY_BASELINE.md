# BRAIDFORGE Recovery: referencia reproducible

Esta rama conserva el firmware Recovery instalado el 24/11/2026. No incluye los motores experimentales 2XM, KSTR, PMRF ni Basimilus; sus IDs 50, 51, 58 y 59 siguen reservados y los snapshots con esos IDs se declaran no disponibles. EBSM conserva el ID 57. Los SHAPES originales disponibles mantienen sus IDs y el formato de snapshots no cambia.

- BIN instalado: 99.200 bytes; SHA-256 `973bd2e1072ac576fed563a1cf804c64e2134f85036ee14251533f203878c656`.
- FLASH completa verificada tras la instalación: SHA-256 `a1d6aaed23e70a1f645aa1f8b08de7c1b484071c20e9901024e9db239f2fad40`. Este hash incluye datos persistentes propios del módulo y no se obtiene compilando el código.
- STM32F103 medium density, 128 KiB FLASH y 20 KiB SRAM; aplicación en `0x08004000`, almacenamiento desde `0x0801F000`.
- Compilador: ARM GCC 4.8.3 Arduino build 20140228, revisión 208322; flags del Makefile `-O2` y `CPPFLAGS=-fno-exceptions -fno-rtti -fstack-usage`.
- Submódulo `stmlib`: commit `9b75e3eca2509552d699236e38a45f2eb97e3c2e`.
- Los recursos `braids/resources.cc` y `.h` ya están versionados. La opción `make -o` impide regenerarlos con el antiguo compilador de recursos para Python 2 y NumPy.

Desde esta rama, con el submódulo inicializado y el toolchain 4.8.3 disponible:

```sh
make -o braids/resources.cc -o braids/resources.h -f braids/makefile \
  TOOLCHAIN_PATH=/ruta/al/arm-4.8.3/ BUILD_ROOT=build/ \
  'CPPFLAGS=-fno-exceptions -fno-rtti -fstack-usage' bin -j4
sha256sum build/braids/braids.bin
```

El enlace limpio reproducido con esos parámetros produjo el mismo SHA-256 del BIN instalado. `build/` está ignorado por Git. Las muestras derivadas de FreePats Synth Bass #2 usadas por EBSM están acompañadas por `tools/braids-arm/prototypes/EBSM_AUDIO_PROVENANCE.md` y la licencia CC0 archivada en ese directorio.

Los artefactos ELF/MAP/BIN de referencia y el respaldo íntegro del trabajo anterior están en la carpeta privada `stable-recovery-20261124-mjiojyv4` bajo `backups/braidforge-private/`. La aprobación auditiva de Recovery, en particular BELL, HARM, WTx4 y EBSM, sigue pendiente.

## Limpieza de la rama 2026-11-25

Los fuentes inactivos de PLK2 y Vintage 2XM se archivaron fuera del árbol activo. `braids/plk2_dsp.cc` y `braids/vintage_2xm.cc` contienen solo comentarios: conservan el orden de objetos del antiguo Makefile y permiten reproducir **exactamente** el BIN instalado. Un enlace limpio sin esos dos objetos conserva el tamaño y las secciones, pero cambia direcciones/códigos y el SHA del BIN; por eso no se eliminan los marcadores. Los encabezados y DSP antiguos, junto con prototipos y WAV, están en el respaldo completo `~/backups/braidforge-repo-cleanup-20261125-7al09_yo/` y en `feature/preset-banks`. El script `tools/braids-arm/build.sh` comprueba el tamaño y el SHA esperados sin acceso a hardware.
