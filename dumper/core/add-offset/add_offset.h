#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Offset {
    std::string ns;
    std::string name;
    uint64_t value;
};

extern std::vector<Offset> g_offsets;

void add_offset(const char* ns, const char* name, uint64_t value);
