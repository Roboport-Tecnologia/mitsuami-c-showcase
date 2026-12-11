/* Localization, as mitsuami's examples/l10n:
   - the app is in the first of your languages it has (English, German,
     Brazilian Portuguese, Arabic or Japanese), else in English; the
     Language select switches it while it runs;
   - plural forms follow each language's rules: the list counts files from
     0 to 7, then 11, which in Arabic takes five of its six forms;
   - dates, times and numbers are written as your region writes them;
   - Arabic lays the window out right to left;
   - mitsuami's own strings (the alert's OK, the app menu) are in the app's
     language.
   The page's translations, language and menus are the whole app's while
   it's shown, and go when it's left, as in the Rust showcase. Every text is
   set again when the language changes. */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "pages.h"
#include "ui.h"

typedef struct {
    const char *language, *source;
} ShowcaseLocale;

extern const ShowcaseLocale showcase_locales[];
extern const size_t showcase_locale_count;

/* Each language by its own name, as language settings list them. */
static const char *const tags[] = {"en-US", "de", "pt-BR", "ar", "ja"};
static const char *const names[] = {"English", "Deutsch", "Portugu\xC3\xAAs (Brasil)", "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\xA9",
                                    "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"};
static const int counts[] = {0, 1, 2, 3, 4, 5, 6, 7, 11};

static struct {
    char name[128];
    size_t chosen;
    ptrdiff_t plan_chosen;
    uint64_t observer;
    uint32_t language_label, select, group, name_field, files[UI_LEN(counts)];
    uint32_t today, now, size, done, price, remember, plan, save;
} lang;

/* A message, NUL-terminated in a buffer of its own. */
static const char *tr(char *buf, size_t size, const char *id, const MitsuamiArg *args, size_t count)
{
    const uint8_t *text;
    size_t len = mitsuami_tr(mitsuami_str(id), args, count, &text);
    snprintf(buf, size, "%.*s", (int)len, (const char *)text);
    return buf;
}

static MitsuamiArg number(const char *name, double value)
{
    MitsuamiArg arg = {mitsuami_str(name), 1, mitsuami_str(""), value};
    return arg;
}

static void set(uint32_t id, uint32_t prop, const char *message, const MitsuamiArg *args, size_t count)
{
    char text[512];
    ui_set_text(id, prop, tr(text, sizeof text, message, args, count));
}

static void about_chosen(void *user, uint32_t id)
{
    (void)user;
    (void)id;
}

/* Every text in the app's language, the Help menu too. */
static void translate(void *user, const uint8_t *language, size_t len)
{
    (void)user;
    (void)language;
    (void)len;
    char system[128], help[128], about[128], free_plan[128], pro_plan[128];
    const char *options[UI_LEN(tags) + 1];
    options[0] = tr(system, sizeof system, "system-language", NULL, 0);
    for (size_t i = 0; i < UI_LEN(names); i++)
        options[i + 1] = names[i];
    ui_set_strings(lang.select, MITSUAMI_STRINGS_PROP_OPTIONS, options, UI_LEN(options));
    ui_set_index(lang.select, (ptrdiff_t)lang.chosen);
    set(lang.language_label, MITSUAMI_TEXT_PROP_TEXT, "language", NULL, 0);
    set(lang.select, MITSUAMI_TEXT_PROP_LABEL, "language", NULL, 0);
    MitsuamiArg name = {mitsuami_str("name"), 0, mitsuami_str(lang.name), 0};
    set(lang.group, MITSUAMI_TEXT_PROP_TITLE, "greeting", &name, 1);
    set(lang.name_field, MITSUAMI_TEXT_PROP_A11Y_LABEL, "name", NULL, 0);
    set(lang.name_field, MITSUAMI_TEXT_PROP_PLACEHOLDER, "name", NULL, 0);
    for (size_t i = 0; i < UI_LEN(counts); i++) {
        MitsuamiArg count = number("count", counts[i]);
        set(lang.files[i], MITSUAMI_TEXT_PROP_TEXT, "files", &count, 1);
    }
    MitsuamiArg date = {mitsuami_str("date"), 2, mitsuami_str(""), (double)time(NULL)};
    set(lang.today, MITSUAMI_TEXT_PROP_TEXT, "today", &date, 1);
    set(lang.now, MITSUAMI_TEXT_PROP_TEXT, "now", &date, 1);
    MitsuamiArg bytes = number("bytes", 1234567), fraction = number("fraction", 0.425),
                amount = number("amount", 1234.5);
    set(lang.size, MITSUAMI_TEXT_PROP_TEXT, "size", &bytes, 1);
    set(lang.done, MITSUAMI_TEXT_PROP_TEXT, "done", &fraction, 1);
    set(lang.price, MITSUAMI_TEXT_PROP_TEXT, "price", &amount, 1);
    set(lang.remember, MITSUAMI_TEXT_PROP_LABEL, "remember", NULL, 0);
    set(lang.plan, MITSUAMI_TEXT_PROP_LABEL, "plan", NULL, 0);
    const char *plans[] = {tr(free_plan, sizeof free_plan, "plan-free", NULL, 0),
                           tr(pro_plan, sizeof pro_plan, "plan-pro", NULL, 0)};
    ui_set_strings(lang.plan, MITSUAMI_STRINGS_PROP_OPTIONS, plans, 2);
    /* After the options, which it indexes. */
    ui_set_index(lang.plan, lang.plan_chosen);
    set(lang.save, MITSUAMI_TEXT_PROP_LABEL, "save", NULL, 0);
    /* The About item is titled by the platform's rules, in the app's
       language. */
    MitsuamiMenuEntry menu[] = {ui_submenu(tr(help, sizeof help, "menu-help", NULL, 0)),
                                ui_item(1, tr(about, sizeof about, "about", NULL, 0)), ui_submenu_end()};
    menu[1].role = 1;
    ui_check(mitsuami_set_menu_bar(menu, UI_LEN(menu), about_chosen, NULL), "menu bar");
}

static void saved_answer(void *user, size_t button)
{
    (void)user;
    (void)button;
}

enum { CHOSEN, NAME, SAVE, PLAN };

static void lang_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case CHOSEN:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        /* 0 is the system's. */
        lang.chosen = (size_t)event->index;
        ui_check(mitsuami_set_language(mitsuami_str(lang.chosen ? tags[lang.chosen - 1] : "")), "language");
        return;
    case NAME:
        if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
            return;
        ui_event_text(event, lang.name, sizeof lang.name);
        translate(NULL, NULL, 0);
        return;
    case PLAN:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            lang.plan_chosen = (ptrdiff_t)event->index;
        return;
    case SAVE:
        if (event->kind == MITSUAMI_EVENT_KIND_CLICK) {
            /* No buttons: the alert's OK is mitsuami's, in the app's
               language. */
            char text[128];
            MitsuamiArg count = number("count", 3);
            tr(text, sizeof text, "saved", &count, 1);
            ui_check(mitsuami_alert(showcase_window(), mitsuami_str(text), mitsuami_str(""), NULL, 0, 0, -1,
                                    saved_answer, NULL),
                     "alert");
        }
        return;
    }
}

static void leave(void)
{
    if (lang.observer)
        mitsuami_unobserve(lang.observer);
    lang.observer = 0;
    ui_check(mitsuami_set_menu_bar(NULL, 0, about_chosen, NULL), "menu bar");
    ui_check(mitsuami_set_language(mitsuami_str("")), "language");
    ui_check(mitsuami_set_locales(NULL, 0, mitsuami_str("")), "locales");
}

uint32_t page_languages(void)
{
    MitsuamiLocale locales[16];
    size_t n = showcase_locale_count < UI_LEN(locales) ? showcase_locale_count : UI_LEN(locales);
    for (size_t i = 0; i < n; i++) {
        locales[i].language = mitsuami_str(showcase_locales[i].language);
        locales[i].source = mitsuami_str(showcase_locales[i].source);
    }
    ui_check(mitsuami_set_locales(locales, n, mitsuami_str("en-US")), "locales");
    snprintf(lang.name, sizeof lang.name, "Ada");
    lang.chosen = 0;
    showcase_on_leave(leave);

    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_align_items(page, 4), "align");

    uint32_t select_row = ui_row(SP_SM);
    lang.language_label = ui_text("");
    lang.select = ui_create(MITSUAMI_KIND_SELECT);
    ui_on(lang.select, lang_event, (void *)CHOSEN);
    ui_add(select_row, lang.language_label, lang.select, 0);

    lang.group = ui_create(MITSUAMI_KIND_GROUP);
    uint32_t messages = ui_column(SP_SM);
    ui_check(mitsuami_set_align_items(messages, 4), "align");
    lang.name_field = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(lang.name_field, MITSUAMI_TEXT_PROP_VALUE, lang.name);
    ui_on(lang.name_field, lang_event, (void *)NAME);
    uint32_t files = ui_column(SP_XS);
    for (size_t i = 0; i < UI_LEN(counts); i++) {
        lang.files[i] = ui_text("");
        ui_add(files, lang.files[i], 0);
    }
    ui_add(messages, lang.name_field, files, 0);
    ui_add(lang.group, messages, 0);

    uint32_t formats = ui_create(MITSUAMI_KIND_GROUP);
    uint32_t format_lines = ui_column(SP_XS);
    lang.today = ui_text("");
    lang.now = ui_text("");
    lang.size = ui_text("");
    lang.done = ui_text("");
    lang.price = ui_text("");
    ui_add(format_lines, lang.today, lang.now, lang.size, lang.done, lang.price, 0);
    ui_add(formats, format_lines, 0);

    uint32_t form = ui_column(SP_SM);
    lang.remember = ui_create(MITSUAMI_KIND_CHECKBOX);
    lang.plan = ui_create(MITSUAMI_KIND_RADIO_GROUP);
    lang.plan_chosen = 0;
    ui_on(lang.plan, lang_event, (void *)PLAN);
    lang.save = ui_button("", lang_event, (void *)SAVE);
    ui_set_enum(lang.save, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    uint32_t save_row = ui_row(SP_NONE);
    ui_check(mitsuami_set_justify(save_row, 2), "justify");
    ui_add(save_row, lang.save, 0);
    ui_add(form, lang.remember, lang.plan, save_row, 0);

    ui_add(page, select_row, lang.group, formats, form, 0);
    /* Now, and whenever the language changes. */
    lang.observer = mitsuami_on_language_changed(translate, NULL);
    ui_check(lang.observer != 0, "language observer");
    return page;
}
