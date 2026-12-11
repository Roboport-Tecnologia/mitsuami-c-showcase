/* The showcase's pages: each builds its page's node, in no tree yet, and
   resets what it keeps, as the page is built again each time it's shown. */
#ifndef SHOWCASE_PAGES_H
#define SHOWCASE_PAGES_H

#include <stdint.h>

typedef uint32_t (*page_fn)(void);

/* Called once when the page being built is left, before it's destroyed:
   for what it started that outlives its nodes, such as a timer. */
void showcase_on_leave(void (*leave)(void));

/* The showcase's window, for dialogs that open on it. */
uint32_t showcase_window(void);

uint32_t page_button(void);
uint32_t page_checkbox(void);
uint32_t page_switch(void);
uint32_t page_slider(void);
uint32_t page_number_input(void);
uint32_t page_color_well(void);
uint32_t page_select(void);
uint32_t page_radio_group(void);
uint32_t page_menu_button(void);
uint32_t page_split_button(void);
uint32_t page_text(void);
uint32_t page_text_input(void);
uint32_t page_password_input(void);
uint32_t page_search_input(void);
uint32_t page_text_area(void);
uint32_t page_progress(void);
uint32_t page_spinner(void);
uint32_t page_separator(void);
uint32_t page_scroll_view(void);
uint32_t page_split(void);
uint32_t page_tabs(void);
uint32_t page_popover(void);
uint32_t page_tooltip(void);
uint32_t page_context_menu(void);
uint32_t page_hover(void);
uint32_t page_list(void);
uint32_t page_icon(void);
uint32_t page_group(void);
uint32_t page_image(void);
uint32_t page_file_icon(void);
uint32_t page_launch(void);
uint32_t page_file_drop(void);
uint32_t page_table(void);
uint32_t page_tree(void);
uint32_t page_document_tabs(void);
uint32_t page_keys(void);
uint32_t page_shortcuts(void);
uint32_t page_menus(void);
uint32_t page_focus(void);
uint32_t page_trash(void);
uint32_t page_row_moves(void);
uint32_t page_file_drag(void);
uint32_t page_toolbar(void);
uint32_t page_windows(void);
uint32_t page_measurements(void);
uint32_t page_languages(void);
uint32_t page_gpu_surface(void);

#endif
