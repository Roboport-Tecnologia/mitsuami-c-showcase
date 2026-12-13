#include "paths.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ui.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

char* paths_copy(const char* text) {
  size_t size = strlen(text) + 1;
  return memcpy(ui_new(size), text, size);
}

bool paths_is_separator(char c) {
#if defined(_WIN32)
  return c == '/' || c == '\\';
#else
  return c == '/';
#endif
}

char* paths_join(const char* folder, const char* name) {
#if defined(_WIN32)
  const char separator = '\\';
#else
  const char separator = '/';
#endif
  size_t a = strlen(folder), b = strlen(name);
  size_t sep = a && !paths_is_separator(folder[a - 1]) ? 1 : 0;
  char* path = ui_new(a + sep + b + 1);
  memcpy(path, folder, a);
  if (sep) path[a] = separator;
  memcpy(path + a + sep, name, b + 1);
  return path;
}

#if defined(_WIN32)
wchar_t* paths_wide(const char* text) {
  const unsigned char* s = (const unsigned char*)text;
  /* At most a unit per byte. */
  wchar_t* out = ui_new((strlen(text) + 1) * sizeof *out);
  size_t n = 0;
  while (*s) {
    uint32_t c;
    if (s[0] < 0x80) {
      c = *s++;
    } else if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
      c = ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
      s += 2;
    } else if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 &&
               (s[2] & 0xC0) == 0x80) {
      /* A surrogate's three bytes too: WTF-8 keeps a lone one. */
      c = ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) |
          (s[2] & 0x3F);
      s += 3;
    } else if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 &&
               (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
      c = ((uint32_t)(s[0] & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) |
          ((uint32_t)(s[2] & 0x3F) << 6) | (s[3] & 0x3F);
      s += 4;
    } else {
      c = 0xFFFD;
      s++;
    }
    if (c >= 0x10000) {
      c -= 0x10000;
      out[n++] = (wchar_t)(0xD800 + (c >> 10));
      out[n++] = (wchar_t)(0xDC00 + (c & 0x3FF));
    } else {
      out[n++] = (wchar_t)c;
    }
  }
  out[n] = 0;
  return out;
}

char* paths_narrow(const wchar_t* text) {
  /* At most three bytes a unit. */
  char* out = ui_new(wcslen(text) * 3 + 1);
  unsigned char* o = (unsigned char*)out;
  for (const wchar_t* w = text; *w; w++) {
    uint32_t c = (uint16_t)*w;
    if (c >= 0xD800 && c < 0xDC00 && w[1] >= 0xDC00 && w[1] < 0xE000) {
      c = 0x10000 + ((c - 0xD800) << 10) + ((uint32_t)w[1] - 0xDC00);
      w++;
    }
    if (c < 0x80) {
      *o++ = (unsigned char)c;
    } else if (c < 0x800) {
      *o++ = (unsigned char)(0xC0 | (c >> 6));
      *o++ = (unsigned char)(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
      *o++ = (unsigned char)(0xE0 | (c >> 12));
      *o++ = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
      *o++ = (unsigned char)(0x80 | (c & 0x3F));
    } else {
      *o++ = (unsigned char)(0xF0 | (c >> 18));
      *o++ = (unsigned char)(0x80 | ((c >> 12) & 0x3F));
      *o++ = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
      *o++ = (unsigned char)(0x80 | (c & 0x3F));
    }
  }
  *o = 0;
  return out;
}
#endif

char* paths_example_folder(const char* name) {
#if defined(_WIN32)
  wchar_t temp[MAX_PATH + 2];
  DWORD n = GetTempPathW((DWORD)UI_LEN(temp), temp);
  char* base = paths_narrow(n && n < UI_LEN(temp) ? temp : L"");
#elif defined(__APPLE__)
  const char* tmpdir = getenv("TMPDIR");
  char* base = paths_copy(tmpdir && tmpdir[0] ? tmpdir : "/tmp");
#else
  const char* cache = getenv("XDG_CACHE_HOME");
  char* base;
  if (cache && cache[0] == '/') {
    base = paths_copy(cache);
  } else {
    char* home = paths_home();
    base = paths_join(home ? home : "", ".cache");
    free(home);
  }
#endif
  char* path = paths_join(base, name);
  free(base);
  return path;
}

char* paths_parent(const char* path) {
  size_t n = strlen(path);
  /* The last part, past any separators it ends with. */
  while (n > 1 && paths_is_separator(path[n - 1])) n--;
  while (n && !paths_is_separator(path[n - 1])) n--;
  if (n == 0 || path[n] == '\0') return NULL;
  /* The folder: up to the separators before the last part, a root
     keeping its own ("/a" is in "/", "C:\\a" in "C:\\"). */
  size_t end = n;
  while (end > 0 && paths_is_separator(path[end - 1])) end--;
  if (end == 0) end = 1;
#if defined(_WIN32)
  else if (end == 2 && path[1] == ':')
    end = 3;
#endif
  char* parent = ui_new(end + 1);
  memcpy(parent, path, end);
  parent[end] = '\0';
  return parent;
}

char* paths_home(void) {
#if defined(_WIN32)
  const wchar_t* home = _wgetenv(L"USERPROFILE");
  return home && home[0] ? paths_narrow(home) : NULL;
#else
  const char* home = getenv("HOME");
  if (home && home[0]) return paths_copy(home);
  struct passwd* user = getpwuid(getuid());
  return user && user->pw_dir && user->pw_dir[0] ? paths_copy(user->pw_dir)
                                                 : NULL;
#endif
}

bool paths_exists(const char* path) {
#if defined(_WIN32)
  wchar_t* w = paths_wide(path);
  bool there = GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES;
  free(w);
  return there;
#else
  struct stat info;
  return stat(path, &info) == 0;
#endif
}

bool paths_is_folder(const char* path) {
#if defined(_WIN32)
  wchar_t* w = paths_wide(path);
  DWORD attributes = GetFileAttributesW(w);
  free(w);
  return attributes != INVALID_FILE_ATTRIBUTES &&
         (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
  struct stat info;
  return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
}

void paths_make_folders(const char* path) {
  if (paths_exists(path)) return;
  /* The folder it's in, first. */
  size_t n = strlen(path);
  while (n && paths_is_separator(path[n - 1])) n--;
  while (n && !paths_is_separator(path[n - 1])) n--;
  while (n > 1 && paths_is_separator(path[n - 1])) n--;
  if (n > 0) {
    char* parent = paths_copy(path);
    parent[n] = '\0';
    paths_make_folders(parent);
    free(parent);
  }
#if defined(_WIN32)
  wchar_t* w = paths_wide(path);
  CreateDirectoryW(w, NULL);
  free(w);
#else
  mkdir(path, 0777);
#endif
}

FILE* paths_open(const char* path, const char* mode) {
#if defined(_WIN32)
  wchar_t* w = paths_wide(path);
  wchar_t* m = paths_wide(mode);
  FILE* file = _wfopen(w, m);
  free(w);
  free(m);
  return file;
#else
  return fopen(path, mode);
#endif
}
