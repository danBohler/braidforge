# BRAIDFORGE Recovery

Estado actual de desarrollo y roadmap: [BRAIDFORGE_STATUS.md](BRAIDFORGE_STATUS.md).

Base reproducible de µBraids con presets, SHAPES originales disponibles y EBSM (ID 57). El firmware **Recovery** instalado se ha reconstruido byte a byte; esta rama no incorpora 2XM Industrial, KSTR, PMRF ni Basimilus.

- BIN Recovery instalado: 99.200 B; SHA-256 `973bd2e1072ac576fed563a1cf804c64e2134f85036ee14251533f203878c656`.
- FLASH completa del módulo al verificar Recovery: SHA-256 `a1d6aaed23e70a1f645aa1f8b08de7c1b484071c20e9901024e9db239f2fad40`. Incluye calibración y presets personales; no se genera con la compilación.
- Referencia Git: rama `baseline/braidforge-recovery`, tag `braidforge-recovery-2026-11-25`. La historia anterior permanece en `feature/preset-banks`.

## Compilar y verificar

Se necesita ARM GCC 4.8.3 Arduino build 20140228 y el submódulo `stmlib` en el commit registrado. Desde la raíz del repositorio:

```sh
TOOLCHAIN_PATH=/ruta/al/arm-4.8.3/ sh tools/braids-arm/build.sh
```

El script solo compila el BIN ARM y comprueba su tamaño y SHA. No programa hardware. Los recursos `braids/resources.cc` y `.h` están versionados y se usan sin regenerarlos. También puede usarse el Dockerfile de `tools/braids-arm/` para obtener el toolchain; los flags exactos, el mapa de memoria y el commit del submódulo figuran en [la referencia de compilación](BRAIDFORGE_RECOVERY_BASELINE.md).

## SHAPES y compatibilidad

Los SHAPES seleccionables conservan sus IDs históricos: 0–15, 18, 24–30, 32–35, 40, 48–49, 52, 54 y 57. Los filtros 17, 19 y 20 están ocultos en SHAPE/RANDOM, pero pueden sonar al cargar snapshots antiguos. Los IDs 16, 21–23, 31, 36–39, 41–46, 50–51, 53, 55–56 y 58–59 no están disponibles; 47 es una ruta interna. Un snapshot con un ID retirado se muestra como `UNAV` y no se redirige a otro DSP. No se ha cambiado el formato persistente, la calibración ni el bootloader.

Los prototipos, WAV, candidatos y registros anteriores están archivados localmente fuera del repositorio en `~/backups/braidforge-repo-cleanup-20261125-7al09_yo/` y en los respaldos privados previos de `~/backups/braidforge-private/`; la rama histórica conserva los archivos que ya estaban versionados. El [informe de base](BRAIDFORGE_BASELINE_AUDIT.md) detalla recursos y dependencias. No se distribuyen aquí ondas privadas de IME ni código privado de Basimilus.

Para estudiar un motor nuevo, crear una rama desde el tag de Recovery: `git switch -c experiment/nombre braidforge-recovery-2026-11-25`. Mantener los IDs, snapshots y sonidos existentes hasta comprobar un enlace y audio reales. Quedan pendientes la aprobación auditiva de BELL, HARM, WTx4 y EBSM, y mediciones físicas de CPU/pila para motores nuevos.

## Créditos y licencia originales

---

Mutable Instruments' Eurorack Modules.

* [Beads](http://mutable-instruments.net/modules/beads): Texture synthesizer (1).
* [Blades](http://mutable-instruments.net/modules/blades): Dual multimode filter.
* [Blinds](http://mutable-instruments.net/modules/blinds): Quad VC-polarizer.
* [Braids](http://mutable-instruments.net/modules/braids): Macro-oscillator.
* [Branches](http://mutable-instruments.net/modules/branches): Dual Bernoulli gate.
* [Clouds](http://mutable-instruments.net/modules/clouds): Texture synthesizer.
* [Ears](http://mutable-instruments.net/modules/ears): Contact microphone.
* [Edges](http://mutable-instruments.net/modules/edges): Quad chiptune digital oscillator.
* [Elements](http://mutable-instruments.net/modules/elements): Modal synthesizer.
* [Frames](http://mutable-instruments.net/modules/frames): Keyframer/mixer.
* [Grids](http://mutable-instruments.net/modules/grids): Topographic drum sequencer.
* [Kinks](http://mutable-instruments.net/modules/kinks): Utility module - rectifier, analog logic, S&H, noise.
* [Links](http://mutable-instruments.net/modules/links): Utility module - buffer, mixer.
* [Marbles](http://mutable-instruments.net/modules/marbles): Random sampler.
* [Peaks](http://mutable-instruments.net/modules/peaks): Dual trigger converter.
* [Plaits](http://mutable-instruments.net/modules/plaits): Macro oscillator.
* [Rings](http://mutable-instruments.net/modules/rings): Resonator.
* [Ripples](http://mutable-instruments.net/modules/ripples): Liquid 2-pole BP, 2-pole LP and 4-pole LP filter.
* [Shades](http://mutable-instruments.net/modules/shades): Triple attenuverter.
* [Shelves](http://mutable-instruments.net/modules/shelves): EQ filter.
* [Stages](http://mutable-instruments.net/modules/stages): Segment generator.
* [Streams](http://mutable-instruments.net/modules/streams): Dual dynamics gate.
* [Tides](http://mutable-instruments.net/modules/tides): Tidal modulator.
* [Veils](http://mutable-instruments.net/modules/veils): Quad VCA.
* [Volts](http://mutable-instruments.net/modules/volts): +5V power module.
* [Warps](http://mutable-instruments.net/modules/warps): Meta-modulator.
* [Yarns](http://mutable-instruments.net/modules/yarns): MIDI interface.

(1) Code provided as is, builds on a Desktop platform but not verified to build and run on a module. Install at your own risks.

License
=======

Code (AVR projects): GPL3.0.

Code (STM32F projects): MIT license.

Hardware: cc-by-sa-3.0

By: Emilie Gillet (emilie.o.gillet@gmail.com)

Guidelines for derivative works
===============================

**Mutable Instruments is a registered trademark.**

The name "Mutable Instruments" should not be used on any of the derivative works you create from these files.

We do not recommend you to keep the original name of the Mutable Instruments module for your derivative works.

For example, your 5U adaptation of Mutable Instruments Clouds can be called "Foobar Modular - Particle Generator".
