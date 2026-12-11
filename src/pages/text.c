/* Text, as mitsuami's examples/text.rs:
   - every text style, from the platform's type ramp;
   - a playground: a paragraph at a width and a line limit, in a colour, a
     weight, italics and an alignment, left to right or right to left;
   - selectable text, which can be selected and copied.
   - a raw platform setting: Pango's underline on GTK. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static const char paragraph[] =
    "Being native on each platform is this toolkit's reason to exist. Widgets behave, size, animate and respond as "
    "the platform's own controls do, and text is set in the platform's own type ramp, wrapping and cut off as it "
    "wraps and cuts off.";

static uint32_t gallery(void)
{
    static const char *const styles[] = {"Large title", "Title", "Headline", "Body", "Callout", "Caption",
                                         "Monospace"};
    uint32_t section = ui_section("Styles");
    uint32_t list = ui_column(SP_XS);
    for (uint32_t i = 0; i < UI_LEN(styles); i++)
        ui_add(list, ui_styled(styles[i], i), 0);
    ui_add(section, list, 0);
    return section;
}

static const char *const colors[] = {"Label", "Secondary label", "Accent", "Error", "Warning", "Success",
                                     "Fixed purple"};
/* The semantic colours' numbers, as mitsuami_set_color takes them; the
   last is fixed. */
static const uint32_t semantic[] = {0, 1, 2, 6, 7, 8, 9};
static const char *const weights[] = {"Regular", "Medium", "Semibold", "Bold"};
static const char *const alignments[] = {"Start", "Center", "End"};
static const char *const truncations[] = {"Start", "Middle", "End"};

enum { LINES, TRUNCATION, WIDTH, COLOR, WEIGHT, ALIGN, ITALIC, RTL };

static struct {
    uint32_t text, lines_label, width_label;
} play;

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    char text[64];
    switch ((uintptr_t)user) {
    case LINES:
        ui_set_number(play.text, MITSUAMI_NUMBER_PROP_MAX_LINES, event->number);
        if ((unsigned)event->number == 0)
            snprintf(text, sizeof text, "Lines (all)");
        else
            snprintf(text, sizeof text, "Lines (%u)", (unsigned)event->number);
        ui_set_text(play.lines_label, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    case TRUNCATION:
        ui_set_enum(play.text, MITSUAMI_ENUM_PROP_TRUNCATION, (uint32_t)event->index);
        break;
    case WIDTH:
        ui_check(mitsuami_set_size(play.text, mitsuami_px((float)event->number), mitsuami_auto()), "size");
        snprintf(text, sizeof text, "Width (%.0f)", event->number);
        ui_set_text(play.width_label, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    case COLOR:
        ui_check(mitsuami_set_color(play.text, MITSUAMI_COLOR_PROP_TEXT_COLOR, semantic[event->index], 0x80, 0x40,
                                    0xc0, 255),
                 "colour");
        break;
    case WEIGHT:
        ui_set_enum(play.text, MITSUAMI_ENUM_PROP_FONT_WEIGHT, (uint32_t)event->index);
        break;
    case ALIGN:
        ui_set_enum(play.text, MITSUAMI_ENUM_PROP_TEXT_ALIGN, (uint32_t)event->index);
        break;
    case ITALIC:
        ui_set_bool(play.text, MITSUAMI_BOOL_PROP_ITALIC, event->flag);
        break;
    case RTL:
        ui_set_enum(play.text, MITSUAMI_ENUM_PROP_DIRECTION, event->flag ? 2 : 1);
        break;
    }
}

static uint32_t slider(const char *label, double min, double max, double step, double value, uintptr_t which)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SLIDER, label);
    ui_check(mitsuami_set_range(id, min, max, step), "range");
    ui_set_number(id, MITSUAMI_NUMBER_PROP_NUMBER, value);
    ui_on(id, play_event, (void *)which);
    return id;
}

static uint32_t choice(const char *label, const char *const *options, size_t count, size_t chosen, uintptr_t which)
{
    uint32_t select = ui_select(label, options, count, chosen);
    ui_on(select, play_event, (void *)which);
    uint32_t row = ui_row(SP_NONE);
    ui_add(row, select, 0);
    return row;
}

static uint32_t toggle(const char *label, uintptr_t which)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_SWITCH, label);
    ui_on(id, play_event, (void *)which);
    uint32_t row = ui_row(SP_NONE);
    ui_add(row, id, 0);
    return row;
}

static uint32_t playground(void)
{
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    play.lines_label = ui_text("Lines (2)");
    play.width_label = ui_text("Width (320)");
    ui_add(form, play.lines_label, slider("Lines", 0, 6, 1, 2, LINES), ui_text("Cut off at"),
           choice("Cut off at", truncations, 3, 2, TRUNCATION), play.width_label,
           slider("Width", 120, 480, 0, 320, WIDTH), ui_text("Colour"),
           choice("Colour", colors, UI_LEN(colors), 0, COLOR), ui_text("Weight"),
           choice("Weight", weights, UI_LEN(weights), 0, WEIGHT), ui_text("Alignment"),
           choice("Alignment", alignments, 3, 0, ALIGN), ui_text("Italic"), toggle("Italic", ITALIC),
           ui_text("Right to left"), toggle("Right to left", RTL), 0);
    play.text = ui_text(paragraph);
    ui_set_number(play.text, MITSUAMI_NUMBER_PROP_MAX_LINES, 2);
    ui_check(mitsuami_set_size(play.text, mitsuami_px(320), mitsuami_auto()), "size");
    ui_add(section, form, play.text, 0);
    return section;
}

static uint32_t selectable(const char *text)
{
    uint32_t id = ui_create(MITSUAMI_KIND_TEXT);
    /* Before the text is in a window: a platform may not change it after. */
    ui_set_bool(id, MITSUAMI_BOOL_PROP_SELECTABLE, true);
    ui_set_text(id, MITSUAMI_TEXT_PROP_TEXT, text);
    return id;
}

/* Text that can be selected and copied, beside a label that can't: drawn
   the same, as each platform draws a selectable label. */
static uint32_t selectables(void)
{
    uint32_t section = ui_section("Selectable");
    uint32_t grid = ui_grid(2, SP_MD, SP_SM);
    ui_add(grid, ui_text("Licence key"), selectable("ABCD-1234-EFGH-5678"), ui_text("Machine"),
           selectable("Windows 98 SE, 64 MB"), 0);
    ui_add(section, grid, ui_caption("Drag across the values to select them, and copy them."), 0);
    return section;
}

static void underline(void *user, void *label)
{
    (void)user;
    void *(*list_new)(void);
    void *(*underline_new)(int);
    void (*insert)(void *, void *);
    void (*set_attributes)(void *, void *);
    void (*unref)(void *);
    *(void **)&list_new = ui_gtk_function("pango_attr_list_new");
    *(void **)&underline_new = ui_gtk_function("pango_attr_underline_new");
    *(void **)&insert = ui_gtk_function("pango_attr_list_insert");
    *(void **)&set_attributes = ui_gtk_function("gtk_label_set_attributes");
    *(void **)&unref = ui_gtk_function("pango_attr_list_unref");
    void *attributes = list_new();
    /* PANGO_UNDERLINE_SINGLE; the list takes the attribute. */
    insert(attributes, underline_new(1));
    set_attributes(label, attributes);
    unref(attributes);
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t plain = ui_text("Plain text, as the tweak shows it");
    ui_set_number(plain, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    uint32_t tweaked = ui_text("Tweaked text, as the tweak shows it");
    ui_set_number(tweaked, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    bool gtk = ui_gtk_function("gtk_label_set_attributes") && ui_gtk_function("pango_attr_underline_new");
    if (gtk)
        ui_check(mitsuami_set_native_tweak(tweaked, underline, NULL), "native tweak");
    ui_add(section, plain, tweaked,
           ui_caption(gtk ? "GTK: Pango attributes style runs of the text, here all of it underlined." : "This port sets it on GTK only."),
           0);
    return section;
}

uint32_t page_text(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), selectables(), platform_option(), 0);
    return page;
}
