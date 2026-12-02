#pragma once
#include <stddef.h>
// A name from a fixed table by an index that came from storage, the radio or an older/newer firmware's file:
// "unknown" past the table's end instead of reading past it.
template <class T, size_t N>
const char* nameAt(T (&names)[N], unsigned i) { return i < N ? names[i] : "unknown"; }
