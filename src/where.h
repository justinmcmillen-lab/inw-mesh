// Is this DM a request for our position? (".", "where", "Where are you?", "!gps", "location")
// Plain C++ so it can be tested on a computer: tools/test_where.cpp.
#pragma once
#include <ctype.h>
#include <string.h>
#include <initializer_list>

inline bool isWhere(const char* text) {
  // Just "." is the quick way to ask.
  const char* dot = text;
  while (*dot == ' ' || *dot == '\n' || *dot == '\r' || *dot == '\t') dot++;
  if (*dot == '.' && !dot[1 + strspn(dot + 1, " \r\n\t")]) return true;
  char w[20];
  size_t n = 0;
  while (*text && (isspace((unsigned char)*text) || *text == '!' || *text == '/')) text++;
  for (; *text; text++) {
    if (n >= sizeof(w) - 1) return false;            // longer than any of them: ordinary chat
    w[n++] = (char)tolower((unsigned char)*text);
  }
  while (n && (isspace((unsigned char)w[n - 1]) || strchr("?!.", w[n - 1]))) n--;
  w[n] = 0;
  for (const char* k : {"where", "where are you", "gps", "location"}) if (!strcmp(w, k)) return true;
  return false;
}
