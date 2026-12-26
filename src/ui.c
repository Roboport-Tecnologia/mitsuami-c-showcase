#include "ui.h"

#include <locale.h>
#include <mitsuami/mitsuami_rop_appkit_native.h>
#include <mitsuami/mitsuami_rop_gtk_native.h>
#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__unix__) && !defined(__APPLE__)
#include <dlfcn.h>
#endif

void ui_message(MimiDebugMessageSeverityFlags severity,
                const MimiDebugMessengerCallbackData* data, void* userData) {
  (void)userData;
  if (data->nodeName)
    fprintf(stderr, "showcase: %s: %s (%s)\n", data->functionName,
            data->message, data->nodeName);
  else
    fprintf(stderr, "showcase: %s: %s\n", data->functionName, data->message);
  if (severity & MIMI_DEBUG_MESSAGE_SEVERITY_ERROR_BIT) abort();
}

void ui_check(MimiResult result, const char* what) {
  if (MIMI_SUCCEEDED(result)) return;
  char name[MIMI_MAX_RESULT_STRING_SIZE];
  mimiResultToString(result, name);
  fprintf(stderr, "showcase: %s: %s\n", what, name);
  abort();
}

void* ui_new(size_t size) {
  void* memory = calloc(1, size ? size : 1);
  if (!memory) abort();
  return memory;
}

MimiInstance ui_instance(MimiNode node) {
  MimiInstance instance = MIMI_NULL_HANDLE;
  ui_check(mimiGetNodeInstance(node, &instance), "instance");
  return instance;
}

MimiNode ui_window(MimiNode node) {
  for (;;) {
    MimiNode parent = MIMI_NULL_HANDLE;
    ui_check(mimiGetParent(node, &parent), "parent");
    if (parent == MIMI_NULL_HANDLE) return node;
    node = parent;
  }
}

bool ui_alive(MimiNode node) {
  return node != MIMI_NULL_HANDLE && mimiIsNodeValid(node);
}

typedef struct {
  UiHandler handler;
  void* user;
  /* What it's for, when it isn't a node's: it's heard only while this is
     there. */
  MimiNode owner;
  /* A one-shot timer's: let go once it fires. */
  bool once;
  /* A page's: `user` is freed with the node. */
  bool owns_user;
} UiOn;

static UiOn* on_new(MimiNode owner, UiHandler handler, void* user) {
  UiOn* on = ui_new(sizeof *on);
  on->handler = handler;
  on->user = user;
  on->owner = owner;
  return on;
}

void* ui_on(UiHandler handler, void* user) {
  return on_new(MIMI_NULL_HANDLE, handler, user);
}

void* ui_user(void* on) { return on ? ((UiOn*)on)->user : NULL; }

static void call(UiOn* on, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  if (!on || !on->handler) return;
  if (on->owner != MIMI_NULL_HANDLE && !ui_alive(on->owner)) return;
  on->handler(on->user, node, event);
}

static void forget(UiOn* on) {
  if (on && on->owns_user) free(on->user);
  free(on);
}

void ui_dispatch(const MimiEventDataBaseHeader* event, void* userData) {
  MimiEventDataNodeHeader node;
  MimiEventDataRequestHeader request;
  switch (event->type) {
    case MIMI_TYPE_EVENT_DATA_NODE_DESTROYED: {
      const MimiEventDataNodeDestroyed* gone = mimiEventAsNodeDestroyed(event);
      call(gone->nodeUserData, gone->node, event);
      forget(gone->nodeUserData);
      return;
    }
    case MIMI_TYPE_EVENT_DATA_TIMER_FIRED: {
      const MimiEventDataTimerFired* fired = mimiEventAsTimerFired(event);
      UiOn* on = fired->userData;
      if (!on) return;
      if (!on->once && ui_alive(on->owner)) {
        /* Its handler may stop it, and free `on`. */
        call(on, MIMI_NULL_HANDLE, event);
        return;
      }
      /* Let go first: a handler stopping it then finds it stopped. */
      mimiDestroyTimer(fired->timer);
      call(on, MIMI_NULL_HANDLE, event);
      forget(on);
      return;
    }
    case MIMI_TYPE_EVENT_DATA_POSTED: {
      UiOn* on = mimiEventAsPosted(event)->userData;
      call(on, MIMI_NULL_HANDLE, event);
      forget(on);
      return;
    }
    default:
      break;
  }
  if (mimiGetEventRequest(event, &request) == MIMI_SUCCESS &&
      request.request != MIMI_NULL_HANDLE) {
    call(request.userData, MIMI_NULL_HANDLE, event);
    forget(request.userData);
    return;
  }
  if (mimiGetEventNode(event, &node) == MIMI_SUCCESS &&
      node.node != MIMI_NULL_HANDLE) {
    /* What a node sent before it was destroyed may come after: its
       handler hears nothing more but its NODE_DESTROYED. */
    if (ui_alive(node.node)) call(node.nodeUserData, node.node, event);
    return;
  }
  call(userData, MIMI_NULL_HANDLE, event);
}

void* ui_request(MimiNode owner, UiHandler handler, void* user) {
  return on_new(owner, handler, user);
}

void ui_post(MimiNode owner, UiHandler handler, void* user) {
  UiOn* on = on_new(owner, handler, user);
  MimiResult result = mimiPostEvent(ui_instance(owner), on);
  if (MIMI_FAILED(result)) free(on);
  ui_check(result, "post");
}

UiTimer ui_timer(MimiNode owner, uint32_t ms, bool repeat, UiHandler handler,
                 void* user) {
  UiOn* on = on_new(owner, handler, user);
  on->once = !repeat;
  UiTimer timer = {MIMI_NULL_HANDLE, on};
  timer.timer = mimiTimer(ui_instance(owner), ms,
                          .flags = repeat ? MIMI_TIMER_CREATE_REPEAT_BIT : 0,
                          .userData = on);
  /* The messenger has said why, and stopped the showcase. */
  if (timer.timer == MIMI_NULL_HANDLE) abort();
  return timer;
}

void ui_timer_stop(UiTimer* timer) {
  if (!timer || timer->timer == MIMI_NULL_HANDLE) return;
  /* A one-shot timer that has fired let go of its UiOn as it fired; its
     handle no longer names it, and stopping it fails. */
  if (MIMI_SUCCEEDED(mimiDestroyTimer(timer->timer))) forget(timer->on);
  timer->timer = MIMI_NULL_HANDLE;
  timer->on = NULL;
}

MimiNode ui_page(MimiNode parent, void* state, UiHandler gone) {
  UiOn* on = on_new(MIMI_NULL_HANDLE, gone, state);
  on->owns_user = true;
  return mimiColumn(parent, on, .gap = UI_SP(XL),
                    .padding = mimiEdgesAll(UI_SP(XL)));
}

MimiNode ui_section(MimiNode page, const char* title) {
  MimiNode section = ui_column(page, MIMI_SPACING_MD);
  ui_heading(section, title);
  return section;
}

MimiNode ui_column(MimiNode parent, MimiSpacing gap) {
  return mimiColumn(parent, .gap = mimiLengthSpacing(gap));
}

MimiNode ui_row(MimiNode parent, MimiSpacing gap) {
  return mimiRow(parent, .gap = mimiLengthSpacing(gap),
                 .alignItems = MIMI_ALIGN_CENTER);
}

static const MimiLength max_content = {MIMI_LENGTH_UNIT_MAX_CONTENT, 0};

static MimiNode grid(MimiNode parent, const MimiTrack* tracks, uint32_t count,
                     MimiSpacing column_gap, MimiSpacing row_gap) {
  return mimiContainer(parent, .gridColumnCount = count, .gridColumns = tracks,
                       .rowGap = mimiLengthSpacing(row_gap),
                       .columnGap = mimiLengthSpacing(column_gap),
                       .alignItems = MIMI_ALIGN_CENTER);
}

MimiNode ui_grid(MimiNode parent, uint32_t count, MimiSpacing column_gap,
                 MimiSpacing row_gap) {
  MimiTrack tracks[16];
  if (count > UI_LEN(tracks)) count = UI_LEN(tracks);
  for (uint32_t i = 0; i < count; i++) {
    tracks[i].min = max_content;
    tracks[i].max = max_content;
  }
  return grid(parent, tracks, count, column_gap, row_gap);
}

MimiNode ui_form(MimiNode parent) {
  MimiTrack tracks[2];
  tracks[0].min = max_content;
  tracks[0].max = max_content;
  tracks[1].min = mimiLengthFr(1);
  tracks[1].max = mimiLengthFr(1);
  return grid(parent, tracks, 2, MIMI_SPACING_MD, MIMI_SPACING_SM);
}

MimiNode ui_heading(MimiNode parent, const char* text) {
  MimiNode node = mimiText(parent, text);
  mimiSetTextStyle(node, MIMI_TEXT_STYLE_HEADLINE);
  return node;
}

MimiNode ui_caption(MimiNode parent, const char* text) {
  MimiNode node = mimiText(parent, text);
  mimiSetTextStyle(node, MIMI_TEXT_STYLE_CAPTION);
  return node;
}

/* The length of the Unicode White_Space character at `s`, or 0, as
   Rust's char::is_whitespace has them. */
static size_t space_at(const char* s) {
  const unsigned char* u = (const unsigned char*)s;
  if (*u == ' ' || (*u >= '\t' && *u <= '\r')) return 1;
  if (u[0] == 0xC2 && (u[1] == 0x85 || u[1] == 0xA0)) return 2;
  if (u[0] == 0xE1 && u[1] == 0x9A && u[2] == 0x80) return 3;
  if (u[0] == 0xE2 && u[1] == 0x80 &&
      ((u[2] >= 0x80 && u[2] <= 0x8A) || u[2] == 0xA8 || u[2] == 0xA9 ||
       u[2] == 0xAF))
    return 3;
  if (u[0] == 0xE2 && u[1] == 0x81 && u[2] == 0x9F) return 3;
  if (u[0] == 0xE3 && u[1] == 0x80 && u[2] == 0x80) return 3;
  return 0;
}

char* ui_point(char* number) {
  const char* separator = localeconv()->decimal_point;
  size_t n = strlen(separator);
  char* at = n ? strstr(number, separator) : NULL;
  if (at && !(n == 1 && *at == '.')) {
    *at = '.';
    memmove(at + 1, at + n, strlen(at + n) + 1);
  }
  return number;
}

char* ui_trim(char* text) {
  for (size_t n; (n = space_at(text)) != 0;) text += n;
  char* end = text;
  for (char* p = text; *p;) {
    size_t n = space_at(p);
    if (n) {
      p += n;
    } else {
      p++;
      while (((unsigned char)*p & 0xC0) == 0x80) p++;
      end = p;
    }
  }
  *end = '\0';
  return text;
}

size_t ui_split(char* text, const char** out, size_t max) {
  size_t n = 0;
  for (char* part = text; part && n < max;) {
    char* comma = strchr(part, ',');
    if (comma) *comma = '\0';
    part = ui_trim(part);
    if (*part) out[n++] = part;
    part = comma ? comma + 1 : NULL;
  }
  return n;
}

PFN_mimiVoidFunction ui_proc(MimiNode node, const char* name) {
  PFN_mimiVoidFunction function = NULL;
  if (MIMI_FAILED(mimiGetInstanceProcAddr(ui_instance(node), name, &function)))
    return NULL;
  return function;
}

void* ui_gtk_function(const char* name) {
#if defined(__unix__) && !defined(__APPLE__)
  /* The process's own handle: its symbols stay as long as the process. */
  void* process = dlopen(NULL, RTLD_LAZY);
  if (!process) return NULL;
  void* function = dlsym(process, name);
  dlclose(process);
  return function;
#else
  (void)name;
  return NULL;
#endif
}

bool ui_gtk_tweak(MimiNode node,
                  void (*tweak)(MimiNode node, void* widget, void* user),
                  void* user) {
  PFN_mimiSetGtkTweakROP set =
      (PFN_mimiSetGtkTweakROP)ui_proc(node, "mimiSetGtkTweakROP");
  if (!set || !ui_gtk_function("gtk_widget_get_type")) return false;
  ui_check(set(node, tweak, user), "native tweak");
  return true;
}

bool ui_appkit_tweak(MimiNode node,
                     void (*tweak)(MimiNode node, void* native, void* user),
                     void* user) {
  PFN_mimiSetAppKitTweakROP set =
      (PFN_mimiSetAppKitTweakROP)ui_proc(node, "mimiSetAppKitTweakROP");
  if (!set) return false;
  ui_check(set(node, tweak, user), "native tweak");
  return true;
}

bool ui_qt_tweak(MimiNode node,
                 void (*tweak)(MimiNode node, void* native, void* user),
                 void* user) {
  PFN_mimiSetQtTweakROP set =
      (PFN_mimiSetQtTweakROP)ui_proc(node, "mimiSetQtTweakROP");
  if (!set) return false;
  ui_check(set(node, tweak, user), "native tweak");
  return true;
}

bool ui_winui_tweak(MimiNode node,
                    void (*tweak)(MimiNode node, void* native, void* user),
                    void* user) {
  PFN_mimiSetWinUiTweakROP set =
      (PFN_mimiSetWinUiTweakROP)ui_proc(node, "mimiSetWinUiTweakROP");
  if (!set || mimiGetToolkit() != MIMI_TOOLKIT_WINUI) return false;
  ui_check(set(node, tweak, user), "native tweak");
  return true;
}

const char* ui_no_winui(void) {
  return mimiGetToolkit() == MIMI_TOOLKIT_WIN32
             ? "Win32: no option shown here yet."
             : "This port doesn't set it here.";
}

static void add_class(MimiNode node, void* widget, void* user) {
  (void)node;
  void (*add)(void*, const char*);
  *(void**)&add = ui_gtk_function("gtk_widget_add_css_class");
  if (add) add(widget, user);
}

bool ui_gtk_add_class(MimiNode node, const char* css_class) {
  if (!ui_gtk_function("gtk_widget_add_css_class")) return false;
  return ui_gtk_tweak(node, add_class, (void*)css_class);
}

static void set_int(MimiNode node, void* widget, void* user) {
  (void)node;
  const UiGtkInt* set = user;
  void (*function)(void*, int);
  *(void**)&function = ui_gtk_function(set->function);
  if (function) function(widget, set->value);
}

bool ui_gtk_set_int(MimiNode node, const UiGtkInt* set) {
  if (!ui_gtk_function(set->function)) return false;
  return ui_gtk_tweak(node, set_int, (void*)set);
}
