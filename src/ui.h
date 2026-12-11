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

/* Menu entries, as mitsuami_set_menu and mitsuami_set_context_menu take
   them: an item (its id is what choosing it reports), a separator, and a
   submenu's start and end. `check` is none, a check box's off or on, a
   radio item's off or on: 0 to 4. */
MitsuamiMenuEntry ui_item(uint32_t id, const char *title);
MitsuamiMenuEntry ui_item_with(uint32_t id, const char *title, bool enabled, uint32_t check);
MitsuamiMenuEntry ui_separator(void);
MitsuamiMenuEntry ui_submenu(const char *title);
MitsuamiMenuEntry ui_submenu_end(void);
void ui_set_menu(uint32_t id, const MitsuamiMenuEntry *entries, size_t count);

/* Platform settings past mitsuami's props, through
   mitsuami_set_native_tweak, for the pages' "A platform option". On GTK
   they call GTK's own functions, found in the process: the showcase
   doesn't build against GTK. Elsewhere, and with the Qt build, they do
   nothing. True if GTK is there. */
bool ui_gtk_add_class(uint32_t id, const char *css_class);
/* GTK's function `name`, or NULL without GTK: for a page's own tweak. */
void *ui_gtk_function(const char *name);
/* Calls GTK's `function(widget, value)`, a setter taking an int, an enum
   or a gboolean. */
bool ui_gtk_set_int(uint32_t id, const char *function, int value);

/* A list: the platform's own list control, which asks for a row's node
   by its key as it shows the row. Keys are strings, unique in the list,
   NUL-terminated here. The spec must outlive the list: pages keep it in a
   static. Unused callbacks may be NULL. */
typedef struct {
    uint32_t (*build_row)(void *user, uint32_t list, const char *key);
    void (*selection_changed)(void *user, uint32_t list);
    void (*activated)(void *user, uint32_t list, const char *key);
    void *user;
} UiList;

uint32_t ui_list(const UiList *spec);

/* A list whose rows the user drags to move: `moves` is where they can be
   dropped (1 onto rows, 2 between rows, both or-ed), and `moved` gets the
   rows' keys and where: `to` 0 onto `to_key`, 1 before it, 2 at the end.
   The list shows nothing moved until the app sets its keys again. Rows
   don't animate in where the platform would (WinUI), so a moved row just
   takes its place. */
typedef struct {
    UiList list;
    uint32_t moves;
    void (*moved)(void *user, uint32_t list, const char *const *keys, size_t count, uint32_t to, const char *to_key);
} UiMovingList;

uint32_t ui_moving_list(const UiMovingList *spec);
void ui_list_set_keys(uint32_t list, const char *const *keys, size_t count);
/* The selected keys, NUL-terminated copies in `buf`, pointed to by `out`;
   returns how many. */
size_t ui_list_selected(uint32_t list, char *buf, size_t size, const char **out, size_t max);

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
