// Every theme of src/ui/Theme.h: the colours drawn on each other keep a legible contrast (WCAG ratio), and the codes of
// the "theme" setting are unique. Run by tests/ui/theme_check.sh.
#include "ui/Theme.h"
#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>
static double channel(uint32_t v) {
  double c = v / 255.0;
  return c <= .03928 ? c / 12.92 : pow((c + .055) / 1.055, 2.4);
}
static double light(uint32_t c) { return .2126 * channel(c >> 16 & 255) + .7152 * channel(c >> 8 & 255) + .0722 * channel(c & 255); }
static double contrast(uint32_t a, uint32_t b) {
  double x = light(a) + .05, y = light(b) + .05;
  return x > y ? x / y : y / x;
}
static int failures = 0;
static const Theme* T;
static void need(const char* what, uint32_t front, uint32_t back, double least) {
  if(T->light == Light::Red && least > 2.5) least = 2.5; // pure red on black is 5.3:1 at most: its levels lie closer together
  double c = contrast(front, back);
  if(c >= least) return;
  printf("FAIL %s: %s %06x on %06x is %.2f:1, at least %.1f:1\n", T->name, what, unsigned(front), unsigned(back), c, least);
  failures++;
}
#define ON(front, back, least) need(#front " on " #back, T->front, T->back, least)
int main() {
  for(unsigned i = 0; i < themeCount; i++) {
    T = themes[i];
    for(unsigned j = 0; j < i; j++)
      if(!strcmp(themes[j]->code, T->code)) printf("FAIL two themes have the code %s\n", T->code), failures++;
    for(uint32_t back : {T->surfacePage, T->surfaceBar, T->surfaceCard, T->surfaceFocus, T->surfaceSubbar, T->surfaceWell}) {
      need("textPrimary on a surface", T->textPrimary, back, 7);
      need("textMuted on a surface", T->textMuted, back, 4.5);
      need("textSubtle on a surface", T->textSubtle, back, 3.8);
    }
    for(uint32_t state : {T->accent, T->secondary, T->tertiary, T->favourite, T->info, T->ok, T->warn, T->alert, T->bad}) {
      need("a category or state on the page", state, T->surfacePage, 3.5);
      need("a category or state on a card", state, T->surfaceCard, 3.5);
    }
    for(uint32_t tint : {T->accentDeep, T->secondaryDeep, T->infoDeep, T->okDeep, T->warnDeep, T->badDeep}) need("textPrimary on a tint", T->textPrimary, tint, 6);
    ON(accent, accentDeep, 3);
    ON(secondary, secondaryDeep, 3);
    ON(info, infoDeep, 3);
    ON(warn, warnDeep, 3);
    ON(textPrimary, border, 4.5); // key caps
    ON(surfaceSelect, surfacePage, 4.5);
    ON(onSelect, surfaceSelect, 4.5);
    ON(onSelectMuted, surfaceSelect, 3.5);
    ON(textPrimary, badgeOnSelect, 4.5);
    for(uint32_t fill : {T->accent, T->warn, T->bad, T->mapRoute, T->graphicPrimary, T->ok}) need("onFill on a fill", T->onFill, fill, 4.5);
    ON(onBad, bad, 2.9);
    for(unsigned k = 0; k < 8; k++) {
      need("an avatar's initial", T->textPrimary, T->avatarHues[k], 3);
      need("a sender's name", T->authorHues[k], T->surfacePage, 3.5);
    }
  }
  if(!failures) printf("PASS %u themes: contrast and codes\n", themeCount);
  return failures != 0;
}
