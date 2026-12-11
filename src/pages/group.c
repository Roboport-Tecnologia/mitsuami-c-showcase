/* Groups, as mitsuami's examples/group.rs: a machine's settings in
   groups, as each platform groups settings.
   - "Show headings" takes the headings away: the boxes stay, and their
     content moves up into the room the heading had.
   - The CD drive's group has padding of the app's, on top of the
     platform's margins.
   - a raw platform setting on the last group: GTK's activatable class. */

#include "pages.h"
#include "ui.h"

static const char *const titles[] = {"CD drive", "Machine", "A platform option"};
static uint32_t groups[3];

static uint32_t group(size_t index)
{
    groups[index] = ui_create(MITSUAMI_KIND_GROUP);
    ui_set_text(groups[index], MITSUAMI_TEXT_PROP_TITLE, titles[index]);
    return groups[index];
}

static void headings(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    for (size_t i = 0; i < 3; i++)
        ui_set_text(groups[i], MITSUAMI_TEXT_PROP_TITLE, event->flag ? titles[i] : "");
}

uint32_t page_group(void)
{
    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);
    uint32_t show = ui_labelled(MITSUAMI_KIND_SWITCH, "Show headings");
    ui_set_bool(show, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(show, headings, NULL);
    uint32_t show_row = ui_row(SP_SM);
    ui_add(show_row, show, ui_text("Show headings"), 0);

    uint32_t cd = group(0);
    ui_padding(cd, SP_SM);
    uint32_t cd_row = ui_row(SP_MD);
    uint32_t cd_text = ui_column(SP_NONE);
    ui_check(mitsuami_set_grow(cd_text, 1), "grow");
    uint32_t kind = ui_text("ISO image");
    ui_check(mitsuami_set_color(kind, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    ui_add(cd_text, ui_heading("Total Annihilation (1997)"), kind, 0);
    ui_add(cd_row, cd_text, ui_button("Eject", NULL, NULL), 0);
    ui_add(cd, cd_row, 0);

    uint32_t machine = group(1);
    ui_check(mitsuami_set_gap(machine, mitsuami_spacing(SP_SM)), "gap");
    uint32_t memory_row = ui_row(SP_MD);
    uint32_t memory_label = ui_text("Memory (MB)");
    ui_check(mitsuami_set_grow(memory_label, 1), "grow");
    uint32_t memory = ui_labelled(MITSUAMI_KIND_NUMBER_INPUT, "Memory");
    ui_check(mitsuami_set_range(memory, 16, 512, 16), "range");
    ui_set_number(memory, MITSUAMI_NUMBER_PROP_NUMBER, 64);
    ui_add(memory_row, memory_label, memory, 0);
    ui_add(machine, memory_row, ui_labelled(MITSUAMI_KIND_CHECKBOX, "Start with sound"),
           ui_labelled(MITSUAMI_KIND_CHECKBOX, "Pause in the background"), 0);

    uint32_t option = group(2);
    bool gtk = ui_gtk_add_class(option, "activatable");
    ui_add(option, ui_text(gtk ? "GTK: the activatable class highlights the card under the pointer."
                               : "This port sets it on GTK only."),
           0);

    ui_add(page, show_row, cd, machine, option, 0);
    return page;
}
