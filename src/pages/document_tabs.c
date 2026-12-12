/* Document tabs, as mitsuami's examples/document_tabs.rs: a notepad with
   a tab for each open note, and one text area that shows the chosen note.
   The tabs have no pages.
   - Pick a tab: the area shows its note, which keeps what was typed.
   - Close a tab: a note with changes asks first, by marking its tab, and
     goes on the second close.
   - Drag a tab to another place: the notes' order follows.
   - The new-tab button opens an empty note, and chooses it.
   - "Tabs" picks where they show.
   Left out: WinUI's "chosen tab in the content's colour", a tweak on
   Windows only, which would take COM calls this port doesn't make. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define MAX_NOTES 32

typedef struct {
    unsigned id;
    char name[64];
    char text[4096];
    /* Changed since it was opened; asked to close once with changes. */
    bool edited, asked;
} Note;

static struct {
    Note notes[MAX_NOTES];
    size_t count;
    size_t current;
    unsigned next;
    char titles[MAX_NOTES][128];
    uint32_t tabs, area, empty;
} pad;

static void add_note(unsigned id, const char *name, const char *text)
{
    Note *note = &pad.notes[pad.count++];
    memset(note, 0, sizeof *note);
    note->id = id;
    snprintf(note->name, sizeof note->name, "%s", name);
    snprintf(note->text, sizeof note->text, "%s", text);
}

/* Its tab's title: marked while it has changes, as editors mark them. */
static void show(void)
{
    const char *titles[MAX_NOTES];
    for (size_t i = 0; i < pad.count; i++) {
        const Note *note = &pad.notes[i];
        if (note->asked)
            snprintf(pad.titles[i], sizeof pad.titles[i], "%s (close again to discard)", note->name);
        else if (note->edited)
            snprintf(pad.titles[i], sizeof pad.titles[i], "\xE2\x80\xA2 %s", note->name);
        else
            snprintf(pad.titles[i], sizeof pad.titles[i], "%s", note->name);
        titles[i] = pad.titles[i];
    }
    ui_set_strings(pad.tabs, MITSUAMI_STRINGS_PROP_TAB_TITLES, titles, pad.count);
    if (pad.current >= pad.count && pad.count)
        pad.current = pad.count - 1;
    ui_set_index(pad.tabs, pad.count ? (ptrdiff_t)pad.current : -1);
    ui_check(mitsuami_set_hidden(pad.area, pad.count == 0), "hidden");
    ui_check(mitsuami_set_hidden(pad.empty, pad.count != 0), "hidden");
    if (pad.count)
        ui_set_text(pad.area, MITSUAMI_TEXT_PROP_VALUE, pad.notes[pad.current].text);
}

static void tabs_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    size_t index = (size_t)event->index;
    switch (event->kind) {
    case MITSUAMI_EVENT_KIND_CHANGED:
        pad.current = index;
        break;
    case MITSUAMI_EVENT_KIND_TAB_CLOSE_REQUESTED: {
        if (index >= pad.count)
            return;
        Note *note = &pad.notes[index];
        if (note->edited && !note->asked) {
            note->asked = true;
        } else {
            memmove(note, note + 1, (pad.count - index - 1) * sizeof(Note));
            pad.count--;
            if (pad.current > index)
                pad.current--;
        }
        break;
    }
    case MITSUAMI_EVENT_KIND_TAB_MOVED: {
        size_t to = (size_t)event->to;
        if (index >= pad.count || to >= pad.count)
            return;
        unsigned current = pad.notes[pad.current].id;
        Note moved = pad.notes[index];
        memmove(&pad.notes[index], &pad.notes[index + 1], (pad.count - index - 1) * sizeof(Note));
        memmove(&pad.notes[to + 1], &pad.notes[to], (pad.count - 1 - to) * sizeof(Note));
        pad.notes[to] = moved;
        for (size_t i = 0; i < pad.count; i++)
            if (pad.notes[i].id == current)
                pad.current = i;
        break;
    }
    case MITSUAMI_EVENT_KIND_NEW_TAB_REQUESTED: {
        if (pad.count == MAX_NOTES)
            return;
        char name[32];
        snprintf(name, sizeof name, "Untitled %u", pad.next - 3);
        add_note(pad.next++, name, "");
        pad.current = pad.count - 1;
        break;
    }
    default:
        return;
    }
    show();
}

static void typed(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED || pad.current >= pad.count)
        return;
    char text[4096];
    ui_event_text(event, text, sizeof text);
    Note *note = &pad.notes[pad.current];
    if (strcmp(note->text, text) == 0)
        return;
    snprintf(note->text, sizeof note->text, "%s", text);
    bool was = note->edited && !note->asked;
    note->edited = true;
    note->asked = false;
    if (!was)
        show();
}

static void style_changed(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
        ui_set_enum(pad.tabs, MITSUAMI_ENUM_PROP_DOCUMENT_TABS_STYLE, (uint32_t)event->index);
}

uint32_t page_document_tabs(void)
{
    static const char *const styles[] = {"The platform's place", "A strip", "The window's", "The title's row"};
    pad.count = 0;
    add_note(1, "Groceries", "Milk\nEggs\nBread\n");
    add_note(2, "Ideas", "A notepad with tabs.\n");
    add_note(3, "Todo", "Write the docs.\n");
    pad.current = 0;
    pad.next = 4;

    pad.tabs = ui_create(MITSUAMI_KIND_DOCUMENT_TABS);
    ui_set_bool(pad.tabs, MITSUAMI_BOOL_PROP_TABS_CLOSABLE, true);
    ui_set_bool(pad.tabs, MITSUAMI_BOOL_PROP_TABS_REORDERABLE, true);
    ui_set_bool(pad.tabs, MITSUAMI_BOOL_PROP_NEW_TAB_BUTTON, true);
    ui_on(pad.tabs, tabs_event, NULL);

    pad.area = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(pad.area, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Note");
    ui_check(mitsuami_set_grow(pad.area, 1), "grow");
    ui_on(pad.area, typed, NULL);
    pad.empty = ui_text("No notes open: the new-tab button opens one.");
    show();

    uint32_t row = ui_row(SP_MD);
    uint32_t style = ui_select("Tabs", styles, UI_LEN(styles), 0);
    ui_on(style, style_changed, NULL);
    ui_add(row, ui_text("Tabs"), style, 0);

    /* No gap after the tabs: where they're the window's, they take no room
       here. */
    uint32_t body = ui_column(SP_MD);
    ui_check(mitsuami_set_grow(body, 1), "grow");
    ui_add(body, pad.area, pad.empty, row, 0);
    uint32_t page = ui_column(SP_NONE);
    ui_check(mitsuami_set_min_size(page, mitsuami_auto(), mitsuami_px(600)), "min size");
    ui_add(page, pad.tabs, body, 0);
    return page;
}
