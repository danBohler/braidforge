# BRAIDFORGE — estado y roadmap

Actualizado: 28/11/2026. Rama de trabajo conservada: `feature/2xm-industrial`.

## Checkpoint

- **BASM ID 59, Extended Sustain:** código exacto incorporado desde la copia
  privada correspondiente al firmware instalado y verificado. El usuario aprueba
  musicalmente la versión: decay mínimo nominal 275 ms; COLOR máximo sostiene con
  GATE activo; release nominal 250 ms; seis operadores, TIMBRE y folding presentes.
- **Integridad de firmware:** BIN 108.664 B, SHA-256
  `fb0b2c6f740311aa9928077f993e747804d2162e12851246aeffcd8f37686b22`.
  Instalación verificada mediante doble lectura. El BIN normal no contiene
  medición DWT ni marca de agua de pila; la ventana de validación temporizada fue
  detenida por petición del usuario, por lo que no se declara un límite temporal
  formal.
- **Otros motores:** 2XM (50), KSTR (51), EBSM (57), WTx4 (40), BELL, HARM y los
  SHAPES restantes se conservan. No se incluye aquí material experimental EBSM o
  Cursus.
- **Recursos reportados:** FLASH libre 1.928 B por linker (904 B hasta el límite
  anterior a la página protegida 123); SRAM sin asignar 544 B.
- **Archivos privados:** BIN, ELF, MAP, WAV, hashes, fuentes completos, backup y
  registros de instalación están en
  `/home/bohler/backups/braidforge-private/basm-extended-sustain-20261128/`.
  No versionar volcados FLASH, Option Bytes, snapshots extraídos ni datos del
  módulo.

## GATE de sustain

El nivel continuo entra a BASM desde la lectura física activa-baja de GATE; el
TRIG sigue siendo una articulación. La prueba que inicialmente pareció no sostener
la nota usaba solo CV/V-OCT y no tenía GATE conectado. Para una nota larga, conectar
la salida GATE mantenida del Black Sequencer a GATE del µBraids. Esto no cambia la
política TRIG de los demás SHAPES.

## Roadmap

1. **Cursus Iteritas:** iniciar un estudio aislado desde este checkpoint, sin
   modificar los motores aprobados. Revisar primero procedencia, licencia y
   alcance de redistribución de fuentes y recursos.
2. Mantener BASM como referencia aprobada y preservar los cuatro cambios de fuente
   de Extended Sustain junto con su documentación.
3. Antes de cualquier futura instalación, preparar una candidata separada y un
   preflight independiente; no alterar el firmware instalado durante el estudio.

Este checkpoint no incluye prototipos, recursos ni cambios de Cursus o EBSM.
