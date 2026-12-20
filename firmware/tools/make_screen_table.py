#!/usr/bin/env python3
"""Writes main/screen_table.c, the commands that the panel wants before it shows a picture.

    python3 tools/make_screen_table.py           writes the file
    python3 tools/make_screen_table.py --check   only compares, also the timing in the board file

They come from Waveshare's own driver, an unchanged copy of which is in
third_party/esp_lcd_jd9365/. That file has tables for several screens behind #if, and
lines that are commented out. One of those switches on the panel's self test, with test
colours instead of photos. So no text search here: the C compiler reads the original.
"""
import hashlib
import pathlib
import re
import subprocess
import sys
import tempfile

TOP = pathlib.Path(__file__).resolve().parent.parent
ORIGINAL = TOP / "third_party/esp_lcd_jd9365"
OUT = TOP / "main/screen_table.c"
# waveshare/esp_lcd_jd9365 2.0.0 from https://components.espressif.com
FILES = {
    "esp_lcd_jd9365.c": "ead8cae84483dcf271b499f95e90c15af280d0494e3368763bc2d57489c5d297",
    "include/esp_lcd_jd9365.h": "08625c80cb23de36176d9319e205facd27657da14e4ffab1b71c0bb2b5bc0f79",
}
COMMANDS = 200
# Our names in the board file, and what they are called in the original.
TIMING = {
    "PF_LCD_DPI_CLOCK_MHZ": "dpi_clock_freq_mhz", "PF_LCD_NATIVE_WIDTH": "video_timing.h_size",
    "PF_LCD_NATIVE_HEIGHT": "video_timing.v_size", "PF_LCD_HSYNC_PULSE": "video_timing.hsync_pulse_width",
    "PF_LCD_HSYNC_BACK_PORCH": "video_timing.hsync_back_porch", "PF_LCD_HSYNC_FRONT_PORCH": "video_timing.hsync_front_porch",
    "PF_LCD_VSYNC_PULSE": "video_timing.vsync_pulse_width", "PF_LCD_VSYNC_BACK_PORCH": "video_timing.vsync_back_porch",
    "PF_LCD_VSYNC_FRONT_PORCH": "video_timing.vsync_front_porch",
}
HEAD = """/*
 * SPDX-FileCopyrightText: 2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* What the maker of the panel wants to hear before it shows a picture: register,
 * value, and how many milliseconds to wait afterwards.
 *
 * Made by tools/make_screen_table.py from esp_lcd_jd9365.c of
 * waveshare/esp_lcd_jd9365 2.0.0, the table for the 800 x 1280 panel of the
 * 10.1-DSI-TOUCH-A. Do not edit. The values are unchanged, only the way they are
 * written down is shorter. The original and its licence are in
 * ../third_party/esp_lcd_jd9365/.
 * https://components.espressif.com/components/waveshare/esp_lcd_jd9365 */
#include "screen_table.h"

const pf_panel_command pf_panel_start[] = {
"""


def run(program):
    """Compiles a small C program for this computer and gives what it prints, as rows of numbers."""
    with tempfile.TemporaryDirectory() as folder:
        source = pathlib.Path(folder) / "ask.c"
        source.write_text(program)
        subprocess.run(["cc", "-std=gnu11", "-Wall", "-Werror", "-I", str(TOP / "main"), "-I", str(TOP / "boards"), "-o", f"{folder}/ask", str(source)], check=True)
        text = subprocess.run([f"{folder}/ask"], check=True, capture_output=True, text=True).stdout
    return [tuple(map(int, line.split())) for line in text.splitlines()]


def original(name):
    data = (ORIGINAL / name).read_bytes()
    assert hashlib.sha256(data).hexdigest() == FILES[name], f"{name} is not the file of version 2.0.0"
    return data.decode()


def original_table():
    """No screen is chosen, so the compiler takes the #else branch, as in Waveshare's own build for this screen."""
    (table,) = re.findall(r"vendor_specific_init_default\[\] = (\{\n.*?\n\};)", original("esp_lcd_jd9365.c"), re.S)
    rows = run(f"""#include <stdio.h>
        #include <stdint.h>
        static const struct {{ int cmd; const void *data; size_t bytes; unsigned ms; }} t[] = {table}
        int main(void) {{
            for (size_t i = 0; i < sizeof t / sizeof *t; i++) printf("%d %d %d %u\\n", t[i].cmd, *(const uint8_t *)t[i].data, (int)t[i].bytes, t[i].ms);
        }}""")
    assert len(rows) == COMMANDS, f"{len(rows)} commands instead of {COMMANDS}"
    assert all(size == 1 and 0 <= reg < 256 and ms < 256 for reg, _, size, ms in rows)
    return [(reg, value, ms) for reg, value, _, ms in rows]


def our_table():
    return run("""#include <stdio.h>
        #include "screen_table.c"
        int main(void) { for (size_t i = 0; i < pf_panel_start_count; i++) printf("%d %d %d\\n", pf_panel_start[i].reg, pf_panel_start[i].value, pf_panel_start[i].wait_ms); }""")


def timing():
    """Pairs of our number and theirs."""
    (macro,) = re.findall(r"^#define JD9365_800_1280_PANEL_60HZ_DPI_CONFIG\(.*?[^\\]$", original("include/esp_lcd_jd9365.h"), re.S | re.M)
    lines = "".join(f'printf("%d %d\\n", {ours}, t.{theirs});' for ours, theirs in TIMING.items())
    return run(f"""#include <stdio.h>
        #include "board.h"
        #define MIPI_DSI_DPI_CLK_SRC_DEFAULT 0
        #define WAVESHARE_LCD_DPI_CONFIG_COLOR_FORMAT(x) .color = x
        #define WAVESHARE_LCD_DPI_CONFIG_DMA2D
        {macro}
        int main(void) {{
            struct {{ int dpi_clk_src, dpi_clock_freq_mhz, virtual_channel, color, num_fbs;
                     struct {{ int h_size, v_size, hsync_back_porch, hsync_pulse_width, hsync_front_porch, vsync_back_porch, vsync_pulse_width, vsync_front_porch; }} video_timing;
            }} t = JD9365_800_1280_PANEL_60HZ_DPI_CONFIG(0);
            {lines}
        }}""")


def main():
    table = original_table()
    if "--check" not in sys.argv:
        rows = [f"{{ 0x{reg:02X}, 0x{value:02X}, {ms} }}," for reg, value, ms in table]
        lines = ["    " + " ".join(rows[i : i + 5]) + "\n" for i in range(0, len(rows), 5)]
        OUT.write_text(HEAD + "".join(lines) + "};\n\nconst size_t pf_panel_start_count = sizeof pf_panel_start / sizeof *pf_panel_start;\n")
    ours = our_table()
    if ours != table:
        at = next((i for i, (a, b) in enumerate(zip(ours, table)) if a != b), min(len(ours), len(table)))
        sys.exit(f"main/screen_table.c is not Waveshare's table. {len(ours)} commands instead of {len(table)}, different from number {at + 1} on: {ours[at : at + 1]} instead of {table[at : at + 1]}")
    wrong = [name for name, (mine, theirs) in zip(TIMING, timing()) if mine != theirs]
    if wrong:
        sys.exit("The board file differs from Waveshare's timing: " + ", ".join(wrong))
    print(f"start-up table of the panel        ok ({len(table)} commands and {len(TIMING)} timing numbers, the same as Waveshare's)")


main()
