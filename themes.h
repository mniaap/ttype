#ifndef TTYPE_THEMES_H
#define TTYPE_THEMES_H

#include <stddef.h>

typedef struct {
    const char *name;
    const char *fg;          /* primary / correctly typed text */
    const char *dim;         /* upcoming text & subtle chrome */
    const char *accent;      /* active pill, highlights */
    const char *accent_alt;  /* secondary accent / weak keys */
    const char *err;         /* mistyped / extra character */
    const char *ok;          /* PB badge / high accuracy */
    const char *bg;          /* background (empty for ANSI 16) */
} Theme;

extern const Theme THEMES[];
extern const size_t THEME_COUNT;

size_t theme_index(const char *name);

#endif
