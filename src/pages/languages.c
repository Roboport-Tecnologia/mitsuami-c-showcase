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

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "pages.h"

typedef struct {
  const char *language, *source;
} ShowcaseLocale;

extern const ShowcaseLocale showcase_locales[];
extern const size_t showcase_locale_count;

/* Each language by its own name, as language settings list them. */
static const char* const tags[] = {"en-US", "de", "pt-BR", "ar", "ja"};
static const char* const names[] = {
    "English", "Deutsch", "Portugu\xC3\xAAs (Brasil)",
    "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\xA9",
    "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"};
static const int counts[] = {0, 1, 2, 3, 4, 5, 6, 7, 11};

typedef struct {
  MimiInstance instance;
  MimiNode window;
  /* The name typed, and when the page was built: its date and time, as
     the Rust page reads the clock once. */
  char* name;
  time_t built;
  int32_t chosen, plan_chosen;
  MimiNode language_label, select, group, name_field, files[UI_LEN(counts)];
  MimiNode today, now, size, done, price, remember, plan, save;
} State;

/* Text of any length, kept in the page's state: freed with it. */
static void keep(char** kept, const char* text) {
  size_t size = strlen(text) + 1;
  char* grown = realloc(*kept, size);
  if (!grown) abort();
  memcpy(grown, text, size);
  *kept = grown;
}

/* A message in the app's language, for the caller to free. */
static char* tr(const State* s, const char* id, const MimiTranslationArg* args,
                uint32_t count) {
  char* text = mimiTranslateAlloc(s->instance, id, count, args);
  if (!text) abort();
  return text;
}

static MimiTranslationArg number(const char* name, double value) {
  MimiTranslationArg arg = {name, MIMI_TRANSLATION_ARG_TYPE_NUMBER, NULL,
                            value};
  return arg;
}

/* Sets a text of `node` with `setter`, mimiSetText's or another's. */
static void set(const State* s, MimiNode node,
                MimiResult (*setter)(MimiNode, const char*), const char* id,
                const MimiTranslationArg* args, uint32_t count) {
  char* text = tr(s, id, args, count);
  setter(node, text);
  free(text);
}

/* Every text in the app's language, the Help menu too. */
static void translate(State* s) {
  char* system = tr(s, "system-language", NULL, 0);
  const char* options[UI_LEN(tags) + 1];
  options[0] = system;
  for (size_t i = 0; i < UI_LEN(names); i++) options[i + 1] = names[i];
  mimiSetOptions(s->select, UI_LEN(options), options);
  free(system);
  mimiSetSelected(s->select, s->chosen);
  set(s, s->language_label, mimiSetText, "language", NULL, 0);
  set(s, s->select, mimiSetLabel, "language", NULL, 0);
  MimiTranslationArg name = {"name", MIMI_TRANSLATION_ARG_TYPE_STRING, s->name,
                             0};
  set(s, s->group, mimiSetTitle, "greeting", &name, 1);
  set(s, s->name_field, mimiSetA11yLabel, "name", NULL, 0);
  set(s, s->name_field, mimiSetPlaceholder, "name", NULL, 0);
  for (size_t i = 0; i < UI_LEN(counts); i++) {
    MimiTranslationArg count = number("count", counts[i]);
    set(s, s->files[i], mimiSetText, "files", &count, 1);
  }
  MimiTranslationArg date = {"date", MIMI_TRANSLATION_ARG_TYPE_DATE, NULL,
                             (double)s->built};
  set(s, s->today, mimiSetText, "today", &date, 1);
  set(s, s->now, mimiSetText, "now", &date, 1);
  MimiTranslationArg bytes = number("bytes", 1234567),
                     fraction = number("fraction", 0.425),
                     amount = number("amount", 1234.5);
  set(s, s->size, mimiSetText, "size", &bytes, 1);
  set(s, s->done, mimiSetText, "done", &fraction, 1);
  set(s, s->price, mimiSetText, "price", &amount, 1);
  set(s, s->remember, mimiSetLabel, "remember", NULL, 0);
  set(s, s->plan, mimiSetLabel, "plan", NULL, 0);
  char* free_plan = tr(s, "plan-free", NULL, 0);
  char* pro_plan = tr(s, "plan-pro", NULL, 0);
  const char* plans[] = {free_plan, pro_plan};
  mimiSetOptions(s->plan, UI_LEN(plans), plans);
  free(free_plan);
  free(pro_plan);
  /* After the options, which it indexes. */
  mimiSetSelected(s->plan, s->plan_chosen);
  set(s, s->save, mimiSetLabel, "save", NULL, 0);
  /* The About item is titled by the platform's rules, in the app's
     language. */
  char* help = tr(s, "menu-help", NULL, 0);
  char* about = tr(s, "about", NULL, 0);
  MimiMenuItem menu[] = {MIMI_MENU_SUBMENU(help),
                         MIMI_MENU_ITEM(1, about, .role = MIMI_MENU_ROLE_ABOUT),
                         MIMI_MENU_SUBMENU_END};
  ui_check(mimiSetMenuBar(s->instance, MIMI_NULL_HANDLE, UI_LEN(menu), menu),
           "menu bar");
  free(help);
  free(about);
}

/* The app's events while the page is shown: LANGUAGE_CHANGED. */
static void app_event(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsLanguageChanged(event)) translate(user);
}

static void language_chosen(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  /* 0 is the system's. */
  s->chosen = (int32_t)chosen->index;
  const char* tag = chosen->index > 0 && chosen->index <= UI_LEN(tags)
                        ? tags[chosen->index - 1]
                        : NULL;
  ui_check(mimiSetLanguage(s->instance, tag), "language");
}

static void name_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  keep(&s->name, changed->text);
  translate(s);
}

static void plan_chosen(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) s->plan_chosen = (int32_t)chosen->index;
}

static void save_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  /* No buttons: the alert's OK is mitsuami's, in the app's language. */
  MimiTranslationArg count = number("count", 3);
  char* text = tr(s, "saved", &count, 1);
  MimiAlertInfo info = {.type = MIMI_TYPE_ALERT_INFO,
                        .window = s->window,
                        .userData = ui_request(node, NULL, NULL),
                        .title = text,
                        .message = "",
                        .style = MIMI_ALERT_STYLE_INFO};
  ui_check(mimiShowAlert(s->instance, &info, NULL), "alert");
  free(text);
}

/* The page's translations, language and menus go with it. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  ui_check(mimiSetMenuBar(s->instance, MIMI_NULL_HANDLE, 0, NULL), "menu bar");
  ui_check(mimiSetLanguage(s->instance, NULL), "language");
  ui_check(mimiSetLocales(s->instance, 0, NULL, NULL), "locales");
  free(s->name);
}

void page_languages(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->window = showcase_window(app);
  s->instance = ui_instance(s->window);
  MimiLocale locales[16];
  size_t n = showcase_locale_count < UI_LEN(locales) ? showcase_locale_count
                                                     : UI_LEN(locales);
  for (size_t i = 0; i < n; i++)
    locales[i] =
        (MimiLocale){showcase_locales[i].language, showcase_locales[i].source};
  ui_check(mimiSetLocales(s->instance, (uint32_t)n, locales, "en-US"),
           "locales");
  keep(&s->name, "Ada");
  s->built = time(NULL);

  /* Its sections closer than other pages', and as wide as the page. */
  MimiNode page = ui_page(parent, s, gone);
  MimiLayoutInfo layout = {
      .type = MIMI_TYPE_LAYOUT_INFO,
      .mask = MIMI_LAYOUT_GAP_BIT | MIMI_LAYOUT_ALIGN_ITEMS_BIT,
      .gap = UI_SP(MD),
      .alignItems = MIMI_ALIGN_STRETCH};
  ui_check(mimiSetLayout(page, &layout), "layout");

  MimiNode select_row = ui_row(page, MIMI_SPACING_SM);
  s->language_label = mimiText(select_row, "");
  s->select = mimiSelect(select_row, ui_on(language_chosen, s));

  s->group = mimiGroup(page, "");
  MimiNode messages =
      mimiColumn(s->group, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_STRETCH);
  s->name_field = mimiTextInput(messages, s->name, ui_on(name_changed, s));
  MimiNode files = ui_column(messages, MIMI_SPACING_XS);
  for (size_t i = 0; i < UI_LEN(counts); i++) s->files[i] = mimiText(files, "");

  MimiNode formats = mimiGroup(page, "");
  MimiNode format_lines = ui_column(formats, MIMI_SPACING_XS);
  s->today = mimiText(format_lines, "");
  s->now = mimiText(format_lines, "");
  s->size = mimiText(format_lines, "");
  s->done = mimiText(format_lines, "");
  s->price = mimiText(format_lines, "");

  MimiNode form = ui_column(page, MIMI_SPACING_SM);
  s->remember = mimiCheckbox(form, "");
  s->plan = mimiRadioGroup(form, ui_on(plan_chosen, s));
  MimiNode save_row = mimiRow(form, .alignItems = MIMI_ALIGN_CENTER,
                              .justifyContent = MIMI_JUSTIFY_END);
  s->save = mimiButton(save_row, "", ui_on(save_clicked, s));
  mimiSetButtonRole(s->save, MIMI_BUTTON_ROLE_DEFAULT);

  /* Now, and whenever the language changes. */
  translate(s);
  showcase_listen(app, app_event, s);
}
