/* Every example in one window, as mitsuami's Rust showcase
   (examples/showcase) has them: the window's sidebar lists the examples,
   and the page chosen beside it is built from C. Leaving a page destroys
   it, and the page keeps nothing once it's gone. */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#include <mitsuami/mitsuami_rop_winui_native.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

typedef struct {
  const char* title;
  page_fn build;
} Example;

typedef struct {
  const char* title;
  const Example* examples;
  size_t count;
} Section;

/* The sidebar, one example a line. */
// clang-format off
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
    {"Grid", page_grid},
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

// clang-format on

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

struct Showcase {
  MimiNode window;
  /* The window's content, beside the sidebar: it holds the page. */
  MimiNode content;
  /* The scroll view the shown page is in, and its content, at least as
     tall as it: pages that fill their window fill it, and scroll once
     they need more. */
  MimiNode shown, body;
  MimiNode sidebar;
  /* The shown page's listener. */
  UiHandler listener;
  void* listener_user;
  /* SHOWCASE_CAPTURE=<folder>: shows each page in turn, captures the
     window to <folder>/NN.png, and closes it: a look at every page
     without clicking through them. */
  const char* capture;
#if defined(_WIN32)
  /* For the sidebar's tweak, which may make no other mimi call. */
  PFN_mimiSetWinUiPropertyROP set_winui;
#endif
  size_t next, count;
  unsigned retries;
};

static const Example* example_at(size_t index) {
  for (size_t s = 0; s < UI_LEN(sections); s++) {
    if (index < sections[s].count) return &sections[s].examples[index];
    index -= sections[s].count;
  }
  return NULL;
}

MimiNode showcase_window(const Showcase* app) { return app->window; }

void showcase_listen(Showcase* app, UiHandler handler, void* user) {
  app->listener = handler;
  app->listener_user = user;
}

typedef struct {
  Showcase* app;
  const Example* example;
} Showing;

static void shown_resized(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  Showcase* app = user;
  const MimiEventDataNodeResized* resized = mimiEventAsNodeResized(event);
  if (!resized || node != app->shown) return;
  MimiLayoutInfo layout = {.type = MIMI_TYPE_LAYOUT_INFO,
                           .mask = MIMI_LAYOUT_MIN_HEIGHT_BIT,
                           .minHeight = UI_PT(resized->size.height)};
  mimiSetLayout(app->body, &layout);
}

static void build(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Showing* showing = user;
  Showcase* app = showing->app;
  app->shown = mimiScrollView(app->content, .content = &app->body, .grow = 1,
                              .userData = ui_on(shown_resized, app));
  mimiSetReportsSize(app->shown, MIMI_TRUE);
  showing->example->build(app, app->body);
  free(showing);
}

/* The page shown goes first, and the next is built after this turn, once
   the page gone has heard its NODE_DESTROYED: what it undoes outside
   itself (a menu bar) is undone before the next page sets its own. */
static void show(Showcase* app, size_t index) {
  const Example* example = example_at(index);
  if (!example) return;
  showcase_listen(app, NULL, NULL);
  if (app->shown) ui_check(mimiDestroyNode(app->shown), "destroy the page");
  app->shown = app->body = MIMI_NULL_HANDLE;
  Showing* showing = ui_new(sizeof *showing);
  showing->app = app;
  showing->example = example;
  ui_post(app->content, build, showing);
}

static void forward(Showcase* app, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  /* Not once the page is going, as it does with the window: its state
     may be freed already. */
  if (app->listener && ui_alive(app->shown))
    app->listener(app->listener_user, node, event);
}

static void sidebar_event(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) show(user, chosen->index);
}

static void window_event(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  forward(user, node, event);
}

#if defined(__APPLE__)
/* Wider than AppKit's narrowest sidebar (140), which a window this size
   gets. The split view is the window's, which the table is in once the
   window takes it. */
static void sidebar_tweak(MimiNode node, void* table, void* user) {
  (void)node;
  (void)user;
  id (*send)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
  id window = send((id)table, sel_registerName("window"));
  id split =
      window ? send(window, sel_registerName("contentViewController")) : nil;
  if (!split || !((BOOL (*)(id, SEL, Class))objc_msgSend)(
                    split, sel_registerName("isKindOfClass:"),
                    objc_getClass("NSSplitViewController")))
    return;
  id items = send(split, sel_registerName("splitViewItems"));
  id item = items ? send(items, sel_registerName("firstObject")) : nil;
  if (item)
    ((void (*)(id, SEL, double))objc_msgSend)(
        item, sel_registerName("setMinimumThickness:"), 184.0);
}
#endif

#if defined(_WIN32)
/* 70% of NavigationView's default pane (320): the examples' titles are
   short. */
static void sidebar_winui(MimiNode node, void* view, void* user) {
  (void)node;
  const Showcase* app = user;
  ui_check(app->set_winui(view, "OpenPaneLength", "224"), "pane length");
}
#endif

static void make_sidebar(Showcase* app) {
  MimiSidebarItem items[64];
  MimiSidebarSection out[UI_LEN(sections)];
  size_t n = 0;
  for (size_t s = 0; s < UI_LEN(sections); s++) {
    out[s] = MIMI_SIDEBAR_SECTION(sections[s].title, &items[n],
                                  (uint32_t)sections[s].count);
    for (size_t i = 0; i < sections[s].count; i++, n++)
      items[n] = MIMI_SIDEBAR_ITEM(sections[s].examples[i].title);
  }
  app->sidebar = mimiSidebar(app->window, ui_on(sidebar_event, app));
  mimiSetSidebarSections(app->sidebar, UI_LEN(out), out);
#if defined(__APPLE__)
  ui_appkit_tweak(app->sidebar, sidebar_tweak, NULL);
#endif
#if defined(_WIN32)
  app->set_winui = (PFN_mimiSetWinUiPropertyROP)ui_proc(
      app->sidebar, "mimiSetWinUiPropertyROP");
  if (app->set_winui) ui_winui_tweak(app->sidebar, sidebar_winui, app);
#endif
}

static void capture_next(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event);
static void capture_shown(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event);

static void captured(void* user, MimiNode node,
                     const MimiEventDataBaseHeader* event) {
  (void)node;
  Showcase* app = user;
  const MimiEventDataRequestFinished* finished =
      mimiEventAsRequestFinished(event);
  bool ok = finished && finished->outcome == MIMI_REQUEST_OUTCOME_COMPLETED;
  /* The first one fails until the window has been shown: try again. */
  if (!ok && app->next == 1 && app->retries++ < 100)
    app->next = 0;
  else if (!ok)
    fprintf(stderr, "showcase: capturing page %zu failed\n", app->next - 1);
  /* After this turn, so the next page is laid out before it's drawn. */
  ui_post(app->window, capture_next, app);
}

static void capture_next(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Showcase* app = user;
  if (app->next == app->count) {
    ui_check(mimiDestroyNode(app->window), "close");
    return;
  }
  show(app, app->next++);
  /* A page settles over frames after it's shown: Qt lays it out and
     makes lists' and trees' rows (50 ms left them empty), and a table's
     cells take their final widths (on a Broadway display nobody watches,
     frames are slow, and that takes seconds). SHOWCASE_CAPTURE_WAIT
     sets the wait in milliseconds. */
  const char* wait = getenv("SHOWCASE_CAPTURE_WAIT");
  uint32_t ms = wait && atoi(wait) > 0 ? (uint32_t)atoi(wait) : 200;
  ui_timer(app->window, ms, false, capture_shown, app);
}

static void capture_shown(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Showcase* app = user;
  char path[1024];
  snprintf(path, sizeof path, "%s/%02zu.png", app->capture, app->next - 1);
  ui_check(mimiCaptureWindow(app->window, path,
                             ui_request(app->window, captured, app), NULL),
           "capture");
}

static void setup(Showcase* app, MimiInstance instance) {
#ifdef _WIN32
  /* NavigationView keeps its pane open from 1008 wide. */
  float width = 856;
#else
  float width = 760;
#endif
  app->window =
      mimiWindow(instance, "mitsuami showcase",
                 .flags = MIMI_WINDOW_CREATE_DESTROY_ON_CLOSE_BIT,
                 .userData = ui_on(window_event, app), .size = {width, 640},
                 .sizing = MIMI_WINDOW_SIZING_FIXED);
  make_sidebar(app);
  /* No least height: the page's scroll view would grow past the window
     instead of scrolling. */
  app->content = mimiColumn(app->window, .grow = 1, .minHeight = UI_PT(0));
  /* SHOWCASE_PAGE=<title>: start on that page. */
  size_t first = 0;
  const char* wanted = getenv("SHOWCASE_PAGE");
  for (size_t i = 0; wanted && example_at(i); i++)
    if (strcmp(example_at(i)->title, wanted) == 0) first = i;
  mimiSetSelected(app->sidebar, (int32_t)first);
  app->capture = getenv("SHOWCASE_CAPTURE");
  if (app->capture) {
    for (size_t s = 0; s < UI_LEN(sections); s++)
      app->count += sections[s].count;
    ui_post(app->window, capture_next, app);
  } else {
    show(app, first);
  }
}

/* The instance's events that name no node. */
static void app_event(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  Showcase* app = user;
  const MimiEventDataInstanceReady* ready = mimiEventAsInstanceReady(event);
  if (ready)
    setup(app, ready->instance);
  else
    forward(app, node, event);
}

int main(void) {
  Showcase app = {0};
  /* Every extension the library has: the platform's native tweaks and
     views, its GPU surfaces' handles, extras' widgets. */
  MimiExtensionProperties extensions[32];
  uint32_t count = UI_LEN(extensions);
  for (uint32_t i = 0; i < count; i++)
    extensions[i] =
        (MimiExtensionProperties){.type = MIMI_TYPE_EXTENSION_PROPERTIES};
  if (MIMI_FAILED(
          mimiEnumerateInstanceExtensionProperties(count, &count, extensions)))
    count = 0;
  const char* names[UI_LEN(extensions)];
  for (uint32_t i = 0; i < count; i++) names[i] = extensions[i].extensionName;

  MimiDebugMessengerCreateInfo messenger = {
      .type = MIMI_TYPE_DEBUG_MESSENGER_CREATE_INFO,
      .messageSeverities = MIMI_DEBUG_MESSAGE_SEVERITY_WARNING_BIT |
                           MIMI_DEBUG_MESSAGE_SEVERITY_ERROR_BIT,
      .pfnUserCallback = ui_message,
  };
  /* A library can have both of a platform's toolkits and choose as the app
     starts. On Linux the pages' icons and options are chosen as they're
     compiled, so only that toolkit will do. */
  MimiToolkitSelectionInfo toolkits = {
      .type = MIMI_TYPE_TOOLKIT_SELECTION_INFO,
      .next = &messenger,
      .allowedToolkits = MIMI_TOOLKIT_APPKIT_BIT | MIMI_TOOLKIT_WINUI_BIT |
                         MIMI_TOOLKIT_WIN32_BIT |
#if defined(SHOWCASE_KDE)
                         MIMI_TOOLKIT_QT_BIT,
#else
                         MIMI_TOOLKIT_GTK_BIT,
#endif
  };
  MimiInstanceCreateInfo info = {
      .type = MIMI_TYPE_INSTANCE_CREATE_INFO,
      .next = &toolkits,
      .applicationInfo = {.id = "br.com.roboport.mitsuami.CShowcase",
                          .name = "mitsuami C showcase",
                          .apiVersion = MIMI_CURRENT_API_VERSION},
      .enabledExtensionCount = count,
      .enabledExtensionNames = names,
      .pfnEventCallback = ui_dispatch,
      .userData = ui_on(app_event, &app),
  };
  MimiInstance instance = MIMI_NULL_HANDLE;
  MimiResult result = mimiCreateInstance(&info, &instance);
  if (MIMI_SUCCEEDED(result)) result = mimiRunInstance(instance);
  mimiDestroyInstance(instance);
  free((void*)info.userData);
  if (MIMI_FAILED(result)) {
    char name[MIMI_MAX_RESULT_STRING_SIZE];
    mimiResultToString(result, name);
    fprintf(stderr, "showcase: %s\n", name);
    return 1;
  }
  return 0;
}
