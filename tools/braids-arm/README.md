# Compilación ARM de BRAIDFORGE Recovery

Esta carpeta contiene el constructor local y un Dockerfile para ARM GCC 4.8.3. El BIN de referencia es 99.200 B con SHA-256 `973bd2e1072ac576fed563a1cf804c64e2134f85036ee14251533f203878c656`.

Desde la raíz del repositorio, con `stmlib` inicializado:

```sh
TOOLCHAIN_PATH=/ruta/al/arm-4.8.3/ sh tools/braids-arm/build.sh
```

El Dockerfile fija el archivo público del toolchain por SHA-256. Para usarlo:

```sh
docker build -t braidforge-arm:4.8.3 -f tools/braids-arm/Dockerfile tools/braids-arm
docker run --rm --network none --user "$(id -u):$(id -g)" -v "$PWD:/src" braidforge-arm:4.8.3 sh tools/braids-arm/build.sh
```

El script no usa `upload`, ST-LINK ni bootloader. Los recursos generados de Braids están versionados y se dejan intactos para reproducir el BIN. Véanse `BRAIDFORGE_RECOVERY_BASELINE.md` y `BRAIDFORGE_BASELINE_AUDIT.md` para flags, mapa y límites.
