#include "ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__unix__) && !defined(__APPLE__)
#include <dlfcn.h>
#endif

void ui_check(bool ok, const char *what)
{
    if (ok)
        return;
    const uint8_t *error;
    size_t len = mitsuami_last_error(&error);
    fprintf(stderr, "showcase: %s: %.*s\n", what, (int)len, (const char *)error);
    abort();
}

uint32_t ui_node(uint32_t id, const char *what)
{
    ui_check(id != 0, what);
    return id;
}

uint32_t ui_create(uint32_t kind)
{
    return ui_node(mitsuami_create(kind), "create");
}

uint32_t ui_column(unsigned gap)
{
    uint32_t id = ui_create(MITSUAMI_KIND_CONTAINER);
    ui_check(mitsuami_set_gap(id, mitsuami_spacing(gap)), "gap");
    return id;
}

uint32_t ui_row(unsigned gap)
{
    uint32_t id = ui_column(gap);
    ui_check(mitsuami_set_direction(id, true), "direction");
    ui_check(mitsuami_set_align_items(id, 3), "align");
    return id;
}

static uint32_t grid(const MitsuamiTrack *tracks, size_t count, unsigned column_gap, unsigned row_gap)
{
    uint32_t id = ui_create(MITSUAMI_KIND_CONTAINER);
    ui_check(mitsuami_set_grid_columns(id, tracks, count), "grid columns");
    ui_check(mitsuami_set_gaps(id, mitsuami_spacing(row_gap), mitsuami_spacing(column_gap)), "gaps");
    ui_check(mitsuami_set_align_items(id, 3), "align");
    return id;
}

uint32_t ui_grid(size_t count, unsigned column_gap, unsigned row_gap)
{
    MitsuamiTrack tracks[16];
    if (count > UI_LEN(tracks))
        count = UI_LEN(tracks);
    for (size_t i = 0; i < count; i++)
        tracks[i] = mitsuami_track(mitsuami_max_content());
    return grid(tracks, count, column_gap, row_gap);
}

uint32_t ui_form(void)
{
    MitsuamiTrack tracks[] = {mitsuami_track(mitsuami_max_content()), mitsuami_track(mitsuami_fr(1))};
    return grid(tracks, 2, SP_MD, SP_SM);
}

void ui_add(uint32_t parent, ...)
{
    va_list args;
    va_start(args, parent);
    for (uint32_t child = va_arg(args, uint32_t); child != 0; child = va_arg(args, uint32_t))
        ui_check(mitsuami_append_child(parent, child), "append");
    va_end(args);
}

void ui_padding(uint32_t id, unsigned token)
{
    MitsuamiLength p = mitsuami_spacing(token);
    ui_check(mitsuami_set_padding(id, p, p, p, p), "padding");
}

void ui_set_text(uint32_t id, uint32_t prop, const char *text)
{
    ui_check(mitsuami_set_text_c(id, prop, text), "text");
}

void ui_set_bool(uint32_t id, uint32_t prop, bool value)
{
    ui_check(mitsuami_set_bool(id, prop, value), "bool");
}

void ui_set_enum(uint32_t id, uint32_t prop, uint32_t value)
{
    ui_check(mitsuami_set_enum(id, prop, value), "enum");
}

void ui_set_number(uint32_t id, uint32_t prop, double value)
{
    ui_check(mitsuami_set_number(id, prop, value), "number");
}

void ui_set_index(uint32_t id, ptrdiff_t index)
{
    ui_check(mitsuami_set_index(id, MITSUAMI_INDEX_PROP_SELECTED_INDEX, index), "index");
}

void ui_set_strings(uint32_t id, uint32_t prop, const char *const *values, size_t count)
{
    MitsuamiStr strs[32];
    if (count > UI_LEN(strs))
        count = UI_LEN(strs);
    for (size_t i = 0; i < count; i++)
        strs[i] = mitsuami_str(values[i]);
    ui_check(mitsuami_set_strings(id, prop, strs, count), "strings");
}

void ui_on(uint32_t id, ui_handler handler, void *user)
{
    ui_check(mitsuami_on_event(id, handler, user), "on_event");
}

uint32_t ui_text(const char *text)
{
    uint32_t id = ui_create(MITSUAMI_KIND_TEXT);
    ui_set_text(id, MITSUAMI_TEXT_PROP_TEXT, text);
    return id;
}

uint32_t ui_styled(const char *text, uint32_t style)
{
    uint32_t id = ui_text(text);
    ui_set_enum(id, MITSUAMI_ENUM_PROP_TEXT_STYLE, style);
    return id;
}

uint32_t ui_heading(const char *text)
{
    return ui_styled(text, 2);
}

uint32_t ui_caption(const char *text)
{
    return ui_styled(text, 5);
}

uint32_t ui_labelled(uint32_t kind, const char *label)
{
    uint32_t id = ui_create(kind);
    ui_set_text(id, MITSUAMI_TEXT_PROP_LABEL, label);
    return id;
}

uint32_t ui_button(const char *label, ui_handler click, void *user)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_BUTTON, label);
    if (click)
        ui_on(id, click, user);
    return id;
}

uint32_t ui_select(const char *label, const char *const *options, size_t count, size_t chosen)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SELECT, label);
    ui_set_strings(id, MITSUAMI_STRINGS_PROP_OPTIONS, options, count);
    ui_set_index(id, (ptrdiff_t)chosen);
    return id;
}

MitsuamiMenuEntry ui_item_with(uint32_t id, const char *title, bool enabled, uint32_t check)
{
    MitsuamiMenuEntry entry;
    memset(&entry, 0, sizeof entry);
    entry.kind = 0;
    entry.id = id;
    entry.title = mitsuami_str(title);
    entry.enabled = enabled;
    entry.check = check;
    return entry;
}

MitsuamiMenuEntry ui_item(uint32_t id, const char *title)
{
    return ui_item_with(id, title, true, 0);
}

MitsuamiMenuEntry ui_separator(void)
{
    MitsuamiMenuEntry entry = ui_item(0, "");
    entry.kind = 1;
    return entry;
}

MitsuamiMenuEntry ui_submenu(const char *title)
{
    MitsuamiMenuEntry entry = ui_item(0, title);
    entry.kind = 2;
    return entry;
}

MitsuamiMenuEntry ui_submenu_end(void)
{
    MitsuamiMenuEntry entry = ui_item(0, "");
    entry.kind = 3;
    return entry;
}

void ui_set_menu(uint32_t id, const MitsuamiMenuEntry *entries, size_t count)
{
    ui_check(mitsuami_set_menu(id, entries, count), "menu");
}

static uint32_t list_build_row(void *user, uint32_t list, const uint8_t *key, size_t len)
{
    const UiList *spec = user;
    char buf[256];
    size_t n = len < sizeof buf - 1 ? len : sizeof buf - 1;
    memcpy(buf, key, n);
    buf[n] = '\0';
    return spec->build_row ? spec->build_row(spec->user, list, buf) : 0;
}

static void list_release_row(void *user, uint32_t list, uint32_t row)
{
    (void)user;
    (void)list;
    (void)row;
}

static void list_selection_changed(void *user, uint32_t list)
{
    const UiList *spec = user;
    if (spec->selection_changed)
        spec->selection_changed(spec->user, list);
}

static void list_activated(void *user, uint32_t list, const uint8_t *key, size_t len)
{
    const UiList *spec = user;
    char buf[256];
    size_t n = len < sizeof buf - 1 ? len : sizeof buf - 1;
    memcpy(buf, key, n);
    buf[n] = '\0';
    if (spec->activated)
        spec->activated(spec->user, list, buf);
}

static void list_moved(void *user, uint32_t list, const MitsuamiStr *keys, size_t count, uint32_t to,
                       const uint8_t *to_key, size_t to_len)
{
    (void)user;
    (void)list;
    (void)keys;
    (void)count;
    (void)to;
    (void)to_key;
    (void)to_len;
}

/* The keys as C strings, for the page's `moved`. */
static void moving_list_moved(void *user, uint32_t list, const MitsuamiStr *keys, size_t count, uint32_t to,
                              const uint8_t *to_key, size_t to_len)
{
    const UiMovingList *spec = user;
    static char buf[64][256];
    const char *names[64];
    if (count > 64)
        count = 64;
    for (size_t i = 0; i < count; i++) {
        snprintf(buf[i], sizeof buf[i], "%.*s", (int)keys[i].len, (const char *)keys[i].ptr);
        names[i] = buf[i];
    }
    char target[256];
    snprintf(target, sizeof target, "%.*s", (int)to_len, (const char *)to_key);
    if (spec->moved)
        spec->moved(spec->list.user, list, names, count, to, target);
}

uint32_t ui_list(const UiList *spec)
{
    MitsuamiListCallbacks callbacks;
    memset(&callbacks, 0, sizeof callbacks);
    callbacks.build_row = list_build_row;
    callbacks.release_row = list_release_row;
    callbacks.selection_changed = list_selection_changed;
    callbacks.activated = list_activated;
    callbacks.moved = list_moved;
    callbacks.user = (void *)spec;
    return ui_node(mitsuami_create_list(callbacks), "list");
}

uint32_t ui_moving_list(const UiMovingList *spec)
{
    MitsuamiListCallbacks callbacks;
    memset(&callbacks, 0, sizeof callbacks);
    callbacks.build_row = list_build_row;
    callbacks.release_row = list_release_row;
    callbacks.selection_changed = list_selection_changed;
    callbacks.activated = list_activated;
    callbacks.moved = moving_list_moved;
    callbacks.moves = spec->moves;
    callbacks.still = 1;
    /* The list's own callbacks read the UiList it starts with. */
    callbacks.user = (void *)spec;
    return ui_node(mitsuami_create_list(callbacks), "list");
}

void ui_list_set_keys(uint32_t list, const char *const *keys, size_t count)
{
    MitsuamiStr strs[256];
    if (count > UI_LEN(strs))
        count = UI_LEN(strs);
    for (size_t i = 0; i < count; i++)
        strs[i] = mitsuami_str(keys[i]);
    ui_check(mitsuami_list_set_keys(list, strs, count), "list keys");
}

size_t ui_list_selected(uint32_t list, char *buf, size_t size, const char **out, size_t max)
{
    size_t count = mitsuami_list_selected_count(list), n = 0, used = 0;
    for (size_t i = 0; i < count && n < max; i++) {
        const uint8_t *key;
        size_t len = mitsuami_list_selected_key(list, i, &key);
        if (used + len + 1 > size)
            break;
        memcpy(buf + used, key, len);
        buf[used + len] = '\0';
        out[n++] = buf + used;
        used += len + 1;
    }
    return n;
}

size_t ui_split(char *text, const char **out, size_t max)
{
    size_t n = 0;
    for (char *part = text; part && n < max;) {
        char *comma = strchr(part, ',');
        if (comma)
            *comma = '\0';
        while (*part == ' ')
            part++;
        char *end = part + strlen(part);
        while (end > part && end[-1] == ' ')
            *--end = '\0';
        if (*part)
            out[n++] = part;
        part = comma ? comma + 1 : NULL;
    }
    return n;
}

const char *ui_event_text(const MitsuamiEvent *event, char *buf, size_t size)
{
    size_t n = event->text_len < size - 1 ? event->text_len : size - 1;
    if (n)
        memcpy(buf, event->text, n);
    buf[n] = '\0';
    return buf;
}

uint32_t ui_page(void)
{
    uint32_t id = ui_column(SP_XL);
    ui_padding(id, SP_XL);
    return id;
}

uint32_t ui_section(const char *title)
{
    uint32_t id = ui_column(SP_MD);
    ui_add(id, ui_heading(title), 0);
    return id;
}

/* GTK's function `name`, or NULL without GTK. */
void *ui_gtk_function(const char *name)
{
#if defined(__unix__) && !defined(__APPLE__)
    static void *process;
    if (!process)
        process = dlopen(NULL, RTLD_LAZY);
    return process ? dlsym(process, name) : NULL;
#else
    (void)name;
    return NULL;
#endif
}

static void add_class(void *user, void *widget)
{
    void (*add)(void *, const char *);
    *(void **)&add = ui_gtk_function("gtk_widget_add_css_class");
    if (add)
        add(widget, user);
}

bool ui_gtk_add_class(uint32_t id, const char *css_class)
{
    if (!ui_gtk_function("gtk_widget_add_css_class"))
        return false;
    ui_check(mitsuami_set_native_tweak(id, add_class, (void *)css_class), "native tweak");
    return true;
}

/* The setters pages use: a page made again finds its own. */
static struct setter {
    void (*set)(void *, int);
    int value;
} setters[16];

static void set_enum(void *user, void *widget)
{
    const struct setter *setter = user;
    setter->set(widget, setter->value);
}

bool ui_gtk_set_int(uint32_t id, const char *function, int value)
{
    void (*set)(void *, int);
    *(void **)&set = ui_gtk_function(function);
    if (!set)
        return false;
    size_t i = 0;
    while (i < UI_LEN(setters) && setters[i].set && !(setters[i].set == set && setters[i].value == value))
        i++;
    if (i == UI_LEN(setters)) {
        fprintf(stderr, "showcase: more than %zu GTK setters\n", UI_LEN(setters));
        abort();
    }
    setters[i].set = set;
    setters[i].value = value;
    ui_check(mitsuami_set_native_tweak(id, set_enum, &setters[i]), "native tweak");
    return true;
}
