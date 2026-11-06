# 07B2 — actualización automática preparada, pendiente de autorización

**No se ha ejecutado STM32CubeProgrammer ni se ha accedido al módulo.**
Script único: `install_revision_07b2_safe.py`. Su invocación sin `--execute`
solo valida el paquete offline y muestra el plan. El script exige dos
volcados completos nuevos y coincidentes con 07B1 antes de permitir borrar.
Cada operación posterior se comprueba con una lectura completa. Un fallo
detiene la secuencia; no hay reintentos ni recuperación automática.
En ejecución también fija la ruta y SHA-256 del binario local de
STM32CubeProgrammer 2.16.0 (`d22c0b492f22e43b29f4e53379ae2cd95a527210d9675f081bd65966d661b81a`).

## Conflicto entre alcance y hash esperado

`braids.bin` mide 98.568 bytes y ocupa `0x08004000–0x0801C107`; su última
página es el sector **112**. Sin embargo, en el respaldo 07B1 el sector 113
contiene **875 bytes** diferentes de `FF`. El verificador y el manual 07B2
anteriores construyen `flash.after.bin` borrando los sectores **16–123**.
Por ello no puede alcanzarse su SHA-256 `aa27c9fa…` borrando solo 16–112.

| Plan | Sectores borrados | SHA-256 final de 128 KiB | Resultado |
| --- | --- | --- | --- |
| Conservador | 16–112 | `e06b25d201a5d13b795f4d36f9eb709f18e70d3b886d2bdfd30909fb0cee73df` | Conserva el sector 113 antiguo |
| Imagen 07B2 canónica | 16–113 | `aa27c9fa1be7d38a56943554cb9a94ec04ea9563a3f5556a866c32bfc51eb6e8` | Borra también el sector 113 |

Los sectores 114–123 ya están borrados en el respaldo, por lo que ninguno de
los dos planes necesita tocarlos. **Antes de instalar hay que aprobar uno de
estos dos pares de sector/hash.** La preferencia actual del usuario es 16–112;
el script lo usa por defecto. El SHA-256 `aa27…` suministrado requiere aprobar
el borrado adicional del sector 113. No existe una ejecución que cumpla ambas
condiciones simultáneamente.

## Preflight offline y futura ejecución manual

Desde el repositorio:

```bash
python3 -B tools/braids-legacy/install_revision_07b2_safe.py
python3 -B tools/braids-legacy/install_revision_07b2_safe.py --last-sector 113
```

Estos dos comandos **no acceden al hardware**. Comprueban SHA-256 de todo el
paquete, coincidencia ELF/BIN, dirección de inicio, fin `0x0801C108`, último
sector, integridad de las imágenes esperadas y conservación byte a byte del
bootloader y las cuatro páginas de almacenamiento. No regeneran ni alteran
los originales.

Tras recibir autorización expresa para un par concreto, la sesión futura
podría invocar **una sola vez** el script con `--execute`, el número de sector,
el hash aprobado y una carpeta nueva para los volcados. Ejemplo del plan
conservador, **documentado pero no ejecutado**:

```bash
python3 -B tools/braids-legacy/install_revision_07b2_safe.py \
  --execute --last-sector 112 \
  --approved-final-sha e06b25d201a5d13b795f4d36f9eb709f18e70d3b886d2bdfd30909fb0cee73df \
  --readbacks /home/bohler/backups/microbraids-07b2-readbacks-NEW
```

Para la imagen canónica, usar `--last-sector 113` y su hash `aa27…`, **solo si
se autoriza expresamente ese sector adicional**. El script no permite un
hash que no corresponda al alcance elegido. La carpeta debe no existir.

## Secuencia automática después de `--execute`

1. Validar paquete y hashes offline antes de llamar al programador.
2. Mostrar Option Bytes en modo lectura; guardar el registro.
3. Leer **dos veces**, por separado, los 128 KiB y comparar ambos volcados
   byte a byte con la imagen 07B1 de SHA-256 `0057003e…`.
4. Exigir una confirmación local única tras revisar Device ID `0x410`, tamaño
   128 KiB, RDP/WRP desactivados y alimentación estable. No se cambia ningún
   Option Byte.
5. Borrar exclusivamente el conjunto de sectores aprobado, nunca 0–15 ni
   124–127. Leer los 128 KiB y comparar con la imagen de borrado calculada.
6. Programar **solo** `braids.bin` a `0x08004000` con `--skipErase` y `-v`.
   No se programa el ELF ni una imagen completa.
7. Leer los 128 KiB dos veces y compararlos byte a byte con la imagen final
   calculada. Consultar Option Bytes de nuevo y detenerse si cambia la salida.

Cada comando y su salida quedan en el directorio nuevo. Las órdenes `-e` y
`--skipErase -w` son las **únicas que modifican FLASH**. La consulta `-ob
displ` y las lecturas `-r` son de solo lectura. El script no envía órdenes
de mass erase, desbloqueo, recuperación, reset ni SAVE. El firmware 07B2
contiene SAVE físico, pero el arranque no lo invoca: requiere YES en la UI.
Durante la primera prueba se deben comprobar solamente arranque, audio,
encoder, SHAPE y OLED. La primera prueba de SAVE se planificará aparte, con
un nuevo volcado completo, control de alimentación, marca de agua de MSP y
observación del DAC/FPEC.

## Parada y recuperación

Si falla la identificación, una lectura, una comparación, un comando de
escritura o una verificación, **detenerse y conservar todos los archivos**.
No ejecutar un segundo borrado ni reintentar automáticamente. La recuperación
requiere diagnóstico del volcado resultante y una orden separada basada en el
respaldo verificado de esta unidad. En particular, contrastar primero los
sectores 0–15 y 124–127 con el respaldo 07B1; cualquier diferencia en ellos
bloquea un plan de recuperación limitado a la aplicación.

La prueba offline de este procedimiento no sustituye una medición de
alimentación, pila y audio durante FPEC ni valida físicamente el programador.
