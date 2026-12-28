#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

extern std::unordered_map<std::string, std::vector<uint32_t>> g_vtables;
extern std::unordered_map<uint32_t, std::string> g_vtable_names;

void scan_vtables();
