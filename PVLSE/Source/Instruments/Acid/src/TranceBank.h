#pragma once
#include <cstddef>
namespace pae {
struct TranceEntry {const char* title;const unsigned char* bytes;int size;};
bool isOriginalJale(const void*,std::size_t);
extern const TranceEntry tranceBank[75];
}
