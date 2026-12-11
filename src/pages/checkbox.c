/* Checkbox, as mitsuami's examples/checkbox.rs:
   - unchecked, checked and mixed, then the same disabled;
   - a playground: its label, checked, mixed and enabled;
   - a box that checks the others, mixed while only some are.
   - a raw platform setting: GTK's selection-mode style class. */

#include "pages.h"
#include "ui.h"

static uint32_t checkbox(const char *label, bool checked, bool mixed, bool enabled)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_CHECKBOX, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_CHECKED, checked);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_MIXED, mixed);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_ENABLED, enabled);
    return id;
}

static uint32_t states(bool enabled)
{
    uint32_t row = ui_row(SP_LG);
    ui_add(row, checkbox("Unchecked", false, false, enabled), checkbox("Checked", true, false, enabled),
           checkbox("Mixed", false, true, enabled), 0);
    return row;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("States");
    ui_add(section, states(true), states(false), 0);
    return section;
}

static struct {
    uint32_t box, last, checked, mixed;
} play;

enum { LABEL, CHECKED, MIXED, ENABLED, BOX };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    char text[256];
    switch ((uintptr_t)user) {
    case LABEL:
        ui_set_text(play.box, MITSUAMI_TEXT_PROP_LABEL, ui_event_text(event, text, sizeof text));
        break;
    case CHECKED:
        ui_set_bool(play.box, MITSUAMI_BOOL_PROP_CHECKED, event->flag);
        break;
    case MIXED:
        ui_set_bool(play.box, MITSUAMI_BOOL_PROP_MIXED, event->flag);
        break;
    case ENABLED:
        ui_set_bool(play.box, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case BOX:
        /* A click leaves the mixed state wherever the platform lands. */
        ui_set_bool(play.box, MITSUAMI_BOOL_PROP_MIXED, false);
        ui_set_bool(play.checked, MITSUAMI_BOOL_PROP_CHECKED, event->flag);
        ui_set_bool(play.mixed, MITSUAMI_BOOL_PROP_CHECKED, false);
        ui_set_text(play.last, MITSUAMI_TEXT_PROP_TEXT,
                    event->flag ? "Last click checked it" : "Last click unchecked it");
        break;
    }
}

static uint32_t switch_for(const char *label, bool on, uintptr_t which)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SWITCH, label);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_CHECKED, on);
    ui_on(id, play_event, (void *)which);
    return id;
}

static uint32_t playground(void)
{
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    uint32_t label = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(label, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Label");
    ui_set_text(label, MITSUAMI_TEXT_PROP_VALUE, "Show hidden files");
    ui_on(label, play_event, (void *)LABEL);
    play.checked = switch_for("Checked", false, CHECKED);
    play.mixed = switch_for("Mixed", true, MIXED);
    ui_add(form, ui_text("Label"), label, ui_text("Checked"), play.checked, ui_text("Mixed"), play.mixed,
           ui_text("Enabled"), switch_for("Enabled", true, ENABLED), 0);

    play.box = checkbox("Show hidden files", false, true, true);
    ui_on(play.box, play_event, (void *)BOX);
    play.last = ui_caption("Not clicked yet");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, play.box, play.last, 0);
    ui_add(section, form, row, 0);
    return section;
}

static struct {
    bool on[3];
    uint32_t all, boxes[3];
} fruit;

static void show_fruit(void)
{
    bool all = fruit.on[0] && fruit.on[1] && fruit.on[2];
    bool any = fruit.on[0] || fruit.on[1] || fruit.on[2];
    ui_set_bool(fruit.all, MITSUAMI_BOOL_PROP_CHECKED, all);
    ui_set_bool(fruit.all, MITSUAMI_BOOL_PROP_MIXED, any && !all);
    for (size_t i = 0; i < 3; i++)
        ui_set_bool(fruit.boxes[i], MITSUAMI_BOOL_PROP_CHECKED, fruit.on[i]);
}

static void fruit_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    size_t which = (uintptr_t)user;
    if (which == 3)
        fruit.on[0] = fruit.on[1] = fruit.on[2] = event->flag;
    else
        fruit.on[which] = event->flag;
    show_fruit();
}

static uint32_t select_all(void)
{
    static const char *const names[] = {"Apples", "Pears", "Plums"};
    uint32_t section = ui_column(SP_SM);
    ui_add(section, ui_heading("Select all"), 0);
    fruit.all = ui_labelled(MITSUAMI_KIND_CHECKBOX, "All fruit");
    ui_on(fruit.all, fruit_event, (void *)3);
    uint32_t list = ui_column(SP_SM);
    MitsuamiLength x = mitsuami_spacing(SP_XL), none = mitsuami_px(0);
    ui_check(mitsuami_set_padding(list, none, x, none, x), "padding");
    for (uintptr_t i = 0; i < 3; i++) {
        fruit.on[i] = i == 0;
        fruit.boxes[i] = ui_labelled(MITSUAMI_KIND_CHECKBOX, names[i]);
        ui_on(fruit.boxes[i], fruit_event, (void *)i);
        ui_add(list, fruit.boxes[i], 0);
    }
    show_fruit();
    ui_add(section, fruit.all, list, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_LG);
    uint32_t tweaked = checkbox("Tweaked", true, false, true);
    bool gtk = ui_gtk_add_class(tweaked, "selection-mode");
    ui_add(row, checkbox("Plain", true, false, true), tweaked, 0);
    ui_add(section, row,
           ui_caption(gtk ? "GTK: the selection-mode style class, which themes draw as a round check." : "This port sets it on GTK only; here it looks like the plain one."),
           0);
    return section;
}

uint32_t page_checkbox(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), select_all(), platform_option(), 0);
    return page;
}
