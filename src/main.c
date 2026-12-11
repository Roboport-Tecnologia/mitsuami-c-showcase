/* Every example in one window, as mitsuami's Rust showcase
   (examples/showcase) has them: the window's sidebar lists the examples,
   and the page chosen beside it is built from C. Leaving a page destroys
   it, and the page keeps nothing once it's gone.

   Pages not ported yet say what the C ABI still lacks for them. */

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

typedef struct {
    const char *title;
    page_fn build;
    /* Why it isn't built yet, while `build` is NULL. */
    const char *missing;
} Example;

typedef struct {
    const char *title;
    const Example *examples;
    size_t count;
} Section;

static const Example controls[] = {
    {"Button", page_button, NULL},
    {"Checkbox", page_checkbox, NULL},
    {"Switch", page_switch, NULL},
    {"Slider", page_slider, NULL},
    {"Number input", page_number_input, NULL},
    {"Colour well", page_color_well, NULL},
    {"Select", page_select, NULL},
    {"Radio group", page_radio_group, NULL},
    {"Menu button", page_menu_button, NULL},
    {"Split button", page_split_button, NULL},
};

static const Example text[] = {
    {"Text", page_text, NULL},
    {"Text input", page_text_input, NULL},
    {"Password input", page_password_input, NULL},
    {"Search input", page_search_input, NULL},
    {"Text area", page_text_area, NULL},
    {"Languages", NULL, "localization (Fluent sources, the app's language)"},
};

static const Example images[] = {
    {"Icon", page_icon, NULL},
    {"Image", page_image, NULL},
    {"Progress", page_progress, NULL},
    {"Spinner", page_spinner, NULL},
    {"GPU surface", NULL, "GPU surfaces (their raw window handles, input and resizing)"},
};

static const Example containers[] = {
    {"Group", page_group, NULL},
    {"Separator", page_separator, NULL},
    {"List", page_list, NULL},
    {"Moving rows", NULL, "not ported yet"},
    {"Table", page_table, NULL},
    {"Tree", NULL, "not ported yet"},
    {"Scroll view", page_scroll_view, NULL},
    {"Split", page_split, NULL},
    {"Tabs", page_tabs, NULL},
    {"Document tabs", NULL, "not ported yet"},
    {"Measurements", NULL, "a node's size as it changes (use_size)"},
};

static const Example windows[] = {
    {"Toolbar", NULL, "the window's toolbar (ToolbarItem)"},
    {"Menus", NULL, "not ported yet"},
    {"Context menu", page_context_menu, NULL},
    {"Popover", page_popover, NULL},
    {"Tooltip", page_tooltip, NULL},
    {"Hover", page_hover, NULL},
    {"Windows", NULL, "the window's props (full screen, maximized, resizable, frame)"},
};

static const Example keyboard[] = {
    {"Keys", NULL, "not ported yet"},
    {"Shortcuts", NULL, "not ported yet"},
    {"Focus", NULL, "focusing a node, and selecting its text"},
};

static const Example files[] = {
    {"File icon", page_file_icon, NULL},
    {"Trash", NULL, "moving files to the trash"},
    {"Open in another app", page_launch, NULL},
    {"Dragging files out", NULL, "dragging rows out as files (RowFiles)"},
    {"File drop", page_file_drop, NULL},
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

static uint32_t placeholder(const Example *example)
{
    uint32_t page = ui_page();
    char why[256];
    snprintf(why, sizeof why, "Not in the C showcase yet: it needs %s in the C ABI.", example->missing);
    if (strcmp(example->missing, "not ported yet") == 0)
        snprintf(why, sizeof why, "Not ported to C yet.");
    ui_add(page, ui_styled(example->title, 1), ui_text(why), 0);
    return page;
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
    ui_add(body, example->build ? example->build() : placeholder(example), 0);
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
    size_t index = capture.next++;
    show(index);
    char path[1024];
    snprintf(path, sizeof path, "%s/%02zu.png", capture.folder, index);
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
    ui_add(shell.window, make_sidebar(), shell.content, 0);
    show(0);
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
