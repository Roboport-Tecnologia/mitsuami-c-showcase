/* The showcase's pages: each builds its page in `parent`, top-down, with
   ui_page, which owns the page's state: a page keeps nothing past its
   node, and starts afresh each time it's shown. */
#ifndef SHOWCASE_PAGES_H
#define SHOWCASE_PAGES_H

#include "ui.h"

/* The showcase's window, sidebar and shown page: main's. */
typedef struct Showcase Showcase;

typedef void (*page_fn)(Showcase* app, MimiNode parent);

/* The showcase's window, for dialogs that open on it and its menu bar. */
MimiNode showcase_window(const Showcase* app);

/* The shown page hears the window's events, and the app's that name no
   node (LANGUAGE_CHANGED), through `handler` until it goes. */
void showcase_listen(Showcase* app, UiHandler handler, void* user);

void page_button(Showcase* app, MimiNode parent);
void page_checkbox(Showcase* app, MimiNode parent);
void page_switch(Showcase* app, MimiNode parent);
void page_slider(Showcase* app, MimiNode parent);
void page_number_input(Showcase* app, MimiNode parent);
void page_color_well(Showcase* app, MimiNode parent);
void page_select(Showcase* app, MimiNode parent);
void page_radio_group(Showcase* app, MimiNode parent);
void page_menu_button(Showcase* app, MimiNode parent);
void page_split_button(Showcase* app, MimiNode parent);
void page_text(Showcase* app, MimiNode parent);
void page_text_input(Showcase* app, MimiNode parent);
void page_password_input(Showcase* app, MimiNode parent);
void page_search_input(Showcase* app, MimiNode parent);
void page_text_area(Showcase* app, MimiNode parent);
void page_progress(Showcase* app, MimiNode parent);
void page_spinner(Showcase* app, MimiNode parent);
void page_separator(Showcase* app, MimiNode parent);
void page_scroll_view(Showcase* app, MimiNode parent);
void page_split(Showcase* app, MimiNode parent);
void page_tabs(Showcase* app, MimiNode parent);
void page_popover(Showcase* app, MimiNode parent);
void page_tooltip(Showcase* app, MimiNode parent);
void page_context_menu(Showcase* app, MimiNode parent);
void page_hover(Showcase* app, MimiNode parent);
void page_list(Showcase* app, MimiNode parent);
void page_icon(Showcase* app, MimiNode parent);
void page_group(Showcase* app, MimiNode parent);
void page_grid(Showcase* app, MimiNode parent);
void page_image(Showcase* app, MimiNode parent);
void page_file_icon(Showcase* app, MimiNode parent);
void page_launch(Showcase* app, MimiNode parent);
void page_file_drop(Showcase* app, MimiNode parent);
void page_table(Showcase* app, MimiNode parent);
void page_tree(Showcase* app, MimiNode parent);
void page_document_tabs(Showcase* app, MimiNode parent);
void page_keys(Showcase* app, MimiNode parent);
void page_shortcuts(Showcase* app, MimiNode parent);
void page_menus(Showcase* app, MimiNode parent);
void page_focus(Showcase* app, MimiNode parent);
void page_trash(Showcase* app, MimiNode parent);
void page_row_moves(Showcase* app, MimiNode parent);
void page_file_drag(Showcase* app, MimiNode parent);
void page_toolbar(Showcase* app, MimiNode parent);
void page_windows(Showcase* app, MimiNode parent);
void page_measurements(Showcase* app, MimiNode parent);
void page_languages(Showcase* app, MimiNode parent);
void page_gpu_surface(Showcase* app, MimiNode parent);

#endif
