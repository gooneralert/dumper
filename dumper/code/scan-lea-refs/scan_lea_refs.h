#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

extern std::unordered_map<uint32_t, std::vector<uint32_t>> g_lea;

void scan_lea_refs();
