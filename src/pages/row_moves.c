/* Moving rows, as mitsuami's examples/row_moves.rs:
   - Groups: repositories under groups. Drag a repository onto a group to
     put it in, onto another repository to put it in that one's group, or
     onto the empty part of the list to take it out of every group. The
     list takes drops onto rows only.
   - Playlist: songs that reorder. Drag one between two others, or to the
     empty part for the end. The list takes drops between rows only.
   - Select several songs and drag one to move them all.
   - Repositories in a group are indented as the platform indents a tree's
     levels.
   - Dragging isn't reachable from the keyboard or a screen reader, so Move
     Up and Move Down move the selected songs too. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static const char *const group_names[] = {"Work", "Personal"};

static struct {
    const char *names[4];
    /* Each repository's group: an index into group_names, or -1. */
    int group[4];
    uint32_t list, status;
} repos;

static int group_of(const char *name)
{
    for (size_t g = 0; g < UI_LEN(group_names); g++)
        if (strcmp(name, group_names[g]) == 0)
            return (int)g;
    return -1;
}

static int repo_of(const char *name)
{
    for (int r = 0; r < 4; r++)
        if (strcmp(name, repos.names[r]) == 0)
            return r;
    return -1;
}

/* Each group and its repositories under it, then those in none. */
static void show_groups(void)
{
    const char *rows[6];
    size_t n = 0;
    for (int g = 0; g < 2; g++) {
        rows[n++] = group_names[g];
        for (int r = 0; r < 4; r++)
            if (repos.group[r] == g)
                rows[n++] = repos.names[r];
    }
    for (int r = 0; r < 4; r++)
        if (repos.group[r] < 0)
            rows[n++] = repos.names[r];
    ui_list_set_keys(repos.list, rows, n);
}

static uint32_t padded(uint32_t child)
{
    uint32_t row = ui_row(SP_NONE);
    MitsuamiLength x = mitsuami_spacing(SP_MD), y = mitsuami_spacing(SP_XS);
    ui_check(mitsuami_set_padding(row, y, x, y, x), "padding");
    ui_add(row, child, 0);
    return row;
}

static uint32_t group_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    uint32_t text = ui_text(key);
    if (group_of(key) >= 0) {
        ui_set_enum(text, MITSUAMI_ENUM_PROP_FONT_WEIGHT, 3);
    } else {
        /* In a group, one level in, by the platform's own tree indentation.
           A row is built again when its key comes back after a move. */
        int r = repo_of(key);
        MitsuamiLength none = mitsuami_px(0);
        MitsuamiLength indent = r >= 0 && repos.group[r] >= 0 ? mitsuami_spacing(SP_INDENT) : none;
        ui_check(mitsuami_set_margin(text, none, none, none, indent), "margin");
    }
    return padded(text);
}

/* Onto a group: into it; onto a repository: into its group; the empty
   part: out of every group. */
static void groups_moved(void *user, uint32_t list, const char *const *keys, size_t count, uint32_t to,
                         const char *to_key)
{
    (void)user;
    (void)list;
    int group = -1;
    if (to == 0 && group_of(to_key) >= 0)
        group = group_of(to_key);
    else if (to == 0 && repo_of(to_key) >= 0)
        group = repos.group[repo_of(to_key)];
    char moved[256] = "";
    for (size_t i = 0; i < count; i++) {
        int r = repo_of(keys[i]);
        if (r < 0)
            continue;
        repos.group[r] = group;
        if (moved[0])
            strncat(moved, ", ", sizeof moved - strlen(moved) - 1);
        strncat(moved, keys[i], sizeof moved - strlen(moved) - 1);
    }
    char text[320];
    snprintf(text, sizeof text, "Moved %s to %s", moved, group >= 0 ? group_names[group] : "no group");
    ui_set_text(repos.status, MITSUAMI_TEXT_PROP_TEXT, text);
    /* The moved rows' indent follows: their keys go and come back. */
    ui_list_set_keys(repos.list, NULL, 0);
    show_groups();
}

static const UiMovingList groups_spec = {{group_row, NULL, NULL, NULL}, 1, groups_moved};

static uint32_t column(const char *heading, uint32_t list, uint32_t after)
{
    uint32_t id = ui_column(SP_SM);
    ui_check(mitsuami_set_grow(id, 1), "grow");
    ui_check(mitsuami_set_basis(id, mitsuami_px(0)), "basis");
    ui_add(id, ui_heading(heading), list, after, 0);
    return id;
}

static uint32_t groups(void)
{
    static const char *const names[] = {"mitsuami", "sourcegit", "2ksbox", "dotfiles"};
    static const int in_group[] = {0, 0, 1, -1};
    memcpy(repos.names, names, sizeof names);
    memcpy(repos.group, in_group, sizeof in_group);
    repos.list = ui_moving_list(&groups_spec);
    ui_set_enum(repos.list, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_grow(repos.list, 1), "grow");
    show_groups();
    repos.status = ui_text("Drag a repository onto a group.");
    ui_check(mitsuami_set_color(repos.status, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    return column("Groups", repos.list, repos.status);
}

#define SONGS 5

static struct {
    const char *songs[SONGS];
    uint32_t list, up, down;
} playlist;

static void show_songs(void)
{
    ui_list_set_keys(playlist.list, playlist.songs, SONGS);
    bool some = mitsuami_list_selected_count(playlist.list) > 0;
    ui_set_bool(playlist.up, MITSUAMI_BOOL_PROP_ENABLED, some);
    ui_set_bool(playlist.down, MITSUAMI_BOOL_PROP_ENABLED, some);
}

static uint32_t song_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    return padded(ui_text(key));
}

static bool contains(const char *const *keys, size_t count, const char *key)
{
    for (size_t i = 0; i < count; i++)
        if (strcmp(keys[i], key) == 0)
            return true;
    return false;
}

static void songs_moved(void *user, uint32_t list, const char *const *keys, size_t count, uint32_t to,
                        const char *to_key)
{
    (void)user;
    (void)list;
    const char *moving[SONGS], *rest[SONGS];
    size_t m = 0, n = 0;
    for (size_t i = 0; i < SONGS; i++)
        if (contains(keys, count, playlist.songs[i]))
            moving[m++] = playlist.songs[i];
        else
            rest[n++] = playlist.songs[i];
    /* In the order the user dragged them, as the Rust page has them. */
    for (size_t i = 0; i < count && i < m; i++)
        for (size_t j = 0; j < m; j++)
            if (strcmp(moving[j], keys[i]) == 0) {
                const char *t = moving[i];
                moving[i] = moving[j];
                moving[j] = t;
            }
    size_t at = n;
    for (size_t i = 0; to != 2 && i < n; i++)
        if (strcmp(rest[i], to_key) == 0)
            at = i;
    size_t k = 0;
    for (size_t i = 0; i < at; i++)
        playlist.songs[k++] = rest[i];
    for (size_t i = 0; i < m; i++)
        playlist.songs[k++] = moving[i];
    for (size_t i = at; i < n; i++)
        playlist.songs[k++] = rest[i];
    show_songs();
}

static void selection_changed(void *user, uint32_t list)
{
    (void)user;
    (void)list;
    show_songs();
}

static const UiMovingList songs_spec = {{song_row, selection_changed, NULL, NULL}, 2, songs_moved};

/* The keyboard's way: the selected songs one step up or down. */
static void step(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    bool down = (uintptr_t)user == 1;
    char buf[512];
    const char *chosen[SONGS];
    size_t n = ui_list_selected(playlist.list, buf, sizeof buf, chosen, SONGS);
    for (size_t k = 0; k < SONGS; k++) {
        size_t i = down ? SONGS - 1 - k : k;
        if (!contains(chosen, n, playlist.songs[i]))
            continue;
        size_t j = down ? i + 1 : i - 1;
        if (j < SONGS && !contains(chosen, n, playlist.songs[j])) {
            const char *t = playlist.songs[i];
            playlist.songs[i] = playlist.songs[j];
            playlist.songs[j] = t;
        }
    }
    show_songs();
}

static uint32_t songs(void)
{
    static const char *const start[SONGS] = {"Intro", "Blue Train", "So What", "Naima", "Take Five"};
    memcpy(playlist.songs, start, sizeof start);
    playlist.list = ui_moving_list(&songs_spec);
    ui_set_enum(playlist.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_set_enum(playlist.list, MITSUAMI_ENUM_PROP_LIST_STYLE, 2);
    ui_check(mitsuami_set_grow(playlist.list, 1), "grow");
    playlist.up = ui_button("Move Up", step, (void *)0);
    playlist.down = ui_button("Move Down", step, (void *)1);
    uint32_t buttons = ui_row(SP_SM);
    ui_add(buttons, playlist.up, playlist.down, 0);
    show_songs();
    return column("Playlist", playlist.list, buttons);
}

uint32_t page_row_moves(void)
{
    uint32_t page = ui_row(SP_XL);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_align_items(page, 4), "align");
    ui_check(mitsuami_set_min_size(page, mitsuami_auto(), mitsuami_px(560)), "min size");
    ui_add(page, groups(), songs(), 0);
    return page;
}
