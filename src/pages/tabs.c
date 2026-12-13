/* Tabs, as mitsuami's examples/tabs.rs: a preferences window with its
   panes in the platform's tab view.
   - Pick a tab: the page follows. Hidden pages stay built, so what's typed
     in one is still there when it's shown again.
   - "Next tab" picks from the app's side: the tabs follow.
   - On Linux, "Tabs" switches between navigation tabs and a tab bar.
   - "Icons" puts an icon on each tab, where the platform's tabs show one. */

#include "pages.h"

static const char* const names[] = {"General", "Appearance", "Advanced"};
static const char* const icons[] = {
    UI_ICON("gearshape", "emblem-system-symbolic", "configure", "\xEE\x9C\x93"),
    UI_ICON("paintbrush", "applications-graphics-symbolic",
            "preferences-desktop-theme", "\xEE\x9E\x90"),
    UI_ICON("wrench.and.screwdriver", "applications-engineering-symbolic",
            "preferences-other", "\xEE\xA4\x8F"),
};

typedef struct {
  uint32_t pane;
  MimiNode tabs, showing;
} State;

static void show_pane(State* s) {
  mimiSetTextf(s->showing, MIMI_TEXT_PROPERTY_TEXT, "Showing %s",
               names[s->pane]);
}

static void set_icons(State* s, MimiBool32 on) {
  static const char* const none[] = {"", "", ""};
  mimiSetTabIcons(s->tabs, UI_LEN(icons), on ? icons : none);
}

static void tab_chosen(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  s->pane = chosen->index;
  show_pane(s);
}

static void next_clicked(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->pane = (s->pane + 1) % UI_LEN(names);
  mimiSetSelected(s->tabs, (int32_t)s->pane);
  show_pane(s);
}

static void icons_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) set_icons(user, toggled->checked);
}

#if !defined(__APPLE__) && !defined(_WIN32)
static void way_chosen(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen)
    mimiSetTabsStyle(s->tabs, chosen->index == 0 ? MIMI_TABS_STYLE_NAVIGATION
                                                 : MIMI_TABS_STYLE_TAB_BAR);
}
#endif

static MimiNode tab_page(MimiNode tabs) {
  return mimiColumn(tabs, .gap = UI_SP(MD), .padding = mimiEdgesAll(UI_SP(LG)));
}

void page_tabs(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  MimiLayoutInfo layout = {.type = MIMI_TYPE_LAYOUT_INFO,
                           .mask = MIMI_LAYOUT_GAP_BIT | MIMI_LAYOUT_GROW_BIT,
                           .gap = UI_SP(MD),
                           .grow = 1};
  mimiSetLayout(page, &layout);

  s->tabs = mimiTabs(page, ui_on(tab_chosen, s), .grow = 1);
  mimiSetTabTitles(s->tabs, UI_LEN(names), names);
  set_icons(s, MIMI_TRUE);
#if !defined(__APPLE__) && !defined(_WIN32)
  mimiSetTabsStyle(s->tabs, MIMI_TABS_STYLE_NAVIGATION);
#endif

  MimiNode general = tab_page(s->tabs);
  mimiText(general, "Name");
  MimiNode name = mimiTextInput(general);
  mimiSetPlaceholder(name, "Untitled");
  mimiCheckbox(general, "Open at login");
  MimiNode appearance = tab_page(s->tabs);
  mimiSwitch(appearance, "Dark mode");
  mimiCheckbox(appearance, "Show the status bar");
  MimiNode advanced = tab_page(s->tabs);
  mimiCheckbox(advanced, "Verbose logging");
  mimiText(advanced, "Changes here take effect after a restart.");
  mimiSetSelected(s->tabs, 0);

  MimiNode row = ui_row(page, MIMI_SPACING_MD);
  mimiButton(row, "Next tab", ui_on(next_clicked, s));
  s->showing = mimiText(row, "");
  show_pane(s);
  mimiText(row, "Icons");
  MimiNode icons_switch = mimiSwitch(row, "Icons", ui_on(icons_toggled, s));
  mimiSetChecked(icons_switch, MIMI_TRUE);
#if !defined(__APPLE__) && !defined(_WIN32)
  /* Only GNOME and KDE have two ways; the others show theirs. */
  static const char* const ways[] = {"Navigation tabs", "Tab bar"};
  MimiNode way_row = ui_row(row, MIMI_SPACING_SM);
  mimiText(way_row, "Tabs");
  MimiNode way = mimiSelect(way_row, ui_on(way_chosen, s));
  mimiSetLabel(way, "Tabs");
  mimiSetOptions(way, UI_LEN(ways), ways);
  mimiSetSelected(way, 0);
#endif
}
