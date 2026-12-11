/* Search input, as mitsuami's examples/search_input.rs:
   - a list of fruit, filtered as the platform asks for searches;
   - suggestions: fruit starting with what's typed, in a list under the
     field, each with its colour on a second line;
   - Open Quickly, as Xcode's: the field takes the arrows and Return before
     its own editing, to move through the fruit listed beside it;
   - a playground: what's typed next to what was searched for, with
     switches to search only on Return and to turn the field off.
   - a raw platform setting: GTK's search delay. */

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static const char *const fruit[] = {"Apple", "Apricot", "Banana", "Blackberry", "Cherry", "Grape",
                                    "Lemon", "Mango",   "Orange", "Peach",      "Pear",   "Plum"};
#define FRUIT UI_LEN(fruit)

/* Case-insensitive, for ASCII: the fruit are. */
static bool contains(const char *haystack, const char *needle, bool at_start)
{
    size_t n = strlen(needle), h = strlen(haystack);
    for (size_t at = 0; at + n <= h; at++) {
        size_t i = 0;
        while (i < n && tolower((unsigned char)haystack[at + i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == n)
            return true;
        if (at_start)
            break;
    }
    return false;
}

static uint32_t search_field(const char *label, const char *placeholder)
{
    uint32_t id = ui_create(MITSUAMI_KIND_SEARCH_INPUT);
    ui_set_text(id, MITSUAMI_TEXT_PROP_A11Y_LABEL, label);
    if (placeholder)
        ui_set_text(id, MITSUAMI_TEXT_PROP_PLACEHOLDER, placeholder);
    return id;
}

static uint32_t found_text;

static void find(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_SEARCH)
        return;
    char query[256], found[512] = "";
    ui_event_text(event, query, sizeof query);
    for (size_t i = 0; i < FRUIT; i++) {
        if (!contains(fruit[i], query, false))
            continue;
        if (found[0])
            strncat(found, ", ", sizeof found - strlen(found) - 1);
        strncat(found, fruit[i], sizeof found - strlen(found) - 1);
    }
    ui_set_text(found_text, MITSUAMI_TEXT_PROP_TEXT, found[0] ? found : "No fruit matches");
}

static uint32_t find_fruit(void)
{
    uint32_t section = ui_section("Find a fruit");
    uint32_t field = search_field("Fruit", "Search fruit");
    ui_on(field, find, NULL);
    found_text = ui_text("");
    MitsuamiEvent all;
    memset(&all, 0, sizeof all);
    all.kind = MITSUAMI_EVENT_KIND_SEARCH;
    find(NULL, 0, &all);
    ui_add(section, field, found_text, 0);
    return section;
}

static const char *colour(const char *name)
{
    static const char *const colours[][2] = {
        {"Banana", "Yellow"},  {"Lemon", "Yellow"},  {"Mango", "Yellow"}, {"Orange", "Orange"},
        {"Apricot", "Orange"}, {"Peach", "Orange"},  {"Blackberry", "Purple"}, {"Grape", "Purple"},
        {"Plum", "Purple"},    {"Pear", "Green"},
    };
    for (size_t i = 0; i < UI_LEN(colours); i++)
        if (strcmp(colours[i][0], name) == 0)
            return colours[i][1];
    return "Red";
}

static struct {
    uint32_t field, picked;
    const char *shown[FRUIT];
    size_t count;
    char text[256];
} suggest;

static void suggest_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_SUGGESTION_CHOSEN && event->index < suggest.count) {
        const char *name = suggest.shown[event->index];
        snprintf(suggest.text, sizeof suggest.text, "Picked %s.", name);
        ui_set_text(suggest.picked, MITSUAMI_TEXT_PROP_TEXT, suggest.text);
        /* The app sets the text: the list follows it. */
        ui_set_text(suggest.field, MITSUAMI_TEXT_PROP_VALUE, name);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    char typed[256];
    ui_event_text(event, typed, sizeof typed);
    MitsuamiStr titles[FRUIT], details[FRUIT];
    suggest.count = 0;
    for (size_t i = 0; i < FRUIT && typed[0]; i++) {
        if (!contains(fruit[i], typed, true))
            continue;
        suggest.shown[suggest.count] = fruit[i];
        titles[suggest.count] = mitsuami_str(fruit[i]);
        details[suggest.count] = mitsuami_str(colour(fruit[i]));
        suggest.count++;
    }
    ui_check(mitsuami_set_suggestions(suggest.field, titles, details, suggest.count), "suggestions");
}

static uint32_t suggest_fruit(void)
{
    suggest.count = 0;
    uint32_t section = ui_section("Suggestions");
    suggest.field = search_field("Suggested fruit", "Type a, b, p\xE2\x80\xA6");
    ui_check(mitsuami_set_size(suggest.field, mitsuami_px(280), mitsuami_auto()), "size");
    ui_check(mitsuami_set_align_self(suggest.field, 1), "align");
    ui_on(suggest.field, suggest_event, NULL);
    suggest.picked = ui_text("Nothing picked yet.");
    ui_add(section, suggest.field, suggest.picked, 0);
    return section;
}

static struct {
    char typed[256];
    size_t marked;
    uint32_t names[FRUIT], opened;
    char text[64];
} quick;

/* The fruit matching what's typed, in order; the marked one is bold. */
static size_t show_quick(const char **matches)
{
    size_t count = 0;
    for (size_t i = 0; i < FRUIT; i++) {
        bool match = contains(fruit[i], quick.typed, false);
        ui_check(mitsuami_set_hidden(quick.names[i], !match), "hidden");
        ui_set_enum(quick.names[i], MITSUAMI_ENUM_PROP_FONT_WEIGHT, match && count == quick.marked ? 3 : 0);
        if (match)
            matches[count++] = fruit[i];
    }
    return count;
}

static void quick_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    const char *matches[FRUIT];
    size_t count = show_quick(matches);
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        /* Typing starts the marking over at the first match. */
        ui_event_text(event, quick.typed, sizeof quick.typed);
        quick.marked = 0;
    } else if (event->kind == MITSUAMI_EVENT_KIND_KEY && event->index == 0) {
        if (quick.marked + 1 < count)
            quick.marked++;
    } else if (event->kind == MITSUAMI_EVENT_KIND_KEY && event->index == 1) {
        if (quick.marked > 0)
            quick.marked--;
    } else if (event->kind == MITSUAMI_EVENT_KIND_KEY && event->index == 2) {
        if (quick.marked < count) {
            snprintf(quick.text, sizeof quick.text, "Opened %s.", matches[quick.marked]);
            ui_set_text(quick.opened, MITSUAMI_TEXT_PROP_TEXT, quick.text);
        }
        return;
    } else {
        return;
    }
    show_quick(matches);
}

static uint32_t open_quickly(void)
{
    quick.typed[0] = '\0';
    quick.marked = 0;
    uint32_t section = ui_section("Open Quickly");
    uint32_t field = search_field("Open Quickly", "Open Quickly");
    ui_check(mitsuami_set_size(field, mitsuami_px(280), mitsuami_auto()), "size");
    MitsuamiShortcut keys[3];
    memset(keys, 0, sizeof keys);
    keys[0].key = 7; /* Down */
    keys[1].key = 6; /* Up */
    keys[2].key = 1; /* Return */
    ui_check(mitsuami_set_keys(field, keys, 3), "keys");
    ui_on(field, quick_event, NULL);
    uint32_t list = ui_column(SP_XS);
    for (size_t i = 0; i < FRUIT; i++) {
        quick.names[i] = ui_text(fruit[i]);
        ui_add(list, quick.names[i], 0);
    }
    const char *matches[FRUIT];
    show_quick(matches);
    uint32_t row = ui_row(SP_XL);
    ui_check(mitsuami_set_align_items(row, 1), "align");
    ui_add(row, field, list, 0);
    quick.opened = ui_text("Nothing opened yet.");
    ui_add(section, row, quick.opened, 0);
    return section;
}

static struct {
    char typed[256], searched[256];
    bool has_searched;
    unsigned searches;
    uint32_t field, caption;
} play;

enum { FIELD, ON_RETURN, ENABLED };

static void show_play(void)
{
    char text[700];
    if (play.has_searched)
        snprintf(text, sizeof text, "Typed \"%s\"; searched for \"%s\" (%u searches)", play.typed, play.searched,
                 play.searches);
    else
        snprintf(text, sizeof text, "Typed \"%s\"; no search yet", play.typed);
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case FIELD:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
            ui_event_text(event, play.typed, sizeof play.typed);
        } else if (event->kind == MITSUAMI_EVENT_KIND_SEARCH) {
            ui_event_text(event, play.searched, sizeof play.searched);
            play.has_searched = true;
            play.searches++;
        } else {
            return;
        }
        show_play();
        break;
    case ON_RETURN:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_bool(play.field, MITSUAMI_BOOL_PROP_SEARCH_ON_RETURN, event->flag);
        break;
    case ENABLED:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_bool(play.field, MITSUAMI_BOOL_PROP_ENABLED, event->flag);
        break;
    }
}

static uint32_t playground(void)
{
    play.typed[0] = '\0';
    play.has_searched = false;
    play.searches = 0;
    uint32_t section = ui_section("Try it");
    uint32_t form = ui_form();
    play.field = search_field("Playground", NULL);
    ui_on(play.field, play_event, (void *)FIELD);
    uint32_t on_return = ui_labelled(MITSUAMI_KIND_SWITCH, "Search on Return");
    ui_on(on_return, play_event, (void *)ON_RETURN);
    uint32_t enabled = ui_labelled(MITSUAMI_KIND_SWITCH, "Enabled");
    ui_set_bool(enabled, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(enabled, play_event, (void *)ENABLED);
    ui_add(form, ui_text("Search"), play.field, ui_text("Search on Return"), on_return, ui_text("Enabled"), enabled,
           0);
    play.caption = ui_caption("");
    show_play();
    ui_add(section, form, play.caption, 0);
    return section;
}

static struct {
    unsigned plain, tweaked;
    uint32_t caption;
} delay;

static void show_searches(void)
{
    char text[64];
    snprintf(text, sizeof text, "Searches: %u plain, %u tweaked", delay.plain, delay.tweaked);
    ui_set_text(delay.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void counted(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_SEARCH)
        return;
    (*(unsigned *)user)++;
    show_searches();
}

static uint32_t platform_option(void)
{
    delay.plain = delay.tweaked = 0;
    uint32_t section = ui_section("A platform option");
    uint32_t plain = search_field("Plain", "Plain");
    ui_on(plain, counted, &delay.plain);
    uint32_t tweaked = search_field("Tweaked", "Tweaked");
    ui_on(tweaked, counted, &delay.tweaked);
    bool gtk = ui_gtk_set_int(tweaked, "gtk_search_entry_set_search_delay", 1000);
    delay.caption = ui_caption("");
    show_searches();
    ui_add(section, plain, tweaked, delay.caption,
           ui_caption(gtk ? "GTK: search-delay waits a second after typing stops before it searches, not 150 ms."
                          : "This port sets it on GTK only."),
           0);
    return section;
}

uint32_t page_search_input(void)
{
    uint32_t page = ui_page();
    ui_add(page, find_fruit(), suggest_fruit(), open_quickly(), playground(), platform_option(), 0);
    return page;
}
