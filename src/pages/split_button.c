/* Split buttons, as mitsuami's examples/split_button.rs. Click a button
   for its own action, or its arrow for a menu of others.
   - A gallery: a caption, an icon before it, the icon alone, borderless,
     and disabled.
   - A rebase stopped at a commit: Continue applies the next one; its menu
     commits the message typed as the commit to edit (only once there's
     one), skips the commit, or aborts.
   - a raw platform setting: GTK's direction up. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define PLUS UI_ICON("plus", "list-add-symbolic", "\xEE\x9C\x90")

static uint32_t add_button(const char *icon, bool icon_only, uint32_t style, bool enabled)
{
    MitsuamiMenuEntry menu[] = {ui_item(1, "Folder\xE2\x80\xA6"), ui_item(2, "Disc image\xE2\x80\xA6")};
    uint32_t id = ui_labelled(MITSUAMI_KIND_SPLIT_BUTTON, "Add");
    if (icon)
        ui_set_text(id, MITSUAMI_TEXT_PROP_ICON, icon);
    if (icon_only) {
        ui_set_bool(id, MITSUAMI_BOOL_PROP_ICON_ONLY, true);
        ui_set_text(id, MITSUAMI_TEXT_PROP_TOOLTIP, "Add");
    }
    ui_set_enum(id, MITSUAMI_ENUM_PROP_BUTTON_STYLE, style);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_ENABLED, enabled);
    ui_set_menu(id, menu, UI_LEN(menu));
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Split buttons");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, add_button(NULL, false, 0, true), add_button(PLUS, false, 0, true), add_button(PLUS, true, 0, true),
           add_button(PLUS, false, 2, true), add_button(NULL, false, 0, false), 0);
    ui_add(section, row, 0);
    return section;
}

/* The commits the rebase applies, in order. */
static const char *const commits[] = {"Add the parser", "Fix a typo", "Speed up the lexer", "Update the docs"};

enum { COMMIT_TO_EDIT = 1, SKIP, ABORT };

static struct {
    /* The commit it stopped at; past the end, it's done. */
    size_t at;
    char message[256];
    char log[512];
    uint32_t status, field, button, log_text;
} rebase;

static void show_rebase(void)
{
    char text[256];
    bool done = rebase.at >= UI_LEN(commits);
    if (done)
        snprintf(text, sizeof text, "The rebase is done");
    else
        snprintf(text, sizeof text, "Rebasing: commit %zu of %zu, \xE2\x80\x9C%s\xE2\x80\x9D", rebase.at + 1,
                 UI_LEN(commits), commits[rebase.at]);
    ui_set_text(rebase.status, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_bool(rebase.field, MITSUAMI_BOOL_PROP_ENABLED, !done);
    ui_set_bool(rebase.button, MITSUAMI_BOOL_PROP_ENABLED, !done);
    bool typed = strspn(rebase.message, " ") < strlen(rebase.message);
    MitsuamiMenuEntry menu[] = {ui_item_with(COMMIT_TO_EDIT, "Commit to Edit", typed, 0), ui_item(SKIP, "Skip"),
                                ui_separator(), ui_item(ABORT, "Abort")};
    ui_set_menu(rebase.button, menu, UI_LEN(menu));
    ui_set_text(rebase.log_text, MITSUAMI_TEXT_PROP_TEXT, rebase.log);
}

static void clear_message(void)
{
    rebase.message[0] = '\0';
    ui_set_text(rebase.field, MITSUAMI_TEXT_PROP_VALUE, "");
}

static void rebase_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_event_text(event, rebase.message, sizeof rebase.message);
        show_rebase();
        return;
    }
    const char *subject = rebase.at < UI_LEN(commits) ? commits[rebase.at] : "";
    if (event->kind == MITSUAMI_EVENT_KIND_CLICK) {
        snprintf(rebase.log, sizeof rebase.log, "Applied \xE2\x80\x9C%s\xE2\x80\x9D", subject);
        rebase.at++;
    } else if (event->kind == MITSUAMI_EVENT_KIND_MENU_ITEM && event->index == COMMIT_TO_EDIT) {
        snprintf(rebase.log, sizeof rebase.log, "Committed \xE2\x80\x9C%s\xE2\x80\x9D", rebase.message);
        rebase.at++;
        clear_message();
    } else if (event->kind == MITSUAMI_EVENT_KIND_MENU_ITEM && event->index == SKIP) {
        snprintf(rebase.log, sizeof rebase.log, "Skipped \xE2\x80\x9C%s\xE2\x80\x9D", subject);
        rebase.at++;
    } else if (event->kind == MITSUAMI_EVENT_KIND_MENU_ITEM && event->index == ABORT) {
        rebase.at = 1;
        clear_message();
        snprintf(rebase.log, sizeof rebase.log, "Aborted, and started again at \xE2\x80\x9C%s\xE2\x80\x9D", commits[1]);
    } else {
        return;
    }
    show_rebase();
}

static uint32_t a_rebase(void)
{
    rebase.at = 1;
    rebase.message[0] = '\0';
    snprintf(rebase.log, sizeof rebase.log, "Stopped at \xE2\x80\x9C%s\xE2\x80\x9D", commits[1]);
    uint32_t section = ui_section("A rebase");
    rebase.status = ui_text("");
    rebase.field = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(rebase.field, MITSUAMI_TEXT_PROP_PLACEHOLDER, "A new message for this commit");
    ui_check(mitsuami_set_grow(rebase.field, 1), "grow");
    ui_on(rebase.field, rebase_event, (void *)0);
    rebase.button = ui_labelled(MITSUAMI_KIND_SPLIT_BUTTON, "Continue");
    ui_on(rebase.button, rebase_event, (void *)1);
    rebase.log_text = ui_caption("");
    show_rebase();
    uint32_t row = ui_row(SP_MD);
    ui_add(row, rebase.field, rebase.button, 0);
    ui_add(section, rebase.status, row, rebase.log_text, 0);
    return section;
}

static uint32_t labelled_split(const char *label)
{
    MitsuamiMenuEntry menu[] = {ui_item(1, "Folder\xE2\x80\xA6"), ui_item(2, "Disc image\xE2\x80\xA6")};
    uint32_t id = ui_labelled(MITSUAMI_KIND_SPLIT_BUTTON, label);
    ui_set_menu(id, menu, UI_LEN(menu));
    return id;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(row, 2), "align");
    uint32_t tweaked = labelled_split("Tweaked");
    /* GTK_ARROW_UP, on libadwaita's AdwSplitButton. */
    bool gtk = ui_gtk_set_enum(tweaked, "adw_split_button_set_direction", 0);
    ui_add(row, labelled_split("Plain"), tweaked, 0);
    ui_add(section, row,
           ui_caption(gtk ? "GTK: direction up opens the popover above the button, and turns its arrow."
                          : "This port sets it on GTK only."),
           0);
    return section;
}

uint32_t page_split_button(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), a_rebase(), platform_option(), 0);
    return page;
}
