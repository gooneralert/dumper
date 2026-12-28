#pragma once
#include <cstdint>
#include <unordered_map>

extern std::unordered_map<uint32_t, uint32_t> g_locators;

void scan_locators();
