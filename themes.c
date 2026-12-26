#include "themes.h"
#include <string.h>

const Theme THEMES[] = {
    {
        /* Native terminal colors, ZERO background override — blends cleanly
         * into any dark, light, or transparent terminal. */
        .name = "terminal",
        .fg = "\x1b[1;32m",
        .dim = "\x1b[0;39m",
        .accent = "\x1b[1;33m",
        .accent_alt = "\x1b[1;36m",
        .err = "\x1b[1;4;31m",
        .ok = "\x1b[1;32m",
        .bg = ""
    },
    {
        /* Monkeytype Serika palette — transparent bg so it matches your terminal */
        .name = "serika",
        .fg = "\x1b[1;38;2;209;208;197m",
        .dim = "\x1b[0;38;2;140;142;146m",
        .accent = "\x1b[1;38;2;226;183;20m",
        .accent_alt = "\x1b[0;38;2;226;183;20m",
        .err = "\x1b[1;4;38;2;202;71;84m",
        .ok = "\x1b[1;38;2;226;183;20m",
        .bg = ""
    },
    {
        .name = "tokyo-night",
        .fg = "\x1b[1;38;2;158;206;106m",
        .dim = "\x1b[0;38;2;169;177;214m",
        .accent = "\x1b[1;38;2;122;162;247m",
        .accent_alt = "\x1b[1;38;2;224;175;104m",
        .err = "\x1b[1;4;38;2;247;118;142m",
        .ok = "\x1b[1;38;2;158;206;106m",
        .bg = ""
    },
    {
        .name = "catppuccin",
        .fg = "\x1b[1;38;2;166;227;161m",
        .dim = "\x1b[0;38;2;186;194;222m",
        .accent = "\x1b[1;38;2;137;180;250m",
        .accent_alt = "\x1b[1;38;2;249;226;175m",
        .err = "\x1b[1;4;38;2;243;139;168m",
        .ok = "\x1b[1;38;2;166;227;161m",
        .bg = ""
    },
    {
        .name = "gruvbox",
        .fg = "\x1b[1;38;2;184;187;38m",
        .dim = "\x1b[0;38;2;213;196;161m",
        .accent = "\x1b[1;38;2;250;189;47m",
        .accent_alt = "\x1b[1;38;2;254;128;25m",
        .err = "\x1b[1;4;38;2;251;73;52m",
        .ok = "\x1b[1;38;2;184;187;38m",
        .bg = ""
    },
    {
        .name = "rose-pine",
        .fg = "\x1b[1;38;2;156;207;216m",
        .dim = "\x1b[0;38;2;196;194;224m",
        .accent = "\x1b[1;38;2;235;188;186m",
        .accent_alt = "\x1b[1;38;2;246;193;119m",
        .err = "\x1b[1;4;38;2;235;111;146m",
        .ok = "\x1b[1;38;2;156;207;216m",
        .bg = ""
    },
    {
        .name = "monochrome",
        .fg = "\x1b[1;39m",
        .dim = "\x1b[0;2;39m",
        .accent = "\x1b[1;39m",
        .accent_alt = "\x1b[1;4;39m",
        .err = "\x1b[1;4;7m",
        .ok = "\x1b[1;39m",
        .bg = ""
    }
};

const size_t THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);

size_t theme_index(const char *name) {
    if (!name) return 0;
    for (size_t i = 0; i < THEME_COUNT; i++) {
        if (strcmp(THEMES[i].name, name) == 0) return i;
    }
    return 0;
}
