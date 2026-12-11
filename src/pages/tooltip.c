/* Tooltips, as mitsuami's examples/tooltip.rs. Rest the pointer on
   anything here: each shows its tooltip as the platform shows them.
   - A status line cut off at one line, whose tooltip has the whole text.
   - Tooltips on controls, an image and a whole box.
   - A tooltip that changes, and one that goes away. */

#include "pages.h"
#include "ui.h"

static const char status_text[] = "Couldn't start the player: /Applications/2ksbox.app/Contents/MacOS/player exited "
                                   "with status 1 before its window opened.";

static void tooltip(uint32_t id, const char *text)
{
    ui_set_text(id, MITSUAMI_TEXT_PROP_TOOLTIP, text);
}

static uint32_t status(void)
{
    uint32_t section = ui_section("A long status");
    /* Cut off at one line; the whole of it is in the tooltip. */
    uint32_t line = ui_text(status_text);
    ui_set_number(line, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    ui_check(mitsuami_set_size(line, mitsuami_px(320), mitsuami_auto()), "size");
    tooltip(line, status_text);
    ui_add(section, line, 0);
    return section;
}

static uint32_t controls(void)
{
    uint32_t section = ui_section("On controls");
    uint32_t play = ui_button("Play", NULL, NULL);
    tooltip(play, "Starts the machine");
    uint32_t sound = ui_labelled(MITSUAMI_KIND_CHECKBOX, "Sound");
    tooltip(sound, "Emulates a Sound Blaster 16");
    uint32_t memory = ui_labelled(MITSUAMI_KIND_NUMBER_INPUT, "Memory");
    ui_check(mitsuami_set_range(memory, 16, 512, 16), "range");
    ui_set_number(memory, MITSUAMI_NUMBER_PROP_NUMBER, 64);
    tooltip(memory, "Memory in MB");
    /* 2 × 2 blue pixels at a tenth of a pixel to a point: 20 points. */
    uint8_t blue[16];
    for (int i = 0; i < 16; i += 4) {
        blue[i] = 40;
        blue[i + 1] = 90;
        blue[i + 2] = 200;
        blue[i + 3] = 255;
    }
    uint32_t image = ui_labelled(MITSUAMI_KIND_IMAGE, "A blue square");
    ui_check(mitsuami_set_image(image, 2, 2, 0.1f, blue, sizeof blue), "image");
    tooltip(image, "An image");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, play, sound, memory, image, 0);

    uint32_t box = ui_column(SP_XS);
    ui_padding(box, SP_MD);
    tooltip(box, "The whole box has a tooltip, where its children have none");
    ui_add(box, ui_text("A box"), ui_text("with two lines"), 0);
    ui_add(section, row, box, 0);
    return section;
}

static struct {
    bool running;
    uint32_t button, hover_me;
} changing_state;

static void changing_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0 && event->kind == MITSUAMI_EVENT_KIND_CLICK) {
        changing_state.running = !changing_state.running;
        ui_set_text(changing_state.button, MITSUAMI_TEXT_PROP_LABEL, changing_state.running ? "Stop" : "Play");
        tooltip(changing_state.button, changing_state.running ? "Stops the machine" : "Starts the machine");
    } else if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        tooltip(changing_state.hover_me, event->flag ? "Here I am" : "");
    }
}

static uint32_t changing(void)
{
    changing_state.running = false;
    uint32_t section = ui_section("Changing");
    changing_state.button = ui_button("Play", changing_event, (void *)0);
    tooltip(changing_state.button, "Starts the machine");
    uint32_t shown = ui_labelled(MITSUAMI_KIND_SWITCH, "Tooltip");
    ui_set_bool(shown, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(shown, changing_event, (void *)1);
    changing_state.hover_me = ui_text("Hover me");
    tooltip(changing_state.hover_me, "Here I am");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, changing_state.button, shown, changing_state.hover_me, 0);
    ui_add(section, row, 0);
    return section;
}

uint32_t page_tooltip(void)
{
    uint32_t page = ui_page();
    ui_add(page, status(), controls(), changing(), 0);
    return page;
}
