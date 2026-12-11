/* Focus from code, as mitsuami's examples/focus.rs:
   - a form's buttons focus a field, as a click or Tab would: the one left
     empty after a failed Save;
   - a file name's field, with buttons that select its name without the
     extension, the extension, or all of it;
   - Rename… opens a dialog whose field is focused with the name selected
     as it opens.
   The ABI counts characters as people see them; this page counts code
   points, which is the same for these names (the emoji is one). */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static size_t chars(const char *text, size_t bytes)
{
    size_t n = 0;
    for (size_t i = 0; i < bytes && text[i]; i++)
        n += ((unsigned char)text[i] & 0xc0) != 0x80;
    return n;
}

/* Its length, and where its name ends before the extension. */
static void parts(const char *name, size_t *len, size_t *stem)
{
    *len = chars(name, strlen(name));
    const char *dot = strrchr(name, '.');
    *stem = dot && dot > name ? chars(name, (size_t)(dot - name)) : *len;
}

static uint32_t field(const char *label, const char *placeholder)
{
    uint32_t id = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(id, MITSUAMI_TEXT_PROP_A11Y_LABEL, label);
    if (placeholder)
        ui_set_text(id, MITSUAMI_TEXT_PROP_PLACEHOLDER, placeholder);
    return id;
}

static uint32_t group(const char *title, uint32_t content)
{
    uint32_t id = ui_create(MITSUAMI_KIND_GROUP);
    ui_set_text(id, MITSUAMI_TEXT_PROP_TITLE, title);
    ui_add(id, content, 0);
    return id;
}

static struct {
    char name[128], email[128];
    uint32_t name_field, email_field, status;
} form;

enum { NAME, EMAIL, FOCUS_NAME, FOCUS_EMAIL, SAVE };

static bool blank(const char *text)
{
    return strspn(text, " \t") == strlen(text);
}

static void form_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (which <= EMAIL) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_event_text(event, which == NAME ? form.name : form.email, sizeof form.name);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    if (which == FOCUS_NAME) {
        ui_check(mitsuami_focus(form.name_field), "focus");
    } else if (which == FOCUS_EMAIL) {
        ui_check(mitsuami_focus(form.email_field), "focus");
    } else if (blank(form.name)) {
        ui_set_text(form.status, MITSUAMI_TEXT_PROP_TEXT, "A name is needed.");
        ui_check(mitsuami_focus(form.name_field), "focus");
    } else if (blank(form.email)) {
        ui_set_text(form.status, MITSUAMI_TEXT_PROP_TEXT, "An email address is needed.");
        ui_check(mitsuami_focus(form.email_field), "focus");
    } else {
        ui_set_text(form.status, MITSUAMI_TEXT_PROP_TEXT, "Saved.");
    }
}

static uint32_t a_form(void)
{
    form.name[0] = form.email[0] = '\0';
    uint32_t column = ui_column(SP_SM);
    form.name_field = field("Name", "Name");
    ui_on(form.name_field, form_event, (void *)NAME);
    form.email_field = field("Email", "Email");
    ui_on(form.email_field, form_event, (void *)EMAIL);
    uint32_t row = ui_row(SP_SM);
    uint32_t save = ui_button("Save", form_event, (void *)SAVE);
    ui_set_enum(save, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    form.status = ui_text("");
    ui_check(mitsuami_set_color(form.status, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    ui_add(row, ui_button("Focus Name", form_event, (void *)FOCUS_NAME),
           ui_button("Focus Email", form_event, (void *)FOCUS_EMAIL), save, form.status, 0);
    ui_add(column, form.name_field, form.email_field, row, 0);
    return group("Focus a field", column);
}

static struct {
    char name[128];
    uint32_t field;
} file;

static void selection_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (which == 0) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_event_text(event, file.name, sizeof file.name);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    size_t len, stem;
    parts(file.name, &len, &stem);
    if (which == 1)
        ui_check(mitsuami_select_text(file.field, 0, stem), "select");
    else if (which == 2)
        ui_check(mitsuami_select_text(file.field, stem + 1 < len ? stem + 1 : len, len), "select");
    else
        ui_check(mitsuami_select_text(file.field, 0, SIZE_MAX), "select");
}

static uint32_t selection(void)
{
    snprintf(file.name, sizeof file.name, "\xF0\x9F\x8C\x85 Sunrise.2026.jpeg");
    uint32_t column = ui_column(SP_SM);
    file.field = field("File name", NULL);
    ui_set_text(file.field, MITSUAMI_TEXT_PROP_VALUE, file.name);
    ui_on(file.field, selection_event, (void *)0);
    uint32_t row = ui_row(SP_SM);
    ui_add(row, ui_button("Select Name", selection_event, (void *)1),
           ui_button("Select Extension", selection_event, (void *)2),
           ui_button("Select All", selection_event, (void *)3), 0);
    ui_add(column, file.field, row, 0);
    return group("Select part of a field", column);
}

static struct {
    char file[128], draft[128];
    uint32_t text, window, rename;
} dialog;

enum { OPEN, DRAFT, CANCEL, COMMIT, CLOSED };

static void close_dialog(void)
{
    if (dialog.window)
        mitsuami_destroy(dialog.window);
    dialog.window = 0;
}

static void commit(void)
{
    if (strspn(dialog.draft, " ") == strlen(dialog.draft))
        return;
    snprintf(dialog.file, sizeof dialog.file, "%s", dialog.draft);
    ui_set_text(dialog.text, MITSUAMI_TEXT_PROP_TEXT, dialog.file);
    close_dialog();
}

static void dialog_event(void *user, uint32_t node, const MitsuamiEvent *event);

/* Focused, with the name selected, as it opens: asked before the window
   is up, it's done once the field is there. */
static void open_dialog(void)
{
    if (dialog.window)
        return;
    const char *title = "Rename";
    dialog.window = ui_node(mitsuami_create_window((const uint8_t *)title, strlen(title), 360, -1), "window");
    ui_check(mitsuami_set_modal(dialog.window, showcase_window(), 0), "modal");
    ui_on(dialog.window, dialog_event, (void *)CLOSED);
    snprintf(dialog.draft, sizeof dialog.draft, "%s", dialog.file);
    uint32_t content = ui_column(SP_MD);
    ui_padding(content, SP_XL);
    uint32_t name = field("New name", NULL);
    ui_set_text(name, MITSUAMI_TEXT_PROP_VALUE, dialog.draft);
    ui_on(name, dialog_event, (void *)DRAFT);
    uint32_t buttons = ui_row(SP_SM);
    ui_check(mitsuami_set_justify(buttons, 2), "justify");
    uint32_t cancel = ui_button("Cancel", dialog_event, (void *)CANCEL);
    ui_set_enum(cancel, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 2);
    dialog.rename = ui_button("Rename", dialog_event, (void *)COMMIT);
    ui_set_enum(dialog.rename, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    ui_add(buttons, cancel, dialog.rename, 0);
    ui_add(content, ui_text("New name:"), name, buttons, 0);
    ui_add(dialog.window, content, 0);
    size_t len, stem;
    parts(dialog.draft, &len, &stem);
    ui_check(mitsuami_select_text(name, 0, stem), "select");
}

static void dialog_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case OPEN:
        if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
            open_dialog();
        break;
    case DRAFT:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
            ui_event_text(event, dialog.draft, sizeof dialog.draft);
            ui_set_bool(dialog.rename, MITSUAMI_BOOL_PROP_ENABLED, strspn(dialog.draft, " ") != strlen(dialog.draft));
        } else if (event->kind == MITSUAMI_EVENT_KIND_SUBMIT) {
            commit();
        }
        break;
    case CANCEL:
        if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
            close_dialog();
        break;
    case COMMIT:
        if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
            commit();
        break;
    case CLOSED:
        if (event->kind == MITSUAMI_EVENT_KIND_CLOSE_REQUESTED)
            dialog.window = 0;
        break;
    }
}

static uint32_t rename_dialog(void)
{
    snprintf(dialog.file, sizeof dialog.file, "Quarterly report.pdf");
    uint32_t row = ui_row(SP_MD);
    dialog.text = ui_text(dialog.file);
    ui_check(mitsuami_set_grow(dialog.text, 1), "grow");
    ui_add(row, dialog.text, ui_button("Rename\xE2\x80\xA6", dialog_event, (void *)OPEN), 0);
    return group("Focus as a dialog opens", row);
}

uint32_t page_focus(void)
{
    dialog.window = 0;
    showcase_on_leave(close_dialog);
    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);
    ui_add(page, a_form(), selection(), rename_dialog(), 0);
    return page;
}
