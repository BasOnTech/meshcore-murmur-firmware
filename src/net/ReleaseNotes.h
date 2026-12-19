#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>
// What changed per version, as the site writes it for the boards (firmware/changes.txt, board_text() in
// tools/site/changelog.py), newest version first, one thing per line:
//   # 1.13.0 2026-12-16    a version and its date
//   + text                 new
//   * text                 fixed
//   > text                 faster
// A line that starts otherwise is skipped, so later firmware can be told more.
namespace notes {
constexpr size_t Max = 16 * 1024; // the site stays below it (BOARD_MAX); of a longer list the start is kept
inline bool newer(const char* v, const char* than) {
  unsigned a[3] = {}, c[3] = {};
  if(sscanf(v, "%u.%u.%u", a, a + 1, a + 2) != 3 || sscanf(than, "%u.%u.%u", c, c + 1, c + 2) != 3) return false;
  for(int i = 0; i < 3; i++)
    if(a[i] != c[i]) return a[i] > c[i];
  return false;
}
// Cuts TEXT (SIZE bytes, with room for a 0 after them) before the first version that is not newer than INSTALLED and
// after its last whole line. Returns what is left; 0: not a list of changes, or nothing newer.
inline size_t keepNewer(char* text, size_t size, const char* installed) {
  text[size] = 0;
  size = strlen(text);
  while(size && text[size - 1] != '\n') size--;
  text[size] = 0;
  if(strncmp(text, "# ", 2)) size = 0;
  for(char* p = text; size && p < text + size; p = strchr(p, '\n') + 1)
    if(!strncmp(p, "# ", 2) && !newer(p + 2, installed)) size = p - text;
  text[size] = 0;
  return size;
}
}
