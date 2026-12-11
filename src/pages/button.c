/* Button, as mitsuami's examples/button.rs:
   - every role in every style, and disabled;
   - a playground: pick the role, style, label and whether it's enabled;
   - a suggested action, prominent but not taking Return;
   - toggle buttons, which stay pressed until clicked again;
   - icons in colours of their own, as a bookmark picker has them: only the
     icon takes the colour, the caption and bezel stay the platform's.
   - a raw platform setting, past the semantic props, through
     mitsuami_set_native_tweak: GTK's circular style class, AppKit's large
     control size. */

#include <stdio.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#elif defined(__unix__)
#include <dlfcn.h>
#endif

#include "pages.h"
#include "ui.h"

static const char *const roles[] = {"Normal", "Default", "Cancel", "Destructive"};
static const char *const styles[] = {"Automatic", "Bordered", "Borderless", "Prominent"};

static uint32_t in_row(uint32_t child)
{
    uint32_t row = ui_row(SP_NONE);
    ui_add(row, child, 0);
    return row;
}

/* A row per role, a column per style, and the same disabled. */
static uint32_t gallery(void)
{
    uint32_t section = ui_section("Roles and styles");
    uint32_t grid = ui_grid(4, SP_LG, SP_SM);
    const char *headers[] = {"", "Bordered", "Borderless", "Disabled"};
    for (size_t i = 0; i < UI_LEN(headers); i++)
        ui_add(grid, ui_text(headers[i]), 0);
    for (uint32_t role = 0; role < UI_LEN(roles); role++) {
        uint32_t bordered = ui_button(roles[role], NULL, NULL);
        ui_set_enum(bordered, MITSUAMI_ENUM_PROP_BUTTON_ROLE, role);
        uint32_t borderless = ui_button(roles[role], NULL, NULL);
        ui_set_enum(borderless, MITSUAMI_ENUM_PROP_BUTTON_ROLE, role);
        ui_set_enum(borderless, MITSUAMI_ENUM_PROP_BUTTON_STYLE, 2);
        uint32_t disabled = ui_button(roles[role], NULL, NULL);
        ui_set_enum(disabled, MITSUAMI_ENUM_PROP_BUTTON_ROLE, role);
        ui_set_bool(disabled, MITSUAMI_BOOL_PROP_ENABLED, false);
        ui_add(grid, ui_text(roles[role]), in_row(bordered), in_row(borderless), in_row(disabled), 0);
    }
    ui_add(section, grid, 0);
    return section;
}

static struct {
    uint32_t button, clicks_text;
    unsigned clicks;
} play;

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    char text[256];
    switch ((uintptr_t)user) {
    case 0: /* role */
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_enum(play.button, MITSUAMI_ENUM_PROP_BUTTON_ROLE, (uint32_t)event->index);
        break;
    case 1: /* style */
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_enum(play.button, MITSUAMI_ENUM_PROP_BUTTON_STYLE, (uint32_t)event->index);
        break;
    case 2: /* label */
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_text(play.button, MITSUAMI_TEXT_PROP_LABEL, ui_event_text(event, text, sizeof text));
        break;
    case 3: /* enabled */
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_bool(play.button, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    case 4: /* the button */
        if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
            break;
        play.clicks++;
        if (play.clicks == 1)
            snprintf(text, sizeof text, "Clicked once");
        else
            snprintf(text, sizeof text, "Clicked %u times", play.clicks);
        ui_set_text(play.clicks_text, MITSUAMI_TEXT_PROP_TEXT, text);
        break;
    }
}

/* One button, and its props to change. */
static uint32_t playground(void)
{
    play.clicks = 0;
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();

    uint32_t role = ui_select("Role", roles, UI_LEN(roles), 1);
    ui_on(role, play_event, (void *)0);
    uint32_t style = ui_select("Style", styles, UI_LEN(styles), 0);
    ui_on(style, play_event, (void *)1);
    uint32_t label = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(label, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Label");
    ui_set_text(label, MITSUAMI_TEXT_PROP_VALUE, "Save");
    ui_on(label, play_event, (void *)2);
    uint32_t enabled = ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled");
    ui_set_bool(enabled, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(enabled, play_event, (void *)3);
    ui_add(form, ui_text("Role"), in_row(role), ui_text("Style"), in_row(style), ui_text("Label"), label,
           ui_text("Enabled"), enabled, 0);

    play.button = ui_button("Save", play_event, (void *)4);
    ui_set_enum(play.button, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    play.clicks_text = ui_text("Not clicked yet");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, play.button, play.clicks_text, 0);
    ui_add(section, form, row, 0);
    return section;
}

static uint32_t done_text;

static void did(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CLICK)
        ui_set_text(done_text, MITSUAMI_TEXT_PROP_TEXT, user);
}

/* The action a view suggests among others, in the accent fill, as a Git
   client's Commit: unlike a default button, it doesn't take Return. */
static uint32_t suggested(void)
{
    uint32_t section = ui_section("A suggested action");
    uint32_t row = ui_row(SP_MD);
    uint32_t commit = ui_button("Commit", did, (void *)"Committed");
    ui_set_enum(commit, MITSUAMI_ENUM_PROP_BUTTON_STYLE, 3);
    done_text = ui_text("Nothing done yet");
    ui_add(row, ui_button("Stash", did, (void *)"Stashed"), commit, done_text, 0);
    ui_add(section, row, 0);
    return section;
}

static struct {
    bool bold, italic;
    uint32_t bold_buttons[2], italic_button, text;
} toggle;

static void show_toggles(void)
{
    static const char *const names[] = {"Plain", "Italic", "Bold", "Bold and italic"};
    for (size_t i = 0; i < 2; i++)
        ui_set_bool(toggle.bold_buttons[i], MITSUAMI_BOOL_PROP_CHECKED, toggle.bold);
    ui_set_bool(toggle.italic_button, MITSUAMI_BOOL_PROP_CHECKED, toggle.italic);
    ui_set_text(toggle.text, MITSUAMI_TEXT_PROP_TEXT, names[toggle.bold * 2 + toggle.italic]);
}

static void toggled(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    *(bool *)user = event->flag;
    show_toggles();
}

/* Buttons that stay pressed, bordered and borderless, one with only an
   icon, as a text editor's formatting bar has them. */
static uint32_t toggles(void)
{
    toggle.bold = true;
    toggle.italic = false;
    uint32_t section = ui_section("Toggle buttons");
    uint32_t row = ui_row(SP_MD);
    toggle.bold_buttons[0] = ui_labelled(MITSUAMI_KIND_TOGGLE_BUTTON, "Bold");
    toggle.italic_button = ui_labelled(MITSUAMI_KIND_TOGGLE_BUTTON, "Italic");
    ui_set_text(toggle.italic_button, MITSUAMI_TEXT_PROP_ICON,
                UI_ICON("italic", "format-text-italic-symbolic", "\xEE\xA3\x9B"));
    ui_set_bool(toggle.italic_button, MITSUAMI_BOOL_PROP_ICON_ONLY, true);
    toggle.bold_buttons[1] = ui_labelled(MITSUAMI_KIND_TOGGLE_BUTTON, "Bold");
    ui_set_enum(toggle.bold_buttons[1], MITSUAMI_ENUM_PROP_BUTTON_STYLE, 2);
    ui_on(toggle.bold_buttons[0], toggled, &toggle.bold);
    ui_on(toggle.bold_buttons[1], toggled, &toggle.bold);
    ui_on(toggle.italic_button, toggled, &toggle.italic);
    toggle.text = ui_text("");
    show_toggles();
    ui_add(row, toggle.bold_buttons[0], toggle.italic_button, toggle.bold_buttons[1], toggle.text, 0);
    ui_add(section, row, 0);
    return section;
}

#define BOOKMARK UI_ICON("bookmark.fill", "user-bookmarks-symbolic", "\xEE\xA2\xA4")

static uint32_t picked_text;

static void picked(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    char text[64];
    snprintf(text, sizeof text, "Bookmark: %s", (const char *)user);
    ui_set_text(picked_text, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void icon_color(uint32_t id, uint32_t rgb)
{
    ui_check(mitsuami_set_color(id, MITSUAMI_COLOR_PROP_TEXT_COLOR, 9, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8),
                                (uint8_t)rgb, 255),
             "colour");
}

/* A bookmark per colour, as a Git client's bookmark picker: the icon takes
   the colour, the rest of the button stays the platform's. */
static uint32_t icon_colors(void)
{
    static const struct {
        const char *name;
        uint32_t rgb;
    } colors[] = {{"Red", 0xe63c3c}, {"Orange", 0xf0961e}, {"Green", 0x32aa50}, {"Blue", 0x3278e6}};
    uint32_t section = ui_section("Icon colours");
    uint32_t row = ui_row(SP_SM);
    for (size_t i = 0; i < UI_LEN(colors); i++) {
        uint32_t button = ui_button(colors[i].name, picked, (void *)colors[i].name);
        ui_set_text(button, MITSUAMI_TEXT_PROP_ICON, BOOKMARK);
        ui_set_bool(button, MITSUAMI_BOOL_PROP_ICON_ONLY, true);
        ui_set_enum(button, MITSUAMI_ENUM_PROP_BUTTON_STYLE, 2);
        icon_color(button, colors[i].rgb);
        ui_add(row, button, 0);
    }
    picked_text = ui_text("Bookmark: None");
    ui_add(row, picked_text, 0);
    uint32_t starred = ui_labelled(MITSUAMI_KIND_TOGGLE_BUTTON, "Bookmarked");
    ui_set_text(starred, MITSUAMI_TEXT_PROP_ICON, BOOKMARK);
    ui_set_bool(starred, MITSUAMI_BOOL_PROP_CHECKED, true);
    icon_color(starred, 0xf0961e);
    uint32_t starred_row = ui_row(SP_MD);
    ui_add(starred_row, starred, 0);
    ui_add(section, row, starred_row, 0);
    return section;
}

/* The platform's own setting for a button, past what mitsuami's props
   say. It runs after the button's other props and again when they
   change, so it has to be idempotent. */
#if defined(__APPLE__)
static void tweak(void *user, void *native)
{
    (void)user;
    /* NSControlSizeLarge: as macOS has buttons in sheets and onboarding. */
    ((void (*)(void *, SEL, unsigned long))objc_msgSend)(native, sel_registerName("setControlSize:"), 3);
}
static const char *const about =
    "AppKit: controlSize large makes a larger button, as macOS uses in sheets and onboarding.";
#elif defined(__unix__)
/* The showcase doesn't build against GTK: it finds GTK's function in the
   process, where libmitsuami loaded it. With the Qt build it isn't there,
   and the tweak does nothing. */
static void tweak(void *user, void *native)
{
    (void)user;
    static void (*add_css_class)(void *, const char *);
    static bool looked;
    if (!looked) {
        looked = true;
        void *process = dlopen(NULL, RTLD_LAZY);
        if (process)
            *(void **)&add_css_class = dlsym(process, "gtk_widget_add_css_class");
    }
    if (add_css_class)
        add_css_class(native, "circular");
}
static const char *const about = "GTK: the circular style class rounds the button's ends.";
#else
static void tweak(void *user, void *native)
{
    (void)user;
    (void)native;
}
static const char *const about =
    "WinUI's CornerRadius takes COM calls this C port doesn't make: both buttons look the same here.";
#endif

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_MD);
    uint32_t plain = ui_button("Default", NULL, NULL);
    ui_set_enum(plain, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    uint32_t tweaked = ui_button("Tweaked", NULL, NULL);
    ui_set_enum(tweaked, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    ui_check(mitsuami_set_native_tweak(tweaked, tweak, NULL), "native tweak");
    ui_add(row, plain, tweaked, 0);
    ui_add(section, row, ui_caption(about), 0);
    return section;
}

uint32_t page_button(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), suggested(), toggles(), icon_colors(), platform_option(), 0);
    return page;
}
