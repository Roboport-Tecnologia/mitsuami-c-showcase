/* Small helpers over mitsuami's C ABI, so the pages read as the Rust
   examples do. Nothing here is part of the ABI: each helper makes a node
   and sets props on it with the ABI's own calls. */
#ifndef SHOWCASE_UI_H
#define SHOWCASE_UI_H

#include <stddef.h>
#include <stdint.h>

#include <mitsuami/mitsuami.h>

/* The platform's spacing tokens, as `mitsuami_spacing` takes them. */
enum { SP_NONE, SP_XS, SP_SM, SP_MD, SP_LG, SP_XL, SP_INDENT };

/* An icon's name on this platform: an SF Symbol, a symbolic theme icon
   (GTK's; libmitsuami built for KDE uses the same Linux names), a Segoe
   Fluent Icons glyph. */
#if defined(__APPLE__)
#define UI_ICON(macos, linux, windows) (macos)
#elif defined(_WIN32)
#define UI_ICON(macos, linux, windows) (windows)
#else
#define UI_ICON(macos, linux, windows) (linux)
#endif

typedef void (*ui_handler)(void *user, uint32_t node, const MitsuamiEvent *event);

/* Stops with the ABI's last error when a call fails: a page that can't
   be built is a bug in the page. */
void ui_check(bool ok, const char *what);
uint32_t ui_node(uint32_t id, const char *what);

uint32_t ui_create(uint32_t kind);
uint32_t ui_column(unsigned gap);
uint32_t ui_row(unsigned gap);
/* A grid with `count` columns, each as wide as its widest cell. */
uint32_t ui_grid(size_t count, unsigned column_gap, unsigned row_gap);
/* A form: labels as wide as the widest, then what they label, sharing the
   rest (`[max-content, 1fr]`, the Rust pages' playgrounds). */
uint32_t ui_form(void);
/* Appends children, up to a 0. */
void ui_add(uint32_t parent, ...);
void ui_padding(uint32_t id, unsigned token);

uint32_t ui_text(const char *text);
uint32_t ui_styled(const char *text, uint32_t style);
uint32_t ui_heading(const char *text);
uint32_t ui_caption(const char *text);
uint32_t ui_button(const char *label, ui_handler click, void *user);
uint32_t ui_labelled(uint32_t kind, const char *label);
uint32_t ui_select(const char *label, const char *const *options, size_t count, size_t chosen);

void ui_set_text(uint32_t id, uint32_t prop, const char *text);
void ui_set_bool(uint32_t id, uint32_t prop, bool value);
void ui_set_enum(uint32_t id, uint32_t prop, uint32_t value);
void ui_set_number(uint32_t id, uint32_t prop, double value);
void ui_set_index(uint32_t id, ptrdiff_t index);
void ui_set_strings(uint32_t id, uint32_t prop, const char *const *values, size_t count);
void ui_on(uint32_t id, ui_handler handler, void *user);

/* Splits comma-separated text into trimmed, non-empty options, in place:
   up to `max` of them into `out`. Returns how many. */
size_t ui_split(char *text, const char **out, size_t max);

/* An event's text, NUL-terminated in `buf`. */
const char *ui_event_text(const MitsuamiEvent *event, char *buf, size_t size);

/* The page's body: padded, its sections spaced as the Rust pages are. */
uint32_t ui_page(void);
/* A section of a page: a heading over its content. */
uint32_t ui_section(const char *title);

#define UI_LEN(a) (sizeof(a) / sizeof((a)[0]))

#endif
