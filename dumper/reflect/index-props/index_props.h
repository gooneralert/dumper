#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

struct PropEntry {
    uint64_t off;
    uint64_t off1;
    uint64_t off2;
    bool ok;
    bool ind;
    bool chain;
    bool ref;
    uint32_t mask;
};

extern std::unordered_map<std::string, PropEntry> g_props;

void index_props();
