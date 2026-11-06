#!/usr/bin/env python3
"""Offline 128x32 preview of the existing STM32/µBraids 14-segment display.

Reads the generated STM32 glyph table. Segment coordinates follow Magpie's
Display Code/mbraidsv3/mbraidsv3.ino testOutput(), with q0..q13 mapped to
STM32 glyph bits 15..2 through the Rev 2 shift registers and mux.
"""

import argparse
import html
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUTPUT = Path(__file__).with_name("OLED_04G2.svg")


def glyph_table():
    source = (ROOT / "braids/resources.cc").read_text(encoding="utf-8")
    match = re.search(
        r"const uint16_t chr_characters\[\]\s*=\s*\{([^}]*)\};", source, re.S
    )
    if match is None:
        raise ValueError("No se encontró chr_characters en resources.cc")
    values = [int(item) for item in re.findall(r"\b\d+\b", match.group(1))]
    if len(values) != 256 or any(value & 3 for value in values):
        raise ValueError("Tabla STM32 inesperada: se esperaban 256 máscaras de 14 bits")
    return values


def name_frame(name, frame, dirty=False):
    """Ui::PrintPresetName, including the fixed fourth-position dirty mark."""
    if len(name) > 10:
        raise ValueError("El formato admite como máximo diez caracteres")
    width = 3 if dirty else 4
    offset = frame % (len(name) + 1) if len(name) > width else 0
    chars = list("    ")
    for index in range(width):
        if offset + index < len(name):
            chars[index] = name[offset + index]
    if dirty:
        chars[3] = "*"
    return "".join(chars)


def browser_frame(slot, name, shape, frame, status="ready"):
    """Ui::RefreshDisplay for browser and SAVE AS selection at 400 ms/frame."""
    if not 1 <= slot <= 64:
        raise ValueError("Ranura fuera de P01–P64")
    length = len(name) if status == "ready" else 0
    name_frames = length + 1 if length > 4 else 2
    cycle = 2 + name_frames + 2
    current = frame % cycle
    if current < 2:
        return "P%02d " % slot
    if status == "ready":
        if current < 2 + name_frames:
            return name_frame(name, current - 2)
        return shape
    return {
        "empty": "EmPt",
        "bad": "BAD ",
        "unavailable": "UNAV",
        "conflict": "CNFL",
        "no_bank": "NOBK",
    }[status]


def name_editor_frame(name, position, character_mode, elapsed_ms):
    """Ui::PrintNameEditor for a ten-cell editor buffer and DONE sentinel."""
    if len(name) != 10 or not 0 <= position <= 10:
        raise ValueError("El editor requiere diez celdas y posición 0–10")
    if position == 10:
        return "DONE"
    if character_mode and (elapsed_ms // 500) % 2 == 0:
        return "CHAR"
    start = 0 if position < 2 else 6 if position > 8 else position - 2
    text = list(name[start:start + 4])
    if not character_mode and (elapsed_ms // 300) & 1:
        cursor = position - start
        text[cursor] = " " if text[cursor] == "_" else "_"
    return "".join(text)


def segment_svg(q):
    rects = {
        0: (4, 1, 23, 3),
        1: (27, 4, 3, 11),
        2: (27, 17, 3, 11),
        3: (4, 28, 23, 3),
        4: (2, 17, 3, 11),
        5: (2, 4, 3, 11),
        7: (15, 5, 3, 10),
        9: (16, 15, 10, 3),
        11: (15, 17, 3, 10),
        13: (5, 15, 9, 3),
    }
    if q in rects:
        x, y, width, height = rects[q]
        return '<rect x="%s" y="%s" width="%s" height="%s" rx="1"/>' % (
            x, y, width, height
        )
    diagonals = {
        6: ((5, 5, 14, 14), (6, 5, 14, 13), (5, 6, 13, 14)),
        8: ((17, 14, 26, 5), (18, 14, 26, 6), (17, 13, 25, 5)),
        10: ((17, 17, 27, 27), (18, 17, 27, 26), (17, 18, 26, 27)),
        12: ((5, 27, 14, 17), (5, 26, 13, 17), (6, 27, 14, 18)),
    }
    return "".join(
        '<line x1="%s" y1="%s" x2="%s" y2="%s"/>' % points
        for points in diagonals[q]
    )


def display_svg(text, table, x, y):
    if len(text) != 4:
        raise ValueError("La interfaz debe imprimir exactamente cuatro posiciones")
    result = [
        '<g transform="translate(%d %d)" fill="#67e0ff" stroke="#67e0ff" '
        'stroke-width="1" stroke-linecap="round">' % (x, y),
        '<rect x="0" y="0" width="128" height="32" rx="3" '
        'fill="#05101a" stroke="#27455b"/>',
    ]
    for position, char in enumerate(text):
        code = ord(char)
        if code > 255:
            raise ValueError("Caracter fuera del mapa STM32")
        mask = table[code]
        result.append('<g transform="translate(%d 0)">' % (position * 32))
        result.extend(segment_svg(q) for q in range(14) if mask & (1 << (15 - q)))
        result.append("</g>")
    result.append("</g>")
    return "".join(result)


def scenes():
    """Representative frames from the current Ui::RefreshDisplay branches."""
    rows = [
        ("Nombre LEON_LIVE1 · 0 ms", name_frame("LEON_LIVE1", 0)),
        ("Nombre LEON_LIVE1 · 1050 ms", name_frame("LEON_LIVE1", 3)),
        ("Nombre LEON_LIVE1 · 3150 ms", name_frame("LEON_LIVE1", 9)),
        ("Modificado · 0 ms", name_frame("LEON_LIVE1", 0, True)),
        ("Modificado · 1050 ms", name_frame("LEON_LIVE1", 3, True)),
        ("Navegador P01 · 0–799 ms", browser_frame(1, "LEON_LIVE1", "CSAW", 0)),
        ("Navegador P01 · 800 ms", browser_frame(1, "LEON_LIVE1", "CSAW", 2)),
        ("Navegador P01 · 5200–5999 ms", browser_frame(1, "LEON_LIVE1", "CSAW", 13)),
        ("Navegador P64 vacío · 0 ms", browser_frame(64, "", "", 0, "empty")),
        ("Navegador P64 vacío · 800 ms", browser_frame(64, "", "", 2, "empty")),
        ("Ranura corrupta", browser_frame(2, "", "", 2, "bad")),
        ("SHAPE retirado", browser_frame(3, "", "", 2, "unavailable")),
        ("Carrusel SHAPE", "SHAP"),
        ("Editor SHAPE · CSAW", "CSAW"),
        ("Editor SHAPE · CYMB", "CYMB"),
        ("Carrusel SAVE", "SAVE"),
        ("Carrusel SAVE AS · 0–699 ms", "SAVE"),
        ("Carrusel SAVE AS · 700–1399 ms", "AS  "),
        ("Carrusel NAME", "NAME"),
        ("Editor NAME · posición 1, 0 ms", name_editor_frame("BOHLER_01 ", 1, False, 0)),
        ("Editor NAME · posición 1, 300 ms", name_editor_frame("BOHLER_01 ", 1, False, 300)),
        ("Editor NAME · carácter, 0 ms", name_editor_frame("BOHLER_01 ", 1, True, 0)),
        ("Editor NAME · carácter, 500 ms", name_editor_frame("BOHLER_01 ", 1, True, 500)),
        ("Editor NAME · fin", name_editor_frame("BOHLER_01 ", 10, False, 0)),
        ("Confirmación inicial", "NO  "),
        ("Confirmación positiva", "YES "),
        ("Guardado rechazado", "FAIL"),
        ("Función no disponible", "OFF "),
        ("RANDOM TCOL", "TCOL"),
        ("RANDOM ALL", "ALL "),
        ("Sin banco", "NOBK"),
        ("Conflicto de bancos", "CNFL"),
        ("Sin preset activo", "NONE"),
        ("Carrusel SETTINGS", "SET "),
        ("Glifos iguales · S", "S   "),
        ("Glifos iguales · 5", "5   "),
        ("Glifos iguales · X/x", "Xx  "),
    ]
    return rows


def render(rows, table):
    row_height = 49
    width = 820
    height = 86 + len(rows) * row_height
    parts = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" '
        'viewBox="0 0 %d %d">' % (width, height, width, height),
        '<rect width="100%" height="100%" fill="#101a24"/>',
        '<text x="24" y="32" fill="#f5f7fa" font-family="sans-serif" '
        'font-size="21">microBraids Rev 2 · vista offline de 14 segmentos</text>',
        '<text x="24" y="57" fill="#a9b9c8" font-family="sans-serif" '
        'font-size="12">Patrones STM32 · posiciones y trazos del sketch ATmega · 128 × 32 px por pantalla</text>',
    ]
    for index, (label, text) in enumerate(rows):
        y = 78 + index * row_height
        parts.append(
            '<text x="24" y="%d" fill="#d3dfeb" font-family="sans-serif" '
            'font-size="15">%s</text>' % (y + 22, html.escape(label))
        )
        parts.append(display_svg(text, table, 430, y))
        parts.append(
            '<text x="574" y="%d" fill="#96aabc" font-family="monospace" '
            'font-size="13">%s</text>' % (y + 21, html.escape(repr(text)))
        )
    parts.append("</svg>\n")
    return "\n".join(parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    arguments = parser.parse_args()
    table = glyph_table()
    rows = scenes()
    arguments.output.write_text(render(rows, table), encoding="utf-8")
    print("%d pantallas generadas en %s" % (len(rows), arguments.output))


if __name__ == "__main__":
    main()
