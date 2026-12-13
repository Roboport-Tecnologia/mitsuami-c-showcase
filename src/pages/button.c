/* Button, as mitsuami's examples/button.rs:
   - every role in every style, and disabled;
   - a playground: pick the role, style, label and whether it's enabled;
   - a suggested action, prominent but not taking Return;
   - toggle buttons, which stay pressed until clicked again;
   - icons in colours of their own, as a bookmark picker has them: only the
     icon takes the colour, the caption and bezel stay the platform's.
   - a raw platform setting, past the semantic props, through the
     platform's native tweak: GTK's circular style class, AppKit's large
     control size, Qt Quick's padding, WinUI's corner radius (untested:
     only compiled). */

#include <stdio.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

static const char* const roles[] = {"Normal", "Default", "Cancel",
                                    "Destructive"};
static const char* const styles[] = {"Automatic", "Bordered", "Borderless",
                                     "Prominent"};

typedef struct {
  /* The playground's. */
  MimiNode button, clicks_text;
  unsigned clicks;
  /* The suggested action's. */
  MimiNode done_text;
  /* The toggle buttons'. */
  MimiBool32 bold, italic;
  MimiNode bold_buttons[2], italic_button, toggles_text;
  /* The icon colours'. */
  MimiNode picked_text;
} Page;

/* A row per role, a column per style, and the same disabled. */
static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Roles and styles");
  MimiNode grid = ui_grid(section, 4, MIMI_SPACING_LG, MIMI_SPACING_SM);
  const char* headers[] = {"", "Bordered", "Borderless", "Disabled"};
  for (size_t i = 0; i < UI_LEN(headers); i++) mimiText(grid, headers[i]);
  for (size_t role = 0; role < UI_LEN(roles); role++) {
    mimiText(grid, roles[role]);
    MimiNode bordered =
        mimiButton(ui_row(grid, MIMI_SPACING_NONE), roles[role]);
    mimiSetButtonRole(bordered, (MimiButtonRole)role);
    MimiNode borderless =
        mimiButton(ui_row(grid, MIMI_SPACING_NONE), roles[role]);
    mimiSetButtonRole(borderless, (MimiButtonRole)role);
    mimiSetButtonStyle(borderless, MIMI_BUTTON_STYLE_BORDERLESS);
    MimiNode disabled =
        mimiButton(ui_row(grid, MIMI_SPACING_NONE), roles[role]);
    mimiSetButtonRole(disabled, (MimiButtonRole)role);
    mimiSetEnabled(disabled, MIMI_FALSE);
  }
}

static void role_chosen(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) mimiSetButtonRole(p->button, (MimiButtonRole)chosen->index);
}

static void style_chosen(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) mimiSetButtonStyle(p->button, (MimiButtonStyle)chosen->index);
}

static void label_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) mimiSetLabel(p->button, changed->text);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->button, toggled->checked);
}

static void play_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  p->clicks++;
  if (p->clicks == 1)
    mimiSetText(p->clicks_text, "Clicked once");
  else
    mimiSetTextf(p->clicks_text, MIMI_TEXT_PROPERTY_TEXT, "Clicked %u times",
                 p->clicks);
}

static MimiNode select_of(MimiNode parent, const char* label,
                          const char* const* options, uint32_t count,
                          int32_t chosen, void* on) {
  MimiNode select = mimiSelect(ui_row(parent, MIMI_SPACING_NONE), on);
  mimiSetLabel(select, label);
  mimiSetOptions(select, count, options);
  mimiSetSelected(select, chosen);
  return select;
}

/* One button, and its props to change. */
static void playground(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);

  mimiText(form, "Role");
  select_of(form, "Role", roles, UI_LEN(roles), 1, ui_on(role_chosen, p));
  mimiText(form, "Style");
  select_of(form, "Style", styles, UI_LEN(styles), 0, ui_on(style_chosen, p));
  mimiText(form, "Label");
  MimiNode label = mimiTextInput(form, .userData = ui_on(label_changed, p));
  mimiSetA11yLabel(label, "Label");
  mimiSetValue(label, "Save");
  mimiText(form, "Enabled");
  MimiNode enabled = mimiSwitch(form, "Enabled", ui_on(enabled_toggled, p));
  mimiSetChecked(enabled, MIMI_TRUE);

  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->button = mimiButton(row, "Save", ui_on(play_clicked, p));
  mimiSetButtonRole(p->button, MIMI_BUTTON_ROLE_DEFAULT);
  p->clicks_text = mimiText(row, "Not clicked yet");
}

/* What a suggested action's buttons say they did. */
typedef struct {
  Page* page;
  const char* done;
} Did;

static void did(void* user, MimiNode node,
                const MimiEventDataBaseHeader* event) {
  (void)node;
  const Did* d = user;
  if (mimiEventAsClicked(event)) mimiSetText(d->page->done_text, d->done);
}

/* The action a view suggests among others, in the accent fill, as a Git
   client's Commit: unlike a default button, it doesn't take Return. */
static void suggested(Page* p, MimiNode page, Did* stashed, Did* committed) {
  MimiNode section = ui_section(page, "A suggested action");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  mimiButton(row, "Stash", ui_on(did, stashed));
  MimiNode commit = mimiButton(row, "Commit", ui_on(did, committed));
  mimiSetButtonStyle(commit, MIMI_BUTTON_STYLE_PROMINENT);
  p->done_text = mimiText(row, "Nothing done yet");
}

static void show_toggles(Page* p) {
  static const char* const names[] = {"Plain", "Italic", "Bold",
                                      "Bold and italic"};
  for (size_t i = 0; i < 2; i++) mimiSetChecked(p->bold_buttons[i], p->bold);
  mimiSetChecked(p->italic_button, p->italic);
  mimiSetText(p->toggles_text, names[(p->bold ? 2 : 0) + (p->italic ? 1 : 0)]);
}

static void bold_toggled(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  p->bold = toggled->checked;
  show_toggles(p);
}

static void italic_toggled(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  p->italic = toggled->checked;
  show_toggles(p);
}

/* Buttons that stay pressed, bordered and borderless, one with only an
   icon, as a text editor's formatting bar has them. */
static void toggles(Page* p, MimiNode page) {
  p->bold = MIMI_TRUE;
  p->italic = MIMI_FALSE;
  MimiNode section = ui_section(page, "Toggle buttons");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->bold_buttons[0] = mimiToggleButton(row, "Bold", ui_on(bold_toggled, p));
  p->italic_button = mimiToggleButton(row, "Italic", ui_on(italic_toggled, p));
  mimiSetIcon(p->italic_button, UI_ICON("italic", "format-text-italic-symbolic",
                                        "format-text-italic", "\xEE\xA3\x9B"));
  mimiSetIconOnly(p->italic_button, MIMI_TRUE);
  p->bold_buttons[1] = mimiToggleButton(row, "Bold", ui_on(bold_toggled, p));
  mimiSetButtonStyle(p->bold_buttons[1], MIMI_BUTTON_STYLE_BORDERLESS);
  p->toggles_text = mimiText(row, "");
  show_toggles(p);
}

#define BOOKMARK                                                   \
  UI_ICON("bookmark.fill", "user-bookmarks-symbolic", "bookmarks", \
          "\xEE\xA2\xA4")

static const struct {
  const char* name;
  uint8_t r, g, b;
} colors[] = {{"Red", 0xe6, 0x3c, 0x3c},
              {"Orange", 0xf0, 0x96, 0x1e},
              {"Green", 0x32, 0xaa, 0x50},
              {"Blue", 0x32, 0x78, 0xe6}};

typedef struct {
  Page* page;
  const char* name;
} Pick;

static void picked(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  const Pick* pick = user;
  if (mimiEventAsClicked(event))
    mimiSetTextf(pick->page->picked_text, MIMI_TEXT_PROPERTY_TEXT,
                 "Bookmark: %s", pick->name);
}

/* A bookmark per colour, as a Git client's bookmark picker: the icon takes
   the colour, the rest of the button stays the platform's. */
static void icon_colors(Page* p, MimiNode page, Pick* picks) {
  MimiNode section = ui_section(page, "Icon colours");
  MimiNode row = ui_row(section, MIMI_SPACING_SM);
  for (size_t i = 0; i < UI_LEN(colors); i++) {
    picks[i].page = p;
    picks[i].name = colors[i].name;
    MimiNode button = mimiButton(row, colors[i].name, ui_on(picked, &picks[i]));
    mimiSetIcon(button, BOOKMARK);
    mimiSetIconOnly(button, MIMI_TRUE);
    mimiSetButtonStyle(button, MIMI_BUTTON_STYLE_BORDERLESS);
    mimiSetTextColor(button,
                     mimiColorRgba(colors[i].r, colors[i].g, colors[i].b, 255));
  }
  p->picked_text = mimiText(row, "Bookmark: None");
  MimiNode starred =
      mimiToggleButton(ui_row(section, MIMI_SPACING_MD), "Bookmarked");
  mimiSetIcon(starred, BOOKMARK);
  mimiSetChecked(starred, MIMI_TRUE);
  mimiSetTextColor(starred, mimiColorRgba(0xf0, 0x96, 0x1e, 255));
}

/* The platform's own setting for a button, past what mitsuami's props
   say. It runs after the button's other props and again when they
   change, so it has to be idempotent. */
#if defined(__APPLE__)
static void tweak(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSControlSizeLarge: as macOS has buttons in sheets and onboarding. */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setControlSize:"), 3);
}
#elif defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void padding(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtRealPropertyROP* set = user;
  ui_check((*set)(item, "padding", 16.0), "padding");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void corner_radius(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "CornerRadius", "16"), "CornerRadius");
}
#endif

static void platform_option(PFN_mimiSetQtRealPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  MimiNode plain = mimiButton(row, "Default");
  mimiSetButtonRole(plain, MIMI_BUTTON_ROLE_DEFAULT);
  MimiNode tweaked = mimiButton(row, "Tweaked");
  mimiSetButtonRole(tweaked, MIMI_BUTTON_ROLE_DEFAULT);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, tweak, NULL)
          ? "AppKit: controlSize large makes a larger button, as macOS uses "
            "in sheets and onboarding."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      *winui && ui_winui_tweak(tweaked, corner_radius, winui)
          ? "WinUI: a CornerRadius of 16 rounds the button's ends."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtRealPropertyROP)ui_proc(tweaked,
                                              "mimiSetQtRealPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, padding, qt)
          ? "Qt Quick: a padding of 16 puts more room around the caption."
          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_add_class(tweaked, "circular")
          ? "GTK: the circular style class rounds the button's ends."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

/* The page's state, with what its handlers are given. */
typedef struct {
  Page page;
  Did stashed, committed;
  Pick picks[UI_LEN(colors)];
  /* The platform option's Qt setter. */
  PFN_mimiSetQtRealPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} State;

void page_button(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  s->stashed = (Did){&s->page, "Stashed"};
  s->committed = (Did){&s->page, "Committed"};
  gallery(page);
  playground(&s->page, page);
  suggested(&s->page, page, &s->stashed, &s->committed);
  toggles(&s->page, page);
  icon_colors(&s->page, page, s->picks);
  platform_option(&s->qt, &s->winui, page);
}
