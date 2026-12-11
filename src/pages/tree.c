/* Tree, as mitsuami's examples/tree.rs:
   - the two styles: edge to edge, and framed. The platform draws the
     disclosures and indents the levels;
   - a playground: open and close folders, add a file to the selected
     folder, activate a row, open a remote folder whose files take a moment
     to read (the platform's spinner shows meanwhile), and drag rows onto a
     folder or between rows. The tree shows nothing moved until the app
     moves its data, as here;
   - "Select several rows" switches between selecting several rows and one
     at a time.
   The entries are kept flat, in tree order, each a path: a folder's
   contents follow it, so moving a folder moves that run of entries. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define MAX_ENTRIES 128
#define PATH 256

typedef struct {
    char path[PATH];
    bool folder;
} Entry;

static const Entry project[] = {
    {"src", true},           {"src/main.rs", false},     {"src/ui", true},       {"src/ui/button.rs", false},
    {"src/ui/list.rs", false}, {"src/ui/tree.rs", false}, {"src/app.rs", false},  {"docs", true},
    {"docs/guide.md", false}, {"docs/faq.md", false},    {"assets", true},       {"Cargo.toml", false},
    {"README.md", false},
};

static const char *name_of(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* The folder a path is in, into `out`; empty at the top. */
static void parent_of(const char *path, char *out)
{
    const char *slash = strrchr(path, '/');
    size_t len = slash ? (size_t)(slash - path) : 0;
    memcpy(out, path, len);
    out[len] = '\0';
}

static bool inside(const char *path, const char *folder)
{
    size_t n = strlen(folder);
    return strncmp(path, folder, n) == 0 && path[n] == '/';
}

static uint32_t entry_row(void *user, uint32_t tree, const char *key)
{
    (void)user;
    (void)tree;
    uint32_t row = ui_row(SP_NONE);
    MitsuamiLength p = mitsuami_spacing(SP_XS);
    ui_check(mitsuami_set_padding(row, p, p, p, p), "padding");
    ui_add(row, ui_text(name_of(key)), 0);
    return row;
}

static void set_nodes(uint32_t tree, const Entry *entries, size_t count, const Entry *before, size_t before_count)
{
    static char parents[2 * MAX_ENTRIES][PATH];
    MitsuamiTreeNode nodes[2 * MAX_ENTRIES];
    size_t n = 0;
    for (size_t pass = 0; pass < 2; pass++) {
        const Entry *list = pass ? entries : before;
        size_t size = pass ? count : before_count;
        for (size_t i = 0; i < size; i++, n++) {
            parent_of(list[i].path, parents[n]);
            nodes[n].key = mitsuami_str(list[i].path);
            nodes[n].parent = mitsuami_str(parents[n]);
            nodes[n].opens = list[i].folder;
        }
    }
    ui_check(mitsuami_tree_set_nodes(tree, nodes, n), "tree nodes");
}

static void set_keys(uint32_t tree, bool (*setter)(uint32_t, const MitsuamiStr *, size_t), char (*keys)[PATH],
                     size_t count)
{
    MitsuamiStr strs[MAX_ENTRIES];
    for (size_t i = 0; i < count; i++)
        strs[i] = mitsuami_str(keys[i]);
    ui_check(setter(tree, strs, count), "tree keys");
}

/* No-op callbacks: a tree's are function pointers, never null. */
static uint32_t tree_build(void *user, uint32_t tree, const uint8_t *key, size_t len)
{
    char path[PATH];
    snprintf(path, sizeof path, "%.*s", (int)len, (const char *)key);
    return entry_row(user, tree, path);
}
static void tree_release(void *user, uint32_t tree, uint32_t row)
{
    (void)user;
    (void)tree;
    (void)row;
}
static void tree_nothing(void *user, uint32_t tree)
{
    (void)user;
    (void)tree;
}
static void tree_activated_nothing(void *user, uint32_t tree, const uint8_t *key, size_t len)
{
    (void)user;
    (void)tree;
    (void)key;
    (void)len;
}
static void tree_moved_nothing(void *user, uint32_t tree, const MitsuamiStr *keys, size_t count, uint32_t to,
                               const uint8_t *to_key, size_t len)
{
    (void)user;
    (void)tree;
    (void)keys;
    (void)count;
    (void)to;
    (void)to_key;
    (void)len;
}

static MitsuamiTreeCallbacks callbacks(void)
{
    MitsuamiTreeCallbacks c;
    memset(&c, 0, sizeof c);
    c.build_row = tree_build;
    c.release_row = tree_release;
    c.selection_changed = tree_nothing;
    c.activated = tree_activated_nothing;
    c.expanded_changed = tree_nothing;
    c.moved = tree_moved_nothing;
    return c;
}

static uint32_t project_tree(uint32_t style)
{
    uint32_t tree = ui_node(mitsuami_create_tree(callbacks()), "tree");
    set_nodes(tree, project, UI_LEN(project), NULL, 0);
    MitsuamiStr open = mitsuami_str("src");
    ui_check(mitsuami_tree_set_expanded(tree, &open, 1), "expanded");
    ui_set_enum(tree, MITSUAMI_ENUM_PROP_LIST_STYLE, style);
    ui_check(mitsuami_set_size(tree, mitsuami_auto(), mitsuami_px(180)), "size");
    ui_check(mitsuami_set_grow(tree, 1), "grow");
    return tree;
}

static uint32_t styled(const char *caption, uint32_t style)
{
    uint32_t column = ui_column(SP_SM);
    ui_check(mitsuami_set_grow(column, 1), "grow");
    ui_add(column, ui_caption(caption), project_tree(style), 0);
    return column;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Styles");
    uint32_t row = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(row, 0), "align");
    ui_add(row, styled("Plain", 1), styled("Framed", 2), 0);
    ui_add(section, row, 0);
    return section;
}

/* The remote folders, and how long each takes to read, as a folder on a
   network share does: one quicker than the tree's spinner waits, which
   shows none, and one slow. */
static const struct {
    const char *name;
    unsigned millis;
} remotes[] = {{"fast remote", 300}, {"slow remote", 3000}};

static struct {
    Entry entries[MAX_ENTRIES];
    size_t count;
    char open[MAX_ENTRIES][PATH];
    size_t open_count;
    char selected[PATH];
    char activated[PATH];
    unsigned next;
    bool read[2], reading[2];
    uint64_t timers[2];
    uint32_t tree, add, caption;
} play;

static bool remote(const char *path)
{
    for (size_t i = 0; i < UI_LEN(remotes); i++)
        if (strcmp(path, remotes[i].name) == 0 || inside(path, remotes[i].name))
            return true;
    return false;
}

static ptrdiff_t index_of(const char *path)
{
    for (size_t i = 0; i < play.count; i++)
        if (strcmp(play.entries[i].path, path) == 0)
            return (ptrdiff_t)i;
    return -1;
}

/* Where the run of entries in the one at `i` ends. */
static size_t subtree_end(size_t i)
{
    size_t end = i + 1;
    while (end < play.count && inside(play.entries[end].path, play.entries[i].path))
        end++;
    return end;
}

static bool is_folder(const char *path)
{
    ptrdiff_t i = index_of(path);
    return i >= 0 && play.entries[i].folder;
}

static void show(void)
{
    /* The remote folders first, with their files once read. */
    Entry before[2 + 6];
    size_t n = 0;
    for (size_t r = 0; r < UI_LEN(remotes); r++) {
        snprintf(before[n].path, PATH, "%s", remotes[r].name);
        before[n++].folder = true;
        for (int f = 1; play.read[r] && f <= 3; f++) {
            snprintf(before[n].path, PATH, "%s/report %d.pdf", remotes[r].name, f);
            before[n++].folder = false;
        }
    }
    set_nodes(play.tree, play.entries, play.count, before, n);
    set_keys(play.tree, mitsuami_tree_set_expanded, play.open, play.open_count);
    char loading[2][PATH];
    size_t loading_count = 0;
    for (size_t r = 0; r < UI_LEN(remotes); r++)
        if (play.reading[r])
            snprintf(loading[loading_count++], PATH, "%s", remotes[r].name);
    set_keys(play.tree, mitsuami_tree_set_loading, loading, loading_count);

    ui_set_bool(play.add, MITSUAMI_BOOL_PROP_ENABLED, play.selected[0] && is_folder(play.selected));
    char text[900];
    snprintf(text, sizeof text,
             "%zu open; selected: %s; last activated: %s. Drag rows onto a folder, or between rows.",
             play.open_count, play.selected[0] ? play.selected : "nothing",
             play.activated[0] ? play.activated : "none");
    ui_set_text(play.caption, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void stop(void)
{
    for (size_t r = 0; r < UI_LEN(remotes); r++) {
        if (play.timers[r])
            mitsuami_cancel_timer(play.timers[r]);
        play.timers[r] = 0;
    }
}

static void remote_read(void *user)
{
    size_t r = (uintptr_t)user;
    play.timers[r] = 0;
    play.reading[r] = false;
    play.read[r] = true;
    show();
}

static void read_selection(void)
{
    const uint8_t *key;
    size_t len = mitsuami_list_selected_count(play.tree) ? mitsuami_list_selected_key(play.tree, 0, &key) : 0;
    snprintf(play.selected, sizeof play.selected, "%.*s", (int)len, len ? (const char *)key : "");
}

static void selection_changed(void *user, uint32_t tree)
{
    (void)user;
    (void)tree;
    read_selection();
    show();
}

static void activated(void *user, uint32_t tree, const uint8_t *key, size_t len)
{
    (void)user;
    (void)tree;
    snprintf(play.activated, sizeof play.activated, "%.*s", (int)len, (const char *)key);
    show();
}

/* A remote folder is read the first time it opens. */
static void expanded_changed(void *user, uint32_t tree)
{
    (void)user;
    play.open_count = 0;
    for (size_t i = 0; i < mitsuami_tree_expanded_count(tree) && play.open_count < MAX_ENTRIES; i++) {
        const uint8_t *key;
        size_t len = mitsuami_tree_expanded_key(tree, i, &key);
        snprintf(play.open[play.open_count++], PATH, "%.*s", (int)len, (const char *)key);
    }
    for (size_t r = 0; r < UI_LEN(remotes); r++) {
        bool wanted = false;
        for (size_t i = 0; i < play.open_count; i++)
            wanted |= strcmp(play.open[i], remotes[r].name) == 0;
        if (wanted && !play.read[r] && !play.reading[r]) {
            play.reading[r] = true;
            play.timers[r] = mitsuami_set_timer(remotes[r].millis, false, remote_read, (void *)(uintptr_t)r);
        }
    }
    show();
}

/* A path after a move from `from` to `to`: the moved one's, or one in it. */
static void rename_path(char *path, const char *from, const char *to)
{
    char out[PATH];
    if (strcmp(path, from) == 0)
        snprintf(out, sizeof out, "%s", to);
    else if (inside(path, from))
        snprintf(out, sizeof out, "%s%s", to, path + strlen(from));
    else
        return;
    snprintf(path, PATH, "%s", out);
}

/* Moves the entries at `paths` where they were dropped: into a folder
   dropped onto (only folders take drops onto them), before a row, or at
   the end of the top rows. Open folders and the selection follow them. */
static void moved(void *user, uint32_t tree, const MitsuamiStr *keys, size_t count, uint32_t to, const uint8_t *to_key,
                  size_t to_len)
{
    (void)user;
    (void)tree;
    char target[PATH], parent[PATH] = "", before[PATH] = "";
    snprintf(target, sizeof target, "%.*s", (int)to_len, (const char *)to_key);
    /* The remote folders aren't ours to change. */
    if (to != 2 && remote(target))
        return;
    if (to == 0 && is_folder(target)) {
        snprintf(parent, sizeof parent, "%s", target);
    } else if (to != 2) {
        parent_of(target, parent);
        snprintf(before, sizeof before, "%s", target);
    }

    Entry block[MAX_ENTRIES];
    size_t taken = 0;
    for (size_t k = 0; k < count; k++) {
        char path[PATH];
        snprintf(path, sizeof path, "%.*s", (int)keys[k].len, (const char *)keys[k].ptr);
        ptrdiff_t i = index_of(path);
        if (remote(path) || strcmp(path, before) == 0 || i < 0)
            continue;
        size_t end = subtree_end((size_t)i);
        char to_path[PATH];
        if (parent[0])
            snprintf(to_path, sizeof to_path, "%.120s/%.120s", parent, name_of(path));
        else
            snprintf(to_path, sizeof to_path, "%s", name_of(path));
        for (size_t j = (size_t)i; j < end; j++) {
            block[taken] = play.entries[j];
            rename_path(block[taken++].path, path, to_path);
        }
        for (size_t o = 0; o < play.open_count; o++)
            rename_path(play.open[o], path, to_path);
        rename_path(play.selected, path, to_path);
        memmove(&play.entries[i], &play.entries[end], (play.count - end) * sizeof(Entry));
        play.count -= end - (size_t)i;
    }
    if (!taken)
        return;
    size_t at = play.count;
    ptrdiff_t b = before[0] ? index_of(before) : -1, p = parent[0] ? index_of(parent) : -1;
    if (b >= 0)
        at = (size_t)b;
    else if (p >= 0)
        at = subtree_end((size_t)p);
    memmove(&play.entries[at + taken], &play.entries[at], (play.count - at) * sizeof(Entry));
    memcpy(&play.entries[at], block, taken * sizeof(Entry));
    play.count += taken;
    MitsuamiStr selected = mitsuami_str(play.selected);
    ui_check(mitsuami_list_set_selected(play.tree, &selected, play.selected[0] ? 1 : 0), "selection");
    show();
}

enum { OPEN_ALL, CLOSE_ALL, ADD, SEVERAL };

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (which == SEVERAL) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            ui_set_enum(play.tree, MITSUAMI_ENUM_PROP_SELECTION_MODE, event->flag ? 2 : 1);
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    if (which == OPEN_ALL) {
        play.open_count = 0;
        for (size_t r = 0; r < UI_LEN(remotes); r++)
            snprintf(play.open[play.open_count++], PATH, "%s", remotes[r].name);
        for (size_t i = 0; i < play.count; i++)
            if (play.entries[i].folder)
                snprintf(play.open[play.open_count++], PATH, "%s", play.entries[i].path);
        show();
        expanded_changed(NULL, play.tree);
        return;
    }
    if (which == CLOSE_ALL) {
        play.open_count = 0;
    } else if (which == ADD && play.count < MAX_ENTRIES) {
        ptrdiff_t folder = index_of(play.selected);
        if (folder < 0)
            return;
        size_t at = subtree_end((size_t)folder);
        memmove(&play.entries[at + 1], &play.entries[at], (play.count - at) * sizeof(Entry));
        snprintf(play.entries[at].path, PATH, "%.200s/new %u.txt", play.selected, play.next++);
        play.entries[at].folder = false;
        play.count++;
        /* The folder opens to show it. */
        bool open = false;
        for (size_t i = 0; i < play.open_count; i++)
            open |= strcmp(play.open[i], play.selected) == 0;
        if (!open)
            snprintf(play.open[play.open_count++], PATH, "%s", play.selected);
    }
    show();
}

static uint32_t playground(void)
{
    stop();
    memset(&play, 0, sizeof play);
    memcpy(play.entries, project, sizeof project);
    play.count = UI_LEN(project);
    play.next = 1;
    showcase_on_leave(stop);

    uint32_t section = ui_section("Try it");
    uint32_t buttons = ui_row(SP_SM);
    play.add = ui_button("Add a file to the folder", play_event, (void *)ADD);
    uint32_t several = ui_labelled(MITSUAMI_KIND_SWITCH, "Select several rows");
    ui_set_bool(several, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(several, play_event, (void *)SEVERAL);
    ui_add(buttons, ui_button("Open all", play_event, (void *)OPEN_ALL),
           ui_button("Close all", play_event, (void *)CLOSE_ALL), play.add, several, 0);

    MitsuamiTreeCallbacks c = callbacks();
    c.selection_changed = selection_changed;
    c.activated = activated;
    c.expanded_changed = expanded_changed;
    c.moves = 3;
    c.moved = moved;
    play.tree = ui_node(mitsuami_create_tree(c), "tree");
    ui_set_enum(play.tree, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(play.tree, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_size(play.tree, mitsuami_auto(), mitsuami_px(220)), "size");
    play.caption = ui_caption("");
    show();
    ui_add(section, buttons, play.tree, play.caption, 0);
    return section;
}

uint32_t page_tree(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), 0);
    return page;
}
