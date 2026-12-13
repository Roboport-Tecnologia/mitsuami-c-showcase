/* Icons, as mitsuami's examples/icon.rs: a disc library, as an emulator's
   disc picker lists its images. Each row has an icon from the platform's
   own set, and a button that shows only its icon.
   - The drive is in a group, the platform's box, under its heading.
   - The floppy drive's icon is the app's own, from SVG path data, drawn
     as the platform draws its symbolic icons. Its Insert button shows the
     same icon.
   - Move the slider: the drives' icons grow.
   - The drive's icon is the accent colour and the rows' the secondary one.
   - Turn off "Icons only": the row buttons show their caption too.
   - Drop .iso or .cue files, or folders, on the box at the bottom.
   - The trash buttons remove their row; Add's menu adds a disc of the kind
     chosen. Rows stay as discs come and go, as the Rust page's keyed For
     keeps them. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "pages.h"

enum Kind { ISO, CUE, FOLDER, TOOLS };

static const char* const kind_icons[] = {
    UI_ICON("opticaldisc", "media-optical-symbolic", "media-optical",
            "\xEE\xA5\x98"),
    UI_ICON("list.bullet.rectangle", "view-list-symbolic", "view-list-details",
            "\xEE\xA3\xBD"),
    UI_ICON("folder", "folder-symbolic", "folder", "\xEE\xA2\xB7"),
    UI_ICON("wrench.and.screwdriver", "applications-engineering-symbolic",
            "tools", "\xEE\xA4\x8F"),
};
#define TRASH \
  UI_ICON("trash", "user-trash-symbolic", "edit-delete", "\xEE\x9D\x8D")
#define EJECT UI_ICON("eject", "media-eject-symbolic", "media-eject", "")
#define DOWNLOAD                                                           \
  UI_ICON("square.and.arrow.down", "folder-download-symbolic", "download", \
          "\xEE\xA2\x96")
#define ADD UI_ICON("plus", "list-add-symbolic", "list-add", "\xEE\x9C\x90")
static const char floppy[] = "M2 2H18L22 6V22H2Z M6 4V9H16V4Z M6 13V20H18V13Z";

static const struct {
  const char *title, *path;
  enum Kind kind;
} library[] = {
    {"Total Annihilation (1997)", "~/Downloads/Total_Annihilation_1997.iso",
     ISO},
    {"Mortal Kombat 1 & 2", "~/Downloads/MK2/cd/mk1&2.cue", CUE},
    {"Photos", "~/Downloads/Photos", FOLDER},
    {"Guest tools (3dfx)", "guest-tools-3dfx.iso", TOOLS},
};

/* A disc and its row, kept while the disc stays, as the Rust page's keyed
   For keeps them. */
typedef struct State State;
typedef struct {
  State* state;
  unsigned id;
  char *title, *path;
  enum Kind kind;
  MimiNode row, remove;
} Disc;

struct State {
  Disc** discs;
  size_t count, capacity;
  unsigned next_id;
  MimiBool32 icons_only;
  MimiNode list, drive_icons[2], drop_text;
};

static void set_color(MimiNode node, MimiSemanticColor semantic) {
  mimiSetTextColor(node, mimiColorSemantic(semantic));
}

static MimiNode icon(MimiNode parent, const char* name,
                     MimiSemanticColor semantic) {
  MimiNode node = mimiIcon(parent, name);
  set_color(node, semantic);
  return node;
}

/* `length` bytes of `text`, as a string of its own. */
static char* copy(const char* text, size_t length) {
  char* out = ui_new(length + 1);
  memcpy(out, text, length);
  return out;
}

static void free_disc(Disc* disc) {
  free(disc->title);
  free(disc->path);
  free(disc);
}

static void remove_disc(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  if (!mimiEventAsClicked(event)) return;
  Disc* disc = user;
  State* s = disc->state;
  size_t kept = 0;
  for (size_t i = 0; i < s->count; i++)
    if (s->discs[i] != disc) s->discs[kept++] = s->discs[i];
  s->count = kept;
  ui_check(mimiDestroyNode(disc->row), "destroy");
  free_disc(disc);
}

/* The disc's row, at the end of the list. */
static void disc_row(State* s, Disc* disc) {
  MimiNode row = disc->row = ui_row(s->list, MIMI_SPACING_MD);
  /* What the title says: hidden from assistive technology. */
  MimiNode kind =
      icon(row, kind_icons[disc->kind], MIMI_SEMANTIC_COLOR_SECONDARY_LABEL);
  mimiSetA11yHidden(kind, MIMI_TRUE);
  MimiNode text = mimiColumn(row, .grow = 1);
  mimiText(text, disc->title);
  MimiNode path = ui_caption(text, disc->path);
  set_color(path, MIMI_SEMANTIC_COLOR_SECONDARY_LABEL);
  mimiSetMaxLines(path, 1);
  static const char prefix[] = "Remove ";
  size_t length = strlen(disc->title);
  char* label = ui_new(sizeof prefix + length);
  memcpy(label, prefix, sizeof prefix - 1);
  memcpy(label + sizeof prefix - 1, disc->title, length + 1);
  disc->remove = mimiButton(row, label, ui_on(remove_disc, disc));
  free(label);
  mimiSetIcon(disc->remove, TRASH);
  mimiSetIconOnly(disc->remove, s->icons_only);
  mimiSetButtonStyle(disc->remove, MIMI_BUTTON_STYLE_BORDERLESS);
}

/* Adds a disc, taking its title and path, and its row once the list is
   there. */
static void add(State* s, char* title, char* path, enum Kind kind) {
  if (s->count == s->capacity) {
    size_t capacity = s->capacity ? s->capacity * 2 : 8;
    Disc** discs = realloc(s->discs, capacity * sizeof *discs);
    if (!discs) {
      fprintf(stderr, "showcase: out of memory\n");
      abort();
    }
    s->discs = discs;
    s->capacity = capacity;
  }
  Disc* disc = ui_new(sizeof *disc);
  *disc = (Disc){s,    s->next_id++,     title,           path,
                 kind, MIMI_NULL_HANDLE, MIMI_NULL_HANDLE};
  s->discs[s->count++] = disc;
  if (s->list != MIMI_NULL_HANDLE) disc_row(s, disc);
}

static void add_kind(State* s, enum Kind kind) {
  for (size_t i = 0; i < UI_LEN(library); i++)
    if (library[i].kind == kind) {
      add(s, copy(library[i].title, strlen(library[i].title)),
          copy(library[i].path, strlen(library[i].path)), kind);
      return;
    }
}

static bool separator(char c) {
#if defined(_WIN32)
  return c == '/' || c == '\\';
#else
  return c == '/';
#endif
}

static bool is_folder(const char* path) {
#if defined(_WIN32)
  int length = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
  if (length <= 0) return false;
  wchar_t* wide = ui_new(length * sizeof *wide);
  MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, length);
  DWORD attributes = GetFileAttributesW(wide);
  free(wide);
  return attributes != INVALID_FILE_ATTRIBUTES &&
         (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
  struct stat info;
  return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
}

/* Discs dropped from the file manager, named after their files: a .cue
   file (in any case) is a CUE sheet, a folder a folder, and anything else
   an image. */
static void add_dropped(State* s, const char* path) {
  /* The file's name: past the last separator, trailing ones left out. */
  size_t end = strlen(path);
  while (end > 1 && separator(path[end - 1])) end--;
  size_t start = end;
  while (start > 0 && !separator(path[start - 1])) start--;
  const char* name = path + start;
  size_t length = end - start;
  /* Its stem and extension, as Rust's file_stem and extension: a leading
     dot is part of the stem. */
  size_t stem = length;
  for (size_t i = length; i > 1; i--)
    if (name[i - 1] == '.') {
      stem = i - 1;
      break;
    }
  const char* extension = stem < length ? name + stem + 1 : NULL;
  enum Kind kind = ISO;
  if (extension && length - stem - 1 == 3 &&
      tolower((unsigned char)extension[0]) == 'c' &&
      tolower((unsigned char)extension[1]) == 'u' &&
      tolower((unsigned char)extension[2]) == 'e')
    kind = CUE;
  else if (is_folder(path))
    kind = FOLDER;
  add(s, copy(name, stem), copy(path, strlen(path)), kind);
}

static void size_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  for (int i = 0; i < 2; i++)
    mimiSetIconSize(s->drive_icons[i], changed->value);
}

static void icons_only_toggled(void* user, MimiNode node,
                               const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  s->icons_only = toggled->checked;
  for (size_t i = 0; i < s->count; i++)
    mimiSetIconOnly(s->discs[i]->remove, s->icons_only);
}

static void add_chosen(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataMenuItemChosen* chosen = mimiEventAsMenuItemChosen(event);
  if (!chosen) return;
  add_kind(s, (enum Kind)chosen->itemId);
}

static void dropped(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataFileDropHoverChanged* hover =
      mimiEventAsFileDropHoverChanged(event);
  if (hover) {
    mimiSetText(s->drop_text, hover->hovering
                                  ? "Release to add"
                                  : "Drop .iso, .cue files or folders here");
    return;
  }
  const MimiEventDataFilesDropped* files = mimiEventAsFilesDropped(event);
  if (!files) return;
  for (uint32_t i = 0; i < files->pathCount; i++)
    add_dropped(s, files->paths[i]);
}

/* The discs, their rows going with the page. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  for (size_t i = 0; i < s->count; i++) free_disc(s->discs[i]);
  free(s->discs);
}

/* A drive in a group, under its heading: the row for its icon, what's in
   it and its button. */
static MimiNode drive(MimiNode page, const char* title) {
  return ui_row(mimiGroup(page, title), MIMI_SPACING_LG);
}

void page_icon(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  s->icons_only = MIMI_TRUE;
  MimiNode page = ui_page(parent, s, gone);
  mimiSetGap(page, UI_SP(LG));

  MimiNode cd = drive(page, "CD drive");
  s->drive_icons[0] = icon(cd, kind_icons[ISO], MIMI_SEMANTIC_COLOR_ACCENT);
  mimiSetA11yLabel(s->drive_icons[0], "Disc");
  MimiNode text = mimiColumn(cd, .grow = 1);
  ui_heading(text, "Total Annihilation (1997)");
  set_color(mimiText(text, "In the drive"), MIMI_SEMANTIC_COLOR_ACCENT);
  MimiNode eject = mimiButton(cd, "Eject");
  mimiSetIcon(eject, EJECT);

  MimiNode fd = drive(page, "Floppy drive");
  s->drive_icons[1] = mimiIcon(fd, NULL);
  mimiSetVectorIcon(s->drive_icons[1], floppy, NULL);
  mimiSetA11yLabel(s->drive_icons[1], "Floppy");
  set_color(s->drive_icons[1], MIMI_SEMANTIC_COLOR_ACCENT);
  text = mimiColumn(fd, .grow = 1);
  ui_heading(text, "Empty");
  set_color(mimiText(text, "No disk in the drive"),
            MIMI_SEMANTIC_COLOR_SECONDARY_LABEL);
  MimiNode insert = mimiButton(fd, "Insert");
  mimiSetVectorIcon(insert, floppy, NULL);
  for (int i = 0; i < 2; i++) mimiSetIconSize(s->drive_icons[i], 32);

  MimiNode size_row = ui_row(page, MIMI_SPACING_MD);
  mimiText(size_row, "Drive icon size");
  MimiNode size = mimiSlider(size_row, ui_on(size_changed, s), .grow = 1);
  mimiSetLabel(size, "Drive icon size");
  mimiSetNumberRange(size, 16, 64, 4);
  mimiSetValueNumber(size, 32);
  MimiNode icons_only =
      mimiCheckbox(size_row, "Icons only", ui_on(icons_only_toggled, s));
  mimiSetChecked(icons_only, MIMI_TRUE);

  MimiNode library_row = ui_row(page, MIMI_SPACING_MD);
  MimiNode heading = ui_heading(library_row, "Library");
  mimiSetGrow(heading, 1);
  MimiNode add_button =
      mimiMenuButton(library_row, "Add", ui_on(add_chosen, s));
  mimiSetIcon(add_button, ADD);
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(ISO, "Disc image\xE2\x80\xA6"),
      MIMI_MENU_ITEM(CUE, "CUE sheet\xE2\x80\xA6"),
      MIMI_MENU_ITEM(FOLDER, "Folder\xE2\x80\xA6"),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_SUBMENU("Guest tools"),
      MIMI_MENU_ITEM(TOOLS, "3dfx"),
      MIMI_MENU_SUBMENU_END,
  };
  mimiSetMenu(add_button, MIMI_MENU_TARGET_BUTTON_MENU, UI_LEN(menu), menu);

  s->list = ui_column(page, MIMI_SPACING_MD);
  for (size_t i = 0; i < UI_LEN(library); i++) add_kind(s, library[i].kind);

  MimiNode drop = mimiGroup(page, NULL, ui_on(dropped, s));
  mimiSetA11yLabel(drop, "Drop discs");
  static const char* const extensions[] = {"iso", "cue"};
  MimiFileDropInfo takes = {.type = MIMI_TYPE_FILE_DROP_INFO,
                            .flags = MIMI_FILE_DROP_FOLDERS_BIT,
                            .extensionCount = UI_LEN(extensions),
                            .extensions = extensions};
  mimiSetFileDrop(drop, &takes);
  MimiNode drop_row =
      mimiRow(drop, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_CENTER,
              .justifyContent = MIMI_JUSTIFY_CENTER);
  mimiSetA11yHidden(
      icon(drop_row, DOWNLOAD, MIMI_SEMANTIC_COLOR_SECONDARY_LABEL), MIMI_TRUE);
  s->drop_text = mimiText(drop_row, "Drop .iso, .cue files or folders here");
  set_color(s->drop_text, MIMI_SEMANTIC_COLOR_SECONDARY_LABEL);
}
