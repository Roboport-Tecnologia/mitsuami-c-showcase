/* Every example in one window, as mitsuami's Rust showcase
   (examples/showcase) has them: the window's sidebar lists the examples,
   and the page chosen beside it is built from C. Leaving a page destroys
   it, and the page keeps nothing once it's gone. */

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

typedef struct {
    const char *title;
    page_fn build;
} Example;

typedef struct {
    const char *title;
    const Example *examples;
    size_t count;
} Section;

static const Example controls[] = {
    {"Button", page_button},
    {"Checkbox", page_checkbox},
    {"Switch", page_switch},
    {"Slider", page_slider},
    {"Number input", page_number_input},
    {"Colour well", page_color_well},
    {"Select", page_select},
    {"Radio group", page_radio_group},
    {"Menu button", page_menu_button},
    {"Split button", page_split_button},
};

static const Example text[] = {
    {"Text", page_text},
    {"Text input", page_text_input},
    {"Password input", page_password_input},
    {"Search input", page_search_input},
    {"Text area", page_text_area},
    {"Languages", page_languages},
};

static const Example images[] = {
    {"Icon", page_icon},
    {"Image", page_image},
    {"Progress", page_progress},
    {"Spinner", page_spinner},
    {"GPU surface", page_gpu_surface},
};

static const Example containers[] = {
    {"Group", page_group},
    {"Separator", page_separator},
    {"List", page_list},
    {"Moving rows", page_row_moves},
    {"Table", page_table},
    {"Tree", page_tree},
    {"Scroll view", page_scroll_view},
    {"Split", page_split},
    {"Tabs", page_tabs},
    {"Document tabs", page_document_tabs},
    {"Measurements", page_measurements},
};

static const Example windows[] = {
    {"Toolbar", page_toolbar},
    {"Menus", page_menus},
    {"Context menu", page_context_menu},
    {"Popover", page_popover},
    {"Tooltip", page_tooltip},
    {"Hover", page_hover},
    {"Windows", page_windows},
};

static const Example keyboard[] = {
    {"Keys", page_keys},
    {"Shortcuts", page_shortcuts},
    {"Focus", page_focus},
};

static const Example files[] = {
    {"File icon", page_file_icon},
    {"Trash", page_trash},
    {"Open in another app", page_launch},
    {"Dragging files out", page_file_drag},
    {"File drop", page_file_drop},
};

#define SECTION(title, examples) {title, examples, UI_LEN(examples)}

static const Section sections[] = {
    SECTION("Controls", controls),
    SECTION("Text", text),
    SECTION("Images and status", images),
    SECTION("Containers", containers),
    SECTION("Windows and menus", windows),
    SECTION("Keyboard", keyboard),
    SECTION("Files", files),
};

static struct {
    uint32_t window;
    /* The window's content, beside the sidebar: it holds the page. */
    uint32_t content;
    /* The scroll view the shown page is in. */
    uint32_t shown;
    uint32_t sidebar;
} shell;

static const Example *example_at(size_t index)
{
    for (size_t s = 0; s < UI_LEN(sections); s++) {
        if (index < sections[s].count)
            return &sections[s].examples[index];
        index -= sections[s].count;
    }
    return NULL;
}

uint32_t showcase_window(void)
{
    return shell.window;
}

static void (*leave_page)(void);

void showcase_on_leave(void (*leave)(void))
{
    leave_page = leave;
}

static void show(size_t index)
{
    const Example *example = example_at(index);
    if (!example)
        return;
    if (leave_page) {
        void (*leave)(void) = leave_page;
        leave_page = NULL;
        leave();
    }
    if (shell.shown)
        ui_check(mitsuami_destroy(shell.shown), "destroy the page");
    uint32_t body;
    shell.shown = ui_node(mitsuami_create_scroll_view(0, &body), "scroll view");
    ui_check(mitsuami_set_grow(shell.shown, 1), "grow");
    ui_add(body, example->build(), 0);
    ui_add(shell.content, shell.shown, 0);
}

static void sidebar_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED && event->value_kind == MITSUAMI_VALUE_KIND_INDEX)
        show((size_t)event->index);
}

static uint32_t make_sidebar(void)
{
    MitsuamiSidebarItem items[64];
    MitsuamiSidebarSection out[UI_LEN(sections)];
    size_t n = 0;
    for (size_t s = 0; s < UI_LEN(sections); s++) {
        out[s].title = mitsuami_str(sections[s].title);
        out[s].items = &items[n];
        out[s].count = sections[s].count;
        for (size_t i = 0; i < sections[s].count; i++, n++) {
            memset(&items[n], 0, sizeof items[n]);
            items[n].title = mitsuami_str(sections[s].examples[i].title);
        }
    }
    uint32_t sidebar = ui_create(MITSUAMI_KIND_SIDEBAR);
    ui_check(mitsuami_sidebar_set_sections(sidebar, out, UI_LEN(out)), "sidebar sections");
    ui_set_index(sidebar, 0);
    ui_on(sidebar, sidebar_event, NULL);
    return sidebar;
}

/* SHOWCASE_CAPTURE=<folder>: shows each page in turn, captures the window
   to <folder>/NN.png, and closes it: a look at every page without clicking
   through them. */
static struct {
    const char *folder;
    size_t next, count;
    unsigned retries;
} capture;

static void capture_next(void *user);
static void capture_shown(void *user);

static void captured(void *user, bool ok)
{
    (void)user;
    /* The first one fails until the window has been shown: try again. */
    if (!ok && capture.next == 1 && capture.retries++ < 100)
        capture.next = 0;
    else if (!ok)
        fprintf(stderr, "showcase: capturing page %zu failed\n", capture.next - 1);
    /* After this turn, so the next page is laid out before it's drawn. */
    mitsuami_post(capture_next, NULL);
}

static void capture_next(void *user)
{
    (void)user;
    if (capture.next == capture.count) {
        ui_check(mitsuami_destroy(shell.window), "close");
        return;
    }
    show(capture.next++);
    /* A page settles over frames after it's shown: Qt lays it out and
       makes lists' and trees' rows (50 ms left them empty), and a table's
       cells take their final widths (on a Broadway display nobody watches,
       frames are slow, and that takes seconds). SHOWCASE_CAPTURE_WAIT
       sets the wait in milliseconds. */
    const char *wait = getenv("SHOWCASE_CAPTURE_WAIT");
    uint32_t ms = wait && atoi(wait) > 0 ? (uint32_t)atoi(wait) : 200;
    ui_check(mitsuami_set_timer(ms, false, capture_shown, NULL) != 0, "timer");
}

static void capture_shown(void *user)
{
    (void)user;
    char path[1024];
    snprintf(path, sizeof path, "%s/%02zu.png", capture.folder, capture.next - 1);
    MitsuamiStr p = mitsuami_str(path);
    ui_check(mitsuami_capture_png(shell.window, p, captured, NULL), "capture");
}

static void setup(void *user)
{
    (void)user;
    /* GTK sets the C library's locale from the environment, which gives
       printf a decimal comma in some languages; the pages format numbers as
       the Rust pages do, with a point. */
    setlocale(LC_NUMERIC, "C");
    const char *title = "mitsuami showcase";
#ifdef _WIN32
    /* NavigationView keeps its pane open from 1008 wide. */
    float width = 856;
#else
    float width = 760;
#endif
    shell.window = ui_node(mitsuami_create_window((const uint8_t *)title, strlen(title), width, 640), "window");
    shell.content = ui_column(SP_NONE);
    ui_check(mitsuami_set_grow(shell.content, 1), "grow");
    /* No least height: the page's scroll view would grow past the window
       instead of scrolling. */
    ui_check(mitsuami_set_min_size(shell.content, mitsuami_auto(), mitsuami_px(0)), "min size");
    shell.sidebar = make_sidebar();
    ui_add(shell.window, shell.sidebar, shell.content, 0);
    /* SHOWCASE_PAGE=<title>: start on that page. */
    size_t first = 0;
    const char *wanted = getenv("SHOWCASE_PAGE");
    for (size_t i = 0; wanted && example_at(i); i++)
        if (strcmp(example_at(i)->title, wanted) == 0)
            first = i;
    ui_set_index(shell.sidebar, (ptrdiff_t)first);
    show(first);
    capture.folder = getenv("SHOWCASE_CAPTURE");
    if (capture.folder) {
        for (size_t s = 0; s < UI_LEN(sections); s++)
            capture.count += sections[s].count;
        mitsuami_post(capture_next, NULL);
    }
}

int main(void)
{
    MitsuamiStr id = mitsuami_str("br.com.roboport.mitsuami.CShowcase");
    MitsuamiStr name = mitsuami_str("mitsuami C showcase");
    return mitsuami_run(id.ptr, id.len, name.ptr, name.len, setup, NULL) ? 0 : 1;
}
