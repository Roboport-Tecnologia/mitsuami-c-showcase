/* Keys on lists and containers, as mitsuami's examples/keys.rs: a
   folder's files in a list. Focus the list and press the keys the
   platform's file manager uses:
   - Move to Trash, on the list: ⌘⌫ on macOS, Delete elsewhere;
   - Quick Look on Space, on macOS only;
   - Rename with F2 and Refresh with F5, off macOS, on the column around
     the list: the list doesn't use them, so they go up to it.
   The focused control's own keys stay its own. Nothing shows keys taken
   this way, so each command has a button too. */

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static const char *const start[] = {"Notes.txt", "Photo.png", "Report.pdf", "Todo.md", "Budget.numbers"};

static struct {
    const char *files[UI_LEN(start)];
    size_t count;
    char filter[128];
    char log[512];
    uint32_t list, log_text, buttons[3];
} keys;

static bool matches(const char *name)
{
    size_t n = strlen(keys.filter), h = strlen(name);
    for (size_t at = 0; at + n <= h; at++) {
        size_t i = 0;
        while (i < n && tolower((unsigned char)name[at + i]) == tolower((unsigned char)keys.filter[i]))
            i++;
        if (i == n)
            return true;
    }
    return false;
}

/* The selected names, joined, into `out`; how many. */
static size_t selected(char *out, size_t size)
{
    char buf[512];
    const char *names[UI_LEN(start)];
    size_t n = ui_list_selected(keys.list, buf, sizeof buf, names, UI_LEN(start));
    out[0] = '\0';
    for (size_t i = 0; i < n; i++) {
        if (i)
            strncat(out, ", ", size - strlen(out) - 1);
        strncat(out, names[i], size - strlen(out) - 1);
    }
    return n;
}

static void show(void)
{
    const char *shown[UI_LEN(start)];
    size_t n = 0;
    for (size_t i = 0; i < keys.count; i++)
        if (matches(keys.files[i]))
            shown[n++] = keys.files[i];
    ui_list_set_keys(keys.list, shown, n);
    char names[256];
    bool some = selected(names, sizeof names) > 0;
    for (size_t i = 0; i < 3; i++)
        ui_set_bool(keys.buttons[i], MITSUAMI_BOOL_PROP_ENABLED, some);
    ui_set_text(keys.log_text, MITSUAMI_TEXT_PROP_TEXT, keys.log);
}

enum { TRASH, PREVIEW, RENAME, REFRESH };

static void command(uintptr_t which)
{
    char names[256];
    size_t n = selected(names, sizeof names);
    if (which == TRASH && n) {
        char buf[512];
        const char *gone[UI_LEN(start)];
        size_t count = ui_list_selected(keys.list, buf, sizeof buf, gone, UI_LEN(start)), kept = 0;
        for (size_t i = 0; i < keys.count; i++) {
            bool doomed = false;
            for (size_t j = 0; j < count; j++)
                doomed |= strcmp(gone[j], keys.files[i]) == 0;
            if (!doomed)
                keys.files[kept++] = keys.files[i];
        }
        keys.count = kept;
        ui_check(mitsuami_list_set_selected(keys.list, NULL, 0), "selection");
        snprintf(keys.log, sizeof keys.log, "Moved %s to the Trash.", names);
    } else if (which == PREVIEW) {
        snprintf(keys.log, sizeof keys.log, "Quick Look: %s.", names);
    } else if (which == RENAME) {
        snprintf(keys.log, sizeof keys.log, "Rename %s.", names);
    } else if (which == REFRESH) {
        keys.count = UI_LEN(start);
        memcpy(keys.files, start, sizeof start);
        snprintf(keys.log, sizeof keys.log, "Refreshed.");
    }
    show();
}

/* The keys a node takes report their place in its list. */
static void key_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    const uintptr_t *commands = user;
    if (event->kind == MITSUAMI_EVENT_KIND_KEY)
        command(commands[event->index]);
}

static void button_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
        command((uintptr_t)user);
}

static void filter_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    ui_event_text(event, keys.filter, sizeof keys.filter);
    show();
}

static void selection_changed(void *user, uint32_t list)
{
    (void)user;
    (void)list;
    show();
}

static uint32_t file_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    uint32_t row = ui_row(SP_NONE);
    MitsuamiLength x = mitsuami_spacing(SP_MD), y = mitsuami_spacing(SP_XS);
    ui_check(mitsuami_set_padding(row, y, x, y, x), "padding");
    ui_add(row, ui_text(key), 0);
    return row;
}

static const UiList list_spec = {file_row, selection_changed, NULL, NULL};

static MitsuamiShortcut shortcut(uint32_t key, uint32_t ch, bool primary)
{
    MitsuamiShortcut s;
    memset(&s, 0, sizeof s);
    s.key = key;
    s.ch = ch;
    s.primary = primary;
    return s;
}

uint32_t page_keys(void)
{
    keys.count = UI_LEN(start);
    memcpy(keys.files, start, sizeof start);
    keys.filter[0] = '\0';
    snprintf(keys.log, sizeof keys.log, "Focus the list and press a key.");

    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    uint32_t filter = ui_create(MITSUAMI_KIND_SEARCH_INPUT);
    ui_set_text(filter, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Filter");
    ui_set_text(filter, MITSUAMI_TEXT_PROP_PLACEHOLDER, "Filter");
    ui_on(filter, filter_event, NULL);

    keys.list = ui_list(&list_spec);
    ui_set_enum(keys.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_text(keys.list, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Files");
    ui_check(mitsuami_set_size(keys.list, mitsuami_auto(), mitsuami_px(180)), "size");
    /* Finder's keys, and those Nautilus, Dolphin and File Explorer agree
       on: Finder renames with Return and has no Refresh. */
#if defined(__APPLE__)
    static const uintptr_t list_commands[] = {TRASH, PREVIEW};
    MitsuamiShortcut list_keys[] = {shortcut(4, 0, true), shortcut(0, ' ', false)};
#else
    static const uintptr_t list_commands[] = {TRASH};
    MitsuamiShortcut list_keys[] = {shortcut(5, 0, false)};
    static const uintptr_t page_commands[] = {RENAME, REFRESH};
    MitsuamiShortcut page_keys_list[] = {shortcut(14, 2, false), shortcut(14, 5, false)};
    ui_check(mitsuami_set_keys(page, page_keys_list, 2), "keys");
    ui_on(page, key_event, (void *)page_commands);
#endif
    ui_check(mitsuami_set_keys(keys.list, list_keys, UI_LEN(list_keys)), "keys");
    ui_on(keys.list, key_event, (void *)list_commands);

    uint32_t buttons = ui_row(SP_SM);
    keys.buttons[0] = ui_button("Move to Trash", button_event, (void *)TRASH);
    keys.buttons[1] = ui_button("Quick Look", button_event, (void *)PREVIEW);
    keys.buttons[2] = ui_button("Rename", button_event, (void *)RENAME);
    ui_add(buttons, keys.buttons[0], keys.buttons[1], keys.buttons[2],
           ui_button("Refresh", button_event, (void *)REFRESH), 0);
    keys.log_text = ui_text("");
    ui_set_text(keys.log_text, MITSUAMI_TEXT_PROP_TEST_ID, "log");
    show();
    ui_add(page, filter, keys.list, buttons, keys.log_text, 0);
    return page;
}
