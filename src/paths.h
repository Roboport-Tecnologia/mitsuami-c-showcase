/* Paths for the Files pages, as Rust's std::path and std::fs have them.
   Paths are the C API's: the platform's own bytes on Unix, WTF-8 on
   Windows, where these use the W calls. Every string they give is
   malloc'd, for the caller to free. */
#ifndef SHOWCASE_PATHS_H
#define SHOWCASE_PATHS_H

#include <stdbool.h>
#include <stdio.h>

/* A copy of `text`. */
char* paths_copy(const char* text);
/* `folder` joined with `name`, as Path::join: a separator between them
   unless the folder ends with one. */
char* paths_join(const char* folder, const char* name);
/* Whether a separator: '/', and '\\' too on Windows. */
bool paths_is_separator(char c);
/* The folder an example keeps its files in, `name` in the user's own
   temporary folder: the cache folder on Linux, whose temporary folder is
   shared by every user; $TMPDIR (or /tmp) on macOS and the temporary
   folder on Windows, as temp_dir. */
char* paths_example_folder(const char* name);
/* The folder `path` is in, as Path::parent: NULL for a path with no
   folder in it (a bare name, or the root). */
char* paths_parent(const char* path);
/* The home folder, as home_dir: HOME, or the user's entry, on Unix;
   USERPROFILE on Windows. NULL without one. */
char* paths_home(void);
bool paths_exists(const char* path);
bool paths_is_folder(const char* path);
/* A folder and those it's in, as create_dir_all. */
void paths_make_folders(const char* path);
/* fopen, by the C API's path. */
FILE* paths_open(const char* path, const char* mode);

#if defined(_WIN32)
#include <wchar.h>
/* WTF-8 to the W calls' UTF-16 and back, lone surrogates included. */
wchar_t* paths_wide(const char* text);
char* paths_narrow(const wchar_t* text);
#endif

#endif
