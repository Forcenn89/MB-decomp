#!/usr/bin/env python3
"""Bake 2x-resolution UI text bitmap sheets with the supplied Anton font.

The generated resource keeps frame order and stores the logical digit advance.
The game reads it as one RCDATA payload, so no font install is needed at run
time. Requires Pillow and an Anton.ttf supplied on the command line.
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


SCALE = 4
OUTPUT_SCALE = 2
ASSETS = Path(__file__).resolve().parents[3] / "baseline_stage1/assets/bitmap_bmp"
HUD_DIGIT_ADVANCE = 14
HUD_FONT_SIZE = 22
HUD_BASELINE = 21
LOST_GOLD_X = 198
LOST_GOLD_BASELINE = 26

PALETTES = {
    "gold": ((255, 249, 214), (225, 151, 38)),
    "dim": ((180, 171, 152), (111, 99, 79)),
    "cyan": ((231, 255, 250), (18, 164, 143)),
    "blue": ((191, 231, 255), (20, 83, 209)),
    "green": ((192, 255, 219), (0, 128, 79)),
    "violet": ((229, 220, 255), (112, 82, 224)),
    "pink": ((255, 225, 238), (237, 78, 137)),
    "red": ((255, 193, 188), (197, 49, 53)),
    "white": ((255, 255, 255), (218, 218, 218)),
}

MONTHS = (
    "JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE",
    "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER",
)
WANDS = (
    "SINGLE WAND", "DOUBLE WAND", "TRIPLE WAND",
    "SINGLE WAND X", "DOUBLE WAND X", "TRIPLE WAND X",
)


def source_image(resource_id: int) -> tuple[Image.Image, tuple[int, int, int]]:
    path = ASSETS / f"RT_BITMAP_{resource_id}_0409.bmp"
    if not path.is_file():
        raise FileNotFoundError(path)
    image = Image.open(path).convert("RGB")
    key = image.getpixel((0, 0))
    rgba = image.convert("RGBA")
    pixels = rgba.load()
    for y in range(rgba.height):
        for x in range(rgba.width):
            r, g, b, _ = pixels[x, y]
            pixels[x, y] = (r, g, b, 0 if (r, g, b) == key else 255)
    rgba = rgba.resize((rgba.width * OUTPUT_SCALE, rgba.height * OUTPUT_SCALE),
                       Image.Resampling.LANCZOS)
    return rgba, key


def draw_label(canvas: Image.Image, box: tuple[int, int, int, int], text: str,
               font_path: Path, palette: str, min_size: int = 5,
               max_size: int | None = None, margin: int = 2,
               stroke: int = 1) -> None:
    """Draw centered anti-aliased Anton text into a fixed original-size box."""
    x, y, width, height = box
    if not text or width <= 0 or height <= 0:
        return
    max_size = max_size or height
    chosen = None
    chosen_bbox = None
    for size in range(max_size, min_size - 1, -1):
        font = ImageFont.truetype(str(font_path), size * SCALE)
        bbox = font.getbbox(text, stroke_width=stroke * SCALE)
        if bbox[2] - bbox[0] <= max(1, width - 2 * margin) * SCALE and \
           bbox[3] - bbox[1] <= max(1, height - 2 * margin) * SCALE:
            chosen, chosen_bbox = font, bbox
            break
    if chosen is None or chosen_bbox is None:
        return

    w, h = width * SCALE, height * SCALE
    text_w, text_h = chosen_bbox[2] - chosen_bbox[0], chosen_bbox[3] - chosen_bbox[1]
    origin = ((w - text_w) // 2 - chosen_bbox[0],
              (h - text_h) // 2 - chosen_bbox[1])
    paint_label(canvas, box, text, chosen, palette, origin, stroke)


def paint_label(canvas: Image.Image, box: tuple[int, int, int, int], text: str,
                font: ImageFont.FreeTypeFont, palette: str,
                origin: tuple[int, int], stroke: int, anchor: str | None = None) -> None:
    x, y, width, height = box
    w, h = width * SCALE, height * SCALE
    outline_mask = Image.new("L", (w, h), 0)
    glyph_mask = Image.new("L", (w, h), 0)
    shadow_mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(outline_mask).text(
        origin, text, font=font, anchor=anchor, fill=255, stroke_width=stroke * SCALE,
        stroke_fill=255,
    )
    ImageDraw.Draw(glyph_mask).text(origin, text, font=font, anchor=anchor, fill=255)
    shadow_origin = (origin[0] + SCALE, origin[1] + SCALE)
    ImageDraw.Draw(shadow_mask).text(
        shadow_origin, text, font=font, anchor=anchor, fill=255,
        stroke_width=stroke * SCALE, stroke_fill=255,
    )

    start, end = PALETTES[palette]
    fill = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    fill_px = fill.load()
    glyph_bounds = glyph_mask.getbbox()
    if glyph_bounds:
        top, bottom = glyph_bounds[1], max(glyph_bounds[1] + 1, glyph_bounds[3] - 1)
        for row in range(glyph_bounds[1], glyph_bounds[3]):
            t = (row - top) / max(1, bottom - top)
            color = tuple(round(a + (b - a) * t) for a, b in zip(start, end))
            for col in range(glyph_bounds[0], glyph_bounds[2]):
                fill_px[col, row] = (*color, 255)
    fill.putalpha(glyph_mask)

    outline = Image.new("RGBA", (w, h), (23, 13, 8, 0))
    outline.putalpha(outline_mask)
    shadow = Image.new("RGBA", (w, h), (12, 8, 20, 0))
    shadow.putalpha(shadow_mask)
    art = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    art.alpha_composite(shadow)
    art.alpha_composite(outline)
    art.alpha_composite(fill)
    art = art.resize((width, height), Image.Resampling.LANCZOS)
    canvas.alpha_composite(art, (x, y))


def blank_frame(source: Image.Image, key: tuple[int, int, int], frame_y: int,
                frame_height: int) -> Image.Image:
    frame = Image.new("RGBA", (source.width, frame_height), (*key, 0))
    return frame


def replace_strip(resource_id: int, labels: list[tuple[str, str]], font: Path,
                  frame_count: int = 1, inset: int = 2,
                  width_ratio: float = 1.0, max_size: int | None = None) -> Image.Image:
    source, key = source_image(resource_id)
    inset *= OUTPUT_SCALE
    frame_height = source.height // frame_count
    result = Image.new("RGBA", source.size, (*key, 0))
    for index, (text, color) in enumerate(labels):
        frame = blank_frame(source, key, index * frame_height, frame_height)
        text_width = max(1, round(source.width * width_ratio))
        left = (source.width - text_width) // 2
        draw_label(frame, (left + inset, inset, text_width - 2 * inset,
                           frame_height - 2 * inset), text, font, color,
                   max_size=max_size or frame_height)
        result.alpha_composite(frame, (0, index * frame_height))
    return result


def paint_line(canvas: Image.Image, box: tuple[int, int, int, int], text: str,
               font: ImageFont.FreeTypeFont, palette: str, baseline: int,
               alignment: str = "center") -> None:
    """Use one font size and baseline across independently positioned sprites."""
    stroke = OUTPUT_SCALE
    left, _, right, _ = font.getbbox(text, anchor="ls", stroke_width=stroke * SCALE)
    spare = box[2] * SCALE - (right - left) - SCALE
    inset = {"left": 0, "center": spare // 2, "right": spare}[alignment]
    paint_label(canvas, box, text, font, palette,
                (inset - left, baseline * OUTPUT_SCALE * SCALE), stroke, anchor="ls")


def replace_digit_strip(resource_id: int, font_path: Path, glyphs: str,
                        advance: int, size: int, baseline: int,
                        standalone: bool = False) -> Image.Image:
    source, _ = source_image(resource_id)
    frame_height = source.height // len(glyphs)
    cell_width = advance * OUTPUT_SCALE
    # JNumber and the Vulkan HUD both derive the digit advance from width / 3.
    # A slot index is a standalone sprite and has no following digit.
    width = cell_width if standalone else cell_width * 3
    result = Image.new("RGBA", (width, source.height))
    font = ImageFont.truetype(str(font_path), size * OUTPUT_SCALE * SCALE)
    for index, glyph in enumerate(glyphs):
        paint_line(result, (0, index * frame_height, cell_width, frame_height),
                   glyph, font, "gold", baseline)
    return result


def replace_symbol(resource_id: int, text: str, font_path: Path, advance: int) -> Image.Image:
    source, _ = source_image(resource_id)
    cell_width = advance * OUTPUT_SCALE
    result = Image.new("RGBA", (cell_width * 3, source.height))
    font = ImageFont.truetype(str(font_path), HUD_FONT_SIZE * OUTPUT_SCALE * SCALE)
    paint_line(result, (0, 0, cell_width, source.height), text, font, "gold", HUD_BASELINE)
    return result


def composite_lost_gold(resource_id: int, font_path: Path, palette: str) -> Image.Image:
    image, _ = source_image(resource_id)
    s = OUTPUT_SCALE
    # Original icon is restored from imported bitmaps at runtime.
    image = Image.new("RGBA", image.size, (0, 0, 0, 0))
    font = ImageFont.truetype(str(font_path), HUD_FONT_SIZE * s * SCALE)
    # Leave a four-pixel space on either side of the three tabular digits.
    prefix_right = LOST_GOLD_X - 4
    suffix_left = LOST_GOLD_X + 3 * HUD_DIGIT_ADVANCE + 4
    paint_line(image, (40 * s, 0, (prefix_right - 40) * s, image.height),
               "YOU HAVE LOST", font, palette, LOST_GOLD_BASELINE, "right")
    paint_line(image, (suffix_left * s, 0, image.width - suffix_left * s, image.height),
               "GOLD.", font, palette, LOST_GOLD_BASELINE, "left")
    return image


def shop_exit(font: Path) -> Image.Image:
    image, key = source_image(537)
    # Original frame is restored from imported bitmaps at runtime.
    image = Image.new("RGBA", image.size, (0, 0, 0, 0))
    s = OUTPUT_SCALE
    ImageDraw.Draw(image).rectangle((22 * s, 5 * s, 71 * s, 30 * s), fill=(95, 94, 172, 255))
    draw_label(image, (24 * s, 6 * s, 45 * s, 23 * s), "EXIT", font, "gold",
               max_size=20 * s, margin=s)
    return image


def instruction_line(font: Path) -> Image.Image:
    image, key = source_image(570)
    image = Image.new("RGBA", image.size, (*key, 0))
    chunks = (
        (0, 69, "ENTER KEY", "gold"),
        (78, 83, "SELECT SLOT", "cyan"),
        (171, 87, "DELETE KEY", "gold"),
        (267, 102, "DELETE SAVED GAME", "cyan"),
    )
    for x, width, text, color in chunks:
        s = OUTPUT_SCALE
        draw_label(image, (x * s, s, width * s, 19 * s), text, font, color,
                   max_size=11 * s, min_size=4 * s, margin=0, stroke=0)
    return image


def credits(resource_id: int, font: Path, text_lines: tuple[str, ...], color: str) -> Image.Image:
    source, key = source_image(resource_id)
    result = Image.new("RGBA", source.size, (*key, 0))
    line_height = source.height // len(text_lines)
    for index, line in enumerate(text_lines):
        s = OUTPUT_SCALE
        draw_label(result, (2 * s, index * line_height, source.width - 4 * s, line_height),
                   line, font, color, min_size=6 * s, max_size=line_height - 2 * s,
                   margin=s, stroke=s)
    return result


def build(font: Path, output: Path) -> None:
    built: dict[int, Image.Image] = {}
    text_specs = {
        185: [("LEVEL", "cyan")],
        191: [("FPS", "pink")],
        200: [("BACK", "gold"), ("BACK", "dim")],
        201: [("EXIT", "gold"), ("EXIT", "dim")],
        204: [("SELECT LEVEL", "gold"), ("SELECT LEVEL", "dim")],
        205: [("START", "gold"), ("START", "dim")],
        247: [("UNREGISTERED", "red")],
        248: [("Copyright © 2003-2009 Saito Games", "gold")],
        409: [("GOLD", "violet")], 410: [("GOLD", "pink")],
        411: [("LIFE", "violet")], 412: [("LIFE", "pink")],
        413: [("MP", "violet")], 414: [("MP", "pink")],
        417: [("TORCH", "cyan")], 527: [("BOSS", "cyan")],
        541: [("MAGIC LEVEL", "pink")], 542: [("WAND", "violet")],
        543: [("WAND", "pink")], 544: [("MAGIC LEVEL", "violet")],
        545: [("MAGIC SHOP", "gold")], 546: [("WORLD MAP", "blue")],
        550: [("WORLD 1", "green")], 551: [("WORLD 2", "green")],
        552: [("WORLD 3", "green")], 553: [("WORLD 4", "green")],
        562: [("2 PLAYERS", "gold"), ("2 PLAYERS", "dim")],
        563: [("1 PLAYER", "gold"), ("1 PLAYER", "dim")],
        567: [("DATE", "cyan")], 568: [("EMPTY", "white")],
        572: [("2 PLAYERS", "blue")], 573: [("1 PLAYER", "blue")],
        640: [("CANCEL", "gold"), ("CANCEL", "dim")],
        641: [("OKAY", "gold"), ("OKAY", "dim")],
    }
    for resource_id, labels in text_specs.items():
        built[resource_id] = replace_strip(
            resource_id, labels, font, frame_count=len(labels),
            inset=2, max_size=None,
        )

    built[186] = replace_digit_strip(186, font, "0123456789",
                                     HUD_DIGIT_ADVANCE, HUD_FONT_SIZE, HUD_BASELINE)
    built[187] = replace_digit_strip(187, font, "0123456789", 12, 19, 18)
    built[418] = replace_symbol(418, "/", font, 12)
    built[419] = replace_symbol(419, "-", font, 10)
    built[574] = replace_digit_strip(574, font, "12345678", 29, 29, 29, standalone=True)
    built[540] = replace_strip(540, [(text, "gold") for text in WANDS],
                               font, frame_count=6, inset=1, width_ratio=1.0,
                               max_size=23 * OUTPUT_SCALE)
    built[569] = replace_strip(569, [(text, "gold") for text in MONTHS],
                               font, frame_count=12, inset=1, width_ratio=1.0,
                               max_size=19 * OUTPUT_SCALE)
    built[537] = shop_exit(font)
    built[570] = instruction_line(font)
    built[560] = composite_lost_gold(560, font, "violet")
    built[561] = composite_lost_gold(561, font, "pink")
    built[639] = replace_strip(639, [("DO YOU WANT TO DELETE THIS GAME?", "violet")],
                               font, max_size=23 * OUTPUT_SCALE)
    built[716] = credits(716, font, ("CREATED BY", "JAMES SAITO"), "white")
    built[717] = credits(717, font, ("SPECIAL THANKS TO", "ROBERT WATSON",
                                     "BOJAN UROSEVIC", "IRENA UROSEVIC"), "white")
    built[718] = replace_strip(718, [("THE END", "blue")], font, inset=3)

    # The prompt/question sprite occurs only once in the mapping above; keep its
    # explicit assignment last to make the intended fixed size obvious.
    records = bytearray(b"MBUIFN1\0")
    records.extend(struct.pack("<H", len(built)))
    for resource_id, image in sorted(built.items()):
        if image.width > 4096 or image.height > 4096:
            raise ValueError(f"Unexpected bitmap dimensions for resource {resource_id}")
        records.extend(struct.pack("<HHHI", resource_id, image.width,
                                   image.height, image.width * image.height * 4))
        records.extend(image.tobytes())
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(records)

    header = output.with_name("ui_font_art.hpp")
    header.write_text(
        "#pragma once\n#include <cstdint>\nnamespace magebros::vulkan {\n"
        "inline constexpr std::uint16_t kUiFontAtlasId=800;\n"
        "} // namespace magebros::vulkan\n",
        encoding="utf-8",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path, help="Path to the supplied Anton.ttf")
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parent / "ui_font_text.rgba")
    args = parser.parse_args()
    build(args.font, args.output)
