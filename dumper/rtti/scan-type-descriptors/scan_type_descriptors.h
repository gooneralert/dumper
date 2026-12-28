#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

extern std::unordered_map<uint32_t, std::string> g_tds;

void scan_type_descriptors();
