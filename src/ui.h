/* Small helpers for the showcase, over libmitsuami's C helpers
   (mitsuami_helpers.h), which the pages use directly: nodes are made in
   their parent, top-down (mimiButton(row, "Save", on)), set with the
   typed setters (mimiSetLabel) and their events read with the casts
   (mimiEventAsClicked). What's here is the showcase's own: a handler per
   node, a page's state, and its page and section layout.

   Nothing here keeps state of its own: a page's state is a struct its
   page node owns, handed to its handlers as their `user`. */
#ifndef SHOWCASE_UI_H
#define SHOWCASE_UI_H

#include <mitsuami/mitsuami.h>
#include <mitsuami/mitsuami_helpers.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A platform spacing as a length: UI_SP(MD). */
#define UI_SP(token) mimiLengthSpacing(MIMI_SPACING_##token)
#define UI_PT(points) mimiLengthPoints(points)

/* An icon's name on this platform: an SF Symbol, a symbolic theme icon
   (GTK's), a Breeze icon (libmitsuami built for KDE), a Segoe Fluent
   Icons glyph. */
#if defined(__APPLE__)
#define UI_ICON(macos, gtk, kde, windows) (macos)
#elif defined(_WIN32)
#define UI_ICON(macos, gtk, kde, windows) (windows)
#elif defined(SHOWCASE_KDE)
#define UI_ICON(macos, gtk, kde, windows) (kde)
#else
#define UI_ICON(macos, gtk, kde, windows) (gtk)
#endif

#define UI_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* What hears a node's events, a timer's, a post's or a request's answer.
   `node` is the node the event is about, or MIMI_NULL_HANDLE. Cast the
   event with the helpers: mimiEventAsClicked(event). A node's handler
   hears nothing once the node is destroyed but its NODE_DESTROYED. */
typedef void (*UiHandler)(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event);

/* A handler and its `user`, as a node's userData:
   mimiButton(row, "Save", ui_on(saved, state)). Every node's userData in
   the showcase is one of these, or NULL; it's freed with the node. */
void* ui_on(UiHandler handler, void* user);
/* The `user` a ui_on was given, as a list's pfnBuildRow gets it. */
void* ui_user(void* on);

/* The instance's event callback, its userData a ui_on for the events
   that name no node and answer no request (INSTANCE_READY,
   LANGUAGE_CHANGED): passes each event to its handler. */
void ui_dispatch(const MimiEventDataBaseHeader* event, void* userData);
/* The debug messenger's callback: an error stops the showcase, as a page
   that can't be built is a bug in the page. */
void ui_message(MimiDebugMessageSeverityFlags severity,
                const MimiDebugMessengerCallbackData* data, void* userData);
/* Stops the showcase when a call fails, for the calls whose failure the
   messenger doesn't report. */
void ui_check(MimiResult result, const char* what);

/* Zeroed memory, or the showcase stops. */
void* ui_new(size_t size);
MimiInstance ui_instance(MimiNode node);
/* The window `node` is in. */
MimiNode ui_window(MimiNode node);
/* Whether `node` is still there. */
bool ui_alive(MimiNode node);

/* What's started for a node and answered later. Its handler hears it only
   while `owner` is still there: a page's handlers can't outlive its
   state. */
/* A request's userData: freed after its answer. */
void* ui_request(MimiNode owner, UiHandler handler, void* user);
/* Calls `handler` after this turn. */
void ui_post(MimiNode owner, UiHandler handler, void* user);
/* A timer: `handler` hears each TIMER_FIRED. A one-shot timer is let go
   once it fires, a repeating one when it's stopped or fires with its
   owner gone. */
typedef struct {
  MimiTimer timer;
  void* on;
} UiTimer;
UiTimer ui_timer(MimiNode owner, uint32_t ms, bool repeat, UiHandler handler,
                 void* user);
/* Stops a repeating timer, or a one-shot one that hasn't fired yet. Does
   nothing to one already stopped. */
void ui_timer_stop(UiTimer* timer);

/* The page's body, padded, its sections spaced as the Rust pages are. It
   owns `state` (from ui_new, or NULL): its handler `gone` (or NULL) hears
   its NODE_DESTROYED, to undo what the page set outside itself, and then
   `state` is freed. */
MimiNode ui_page(MimiNode parent, void* state, UiHandler gone);
/* A section of a page: a heading over its content. */
MimiNode ui_section(MimiNode page, const char* title);
MimiNode ui_column(MimiNode parent, MimiSpacing gap);
/* A row, its items centred across it. */
MimiNode ui_row(MimiNode parent, MimiSpacing gap);
/* A grid with `count` columns, each as wide as its widest cell. */
MimiNode ui_grid(MimiNode parent, uint32_t count, MimiSpacing column_gap,
                 MimiSpacing row_gap);
/* A form: labels as wide as the widest, then what they label, sharing the
   rest (`[max-content, 1fr]`, the Rust pages' playgrounds). */
MimiNode ui_form(MimiNode parent);
/* A section's heading, and the small print under an example. */
MimiNode ui_heading(MimiNode parent, const char* text);
MimiNode ui_caption(MimiNode parent, const char* text);

/* Platform settings past mitsuami's properties, through the
   MIMI_ROP_gtk_native extension's tweak, for the pages' "A platform
   option". They call GTK's own functions, found in the process: the
   showcase doesn't build against GTK. Elsewhere, and with the Qt build,
   they do nothing and give false. A tweak runs again after each property
   change: keep it idempotent. */
bool ui_gtk_add_class(MimiNode node, const char* css_class);
/* GTK's `function(widget, value)`, a setter taking an int, an enum or a
   gboolean: a page's `static const`, as the tweak keeps it. */
typedef struct {
  const char* function;
  int value;
} UiGtkInt;
bool ui_gtk_set_int(MimiNode node, const UiGtkInt* set);
/* A page's own tweak. */
bool ui_gtk_tweak(MimiNode node,
                  void (*tweak)(MimiNode node, void* widget, void* user),
                  void* user);
/* The other platforms' tweaks, as their extensions run them: on AppKit
   `native` is the node's NSView *, on Qt its QObject * (a Kirigami item).
   False where the library doesn't have the platform. */
bool ui_appkit_tweak(MimiNode node,
                     void (*tweak)(MimiNode node, void* native, void* user),
                     void* user);
bool ui_qt_tweak(MimiNode node,
                 void (*tweak)(MimiNode node, void* native, void* user),
                 void* user);
/* WinUI's: `native` is the node's UIElement (its IInspectable *). False on
   Win32's controls too: a library can have both, chosen as the app
   starts. */
bool ui_winui_tweak(MimiNode node,
                    void (*tweak)(MimiNode node, void* native, void* user),
                    void* user);
/* An option's caption on Windows where ui_winui_tweak gave false. */
const char* ui_no_winui(void);
/* GTK's function `name`, or NULL without GTK: for a page's own tweak. */
void* ui_gtk_function(const char* name);
/* The function `name` of an extension the instance enabled, or NULL. */
PFN_mimiVoidFunction ui_proc(MimiNode node, const char* name);

/* A number printf wrote, alone, with the locale's decimal separator
   written as a point, in place: as Rust's format! writes it whatever the
   locale. Gives `number`. (What GTK and mitsuami format follows the
   locale, as in Rust.) */
char* ui_point(char* number);
/* Cuts the Unicode white space off both ends of `text`, in place, as
   Rust's str::trim: the trimmed text starts at the pointer returned. */
char* ui_trim(char* text);
/* Splits comma-separated text into trimmed, non-empty options, in place:
   up to `max` of them into `out`. Returns how many. */
size_t ui_split(char* text, const char** out, size_t max);

#endif
