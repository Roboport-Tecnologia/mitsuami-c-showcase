/* Icons, as mitsuami's examples/icon.rs: a disc library, as an emulator's
   disc picker lists its images. Each row has an icon from the platform's
   own set, and a button that shows only its icon.
   - The drive is in a group, the platform's box, under its heading.
   - The floppy drive's icon is the app's own, from SVG path data, drawn
     as the platform draws its symbolic icons. Its Insert button shows the
     same icon.
   - Move the slider: the drives' icons grow.
   - The drive's icon is the accent colour and the rows' the secondary one.
   - Turn off "Icons only": the row buttons show their caption too.
   - Drop .iso or .cue files, or folders, on the box at the bottom. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

enum Kind { ISO, CUE, FOLDER, TOOLS };

static const char *const kind_icons[] = {
    UI_ICON("opticaldisc", "media-optical-symbolic", "\xEE\xA5\x98"),
    UI_ICON("list.bullet.rectangle", "view-list-symbolic", "\xEE\xA3\xBD"),
    UI_ICON("folder", "folder-symbolic", "\xEE\xA2\xB7"),
    UI_ICON("wrench.and.screwdriver", "applications-engineering-symbolic", "\xEE\xA4\x8F"),
};
#define TRASH UI_ICON("trash", "user-trash-symbolic", "\xEE\x9D\x8D")
#define EJECT UI_ICON("eject", "media-eject-symbolic", "")
#define DOWNLOAD UI_ICON("square.and.arrow.down", "folder-download-symbolic", "\xEE\xA2\x96")
#define ADD UI_ICON("plus", "list-add-symbolic", "\xEE\x9C\x90")
static const char floppy[] = "M2 2H18L22 6V22H2Z M6 4V9H16V4Z M6 13V20H18V13Z";

static const struct {
    const char *title, *path;
    enum Kind kind;
} library[] = {
    {"Total Annihilation (1997)", "~/Downloads/Total_Annihilation_1997.iso", ISO},
    {"Mortal Kombat 1 & 2", "~/Downloads/MK2/cd/mk1&2.cue", CUE},
    {"Photos", "~/Downloads/Photos", FOLDER},
    {"Guest tools (3dfx)", "guest-tools-3dfx.iso", TOOLS},
};

#define MAX_DISCS 64

typedef struct {
    unsigned id;
    char title[128], path[512];
    enum Kind kind;
} Disc;

static struct {
    Disc discs[MAX_DISCS];
    size_t count;
    unsigned next_id;
    bool icons_only;
    uint32_t list, rows[MAX_DISCS], drive_icons[2], drop_text;
} lib;

static void set_color(uint32_t id, uint32_t semantic)
{
    ui_check(mitsuami_set_color(id, MITSUAMI_COLOR_PROP_TEXT_COLOR, semantic, 0, 0, 0, 0), "colour");
}

static uint32_t icon(const char *name, uint32_t semantic)
{
    uint32_t id = ui_create(MITSUAMI_KIND_ICON);
    ui_set_text(id, MITSUAMI_TEXT_PROP_ICON, name);
    set_color(id, semantic);
    return id;
}

static void show_discs(void);

static void remove_disc(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    unsigned id = (unsigned)(uintptr_t)user;
    size_t kept = 0;
    for (size_t i = 0; i < lib.count; i++)
        if (lib.discs[i].id != id)
            lib.discs[kept++] = lib.discs[i];
    lib.count = kept;
    show_discs();
}

static uint32_t disc_row(const Disc *disc)
{
    uint32_t row = ui_row(SP_MD);
    uint32_t text = ui_column(SP_NONE);
    ui_check(mitsuami_set_grow(text, 1), "grow");
    uint32_t path = ui_caption(disc->path);
    set_color(path, 1);
    ui_set_number(path, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    ui_add(text, ui_text(disc->title), path, 0);
    char label[160];
    snprintf(label, sizeof label, "Remove %s", disc->title);
    uint32_t remove = ui_button(label, remove_disc, (void *)(uintptr_t)disc->id);
    ui_set_text(remove, MITSUAMI_TEXT_PROP_ICON, TRASH);
    ui_set_bool(remove, MITSUAMI_BOOL_PROP_ICON_ONLY, lib.icons_only);
    ui_set_enum(remove, MITSUAMI_ENUM_PROP_BUTTON_STYLE, 2);
    ui_add(row, icon(kind_icons[disc->kind], 1), text, remove, 0);
    return row;
}

/* The rows again, as the Rust page's For builds them. */
static void show_discs(void)
{
    for (size_t i = 0; i < MAX_DISCS; i++)
        if (lib.rows[i]) {
            ui_check(mitsuami_destroy(lib.rows[i]), "destroy");
            lib.rows[i] = 0;
        }
    for (size_t i = 0; i < lib.count; i++) {
        lib.rows[i] = disc_row(&lib.discs[i]);
        ui_add(lib.list, lib.rows[i], 0);
    }
}

static void add(const char *title, const char *path, enum Kind kind)
{
    if (lib.count == MAX_DISCS)
        return;
    Disc *disc = &lib.discs[lib.count++];
    disc->id = lib.next_id++;
    snprintf(disc->title, sizeof disc->title, "%s", title);
    snprintf(disc->path, sizeof disc->path, "%s", path);
    disc->kind = kind;
}

static void add_kind(enum Kind kind)
{
    for (size_t i = 0; i < UI_LEN(library); i++)
        if (library[i].kind == kind) {
            add(library[i].title, library[i].path, kind);
            return;
        }
}

/* Discs dropped from the file manager, named after their files. */
static void add_dropped(const char *path)
{
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    const char *dot = strrchr(name, '.');
    char title[128];
    snprintf(title, sizeof title, "%.*s", dot ? (int)(dot - name) : (int)strlen(name), name);
    enum Kind kind = FOLDER;
    if (dot && strcmp(dot, ".cue") == 0)
        kind = CUE;
    else if (dot && strcmp(dot, ".iso") == 0)
        kind = ISO;
    add(title, path, kind);
}

enum { SIZE, ICONS_ONLY, MENU, DROP };

static void lib_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case SIZE:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            for (int i = 0; i < 2; i++)
                ui_set_number(lib.drive_icons[i], MITSUAMI_NUMBER_PROP_ICON_SIZE, event->number);
        return;
    case ICONS_ONLY:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        lib.icons_only = event->flag;
        break;
    case MENU:
        if (event->kind != MITSUAMI_EVENT_KIND_MENU_ITEM)
            return;
        add_kind((enum Kind)event->index);
        break;
    case DROP:
        if (event->kind == MITSUAMI_EVENT_KIND_DROP_HOVER) {
            ui_set_text(lib.drop_text, MITSUAMI_TEXT_PROP_TEXT,
                        event->flag ? "Release to add" : "Drop .iso, .cue files or folders here");
            return;
        }
        if (event->kind != MITSUAMI_EVENT_KIND_FILES_DROPPED)
            return;
        /* Each path ends with a NUL. */
        for (size_t at = 0; at < event->text_len;) {
            char path[512];
            const uint8_t *end = memchr(event->text + at, '\0', event->text_len - at);
            size_t len = end ? (size_t)(end - (event->text + at)) : event->text_len - at;
            snprintf(path, sizeof path, "%.*s", (int)len, (const char *)event->text + at);
            add_dropped(path);
            at += len + 1;
        }
        break;
    }
    show_discs();
}

static uint32_t drive(const char *title, uint32_t drive_icon, const char *headline, uint32_t status,
                      uint32_t button)
{
    uint32_t group = ui_create(MITSUAMI_KIND_GROUP);
    ui_set_text(group, MITSUAMI_TEXT_PROP_TITLE, title);
    uint32_t row = ui_row(SP_LG);
    uint32_t text = ui_column(SP_NONE);
    ui_check(mitsuami_set_grow(text, 1), "grow");
    ui_add(text, ui_heading(headline), status, 0);
    ui_add(row, drive_icon, text, button, 0);
    ui_add(group, row, 0);
    return group;
}

uint32_t page_icon(void)
{
    memset(&lib, 0, sizeof lib);
    lib.icons_only = true;
    for (size_t i = 0; i < UI_LEN(library); i++)
        add(library[i].title, library[i].path, library[i].kind);

    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);

    lib.drive_icons[0] = icon(kind_icons[ISO], 2);
    ui_set_text(lib.drive_icons[0], MITSUAMI_TEXT_PROP_A11Y_LABEL, "Disc");
    uint32_t in_drive = ui_text("In the drive");
    set_color(in_drive, 2);
    uint32_t eject = ui_button("Eject", NULL, NULL);
    ui_set_text(eject, MITSUAMI_TEXT_PROP_ICON, EJECT);

    MitsuamiStr path = mitsuami_str(floppy);
    lib.drive_icons[1] = ui_node(mitsuami_create_vector_icon(path, 0, 0, 0, 0), "vector icon");
    ui_set_text(lib.drive_icons[1], MITSUAMI_TEXT_PROP_A11Y_LABEL, "Floppy");
    set_color(lib.drive_icons[1], 2);
    uint32_t no_disk = ui_text("No disk in the drive");
    set_color(no_disk, 1);
    uint32_t insert = ui_button("Insert", NULL, NULL);
    ui_check(mitsuami_set_vector_icon(insert, path, 0, 0, 0, 0), "vector icon");
    for (int i = 0; i < 2; i++)
        ui_set_number(lib.drive_icons[i], MITSUAMI_NUMBER_PROP_ICON_SIZE, 32);

    uint32_t size_row = ui_row(SP_MD);
    uint32_t size = ui_labelled(MITSUAMI_KIND_SLIDER, "Drive icon size");
    ui_check(mitsuami_set_range(size, 16, 64, 4), "range");
    ui_set_number(size, MITSUAMI_NUMBER_PROP_NUMBER, 32);
    ui_check(mitsuami_set_grow(size, 1), "grow");
    ui_on(size, lib_event, (void *)SIZE);
    uint32_t icons_only = ui_labelled(MITSUAMI_KIND_CHECKBOX, "Icons only");
    ui_set_bool(icons_only, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(icons_only, lib_event, (void *)ICONS_ONLY);
    ui_add(size_row, ui_text("Drive icon size"), size, icons_only, 0);

    uint32_t library_row = ui_row(SP_MD);
    uint32_t heading = ui_heading("Library");
    ui_check(mitsuami_set_grow(heading, 1), "grow");
    uint32_t add_button = ui_labelled(MITSUAMI_KIND_MENU_BUTTON, "Add");
    ui_set_text(add_button, MITSUAMI_TEXT_PROP_ICON, ADD);
    MitsuamiMenuEntry menu[] = {ui_item(ISO, "Disc image\xE2\x80\xA6"), ui_item(CUE, "CUE sheet\xE2\x80\xA6"),
                                ui_item(FOLDER, "Folder\xE2\x80\xA6"), ui_separator(), ui_submenu("Guest tools"),
                                ui_item(TOOLS, "3dfx"), ui_submenu_end()};
    ui_set_menu(add_button, menu, UI_LEN(menu));
    ui_on(add_button, lib_event, (void *)MENU);
    ui_add(library_row, heading, add_button, 0);

    lib.list = ui_column(SP_MD);
    show_discs();

    uint32_t drop = ui_create(MITSUAMI_KIND_GROUP);
    ui_set_text(drop, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Drop discs");
    MitsuamiStr extensions[] = {mitsuami_str("iso"), mitsuami_str("cue")};
    ui_check(mitsuami_set_file_drop(drop, true, false, extensions, 2), "file drop");
    ui_on(drop, lib_event, (void *)DROP);
    uint32_t drop_row = ui_row(SP_SM);
    ui_check(mitsuami_set_justify(drop_row, 3), "justify");
    lib.drop_text = ui_text("Drop .iso, .cue files or folders here");
    set_color(lib.drop_text, 1);
    ui_add(drop_row, icon(DOWNLOAD, 1), lib.drop_text, 0);
    ui_add(drop, drop_row, 0);

    ui_add(page,
           drive("CD drive", lib.drive_icons[0], "Total Annihilation (1997)", in_drive, eject),
           drive("Floppy drive", lib.drive_icons[1], "Empty", no_disk, insert), size_row, library_row, lib.list, drop,
           0);
    return page;
}
