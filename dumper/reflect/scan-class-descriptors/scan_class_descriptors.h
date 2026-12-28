#pragma once
#include <cstdint>
#include <unordered_set>
#include <vector>

extern std::vector<uint64_t> g_class_descs;
extern std::unordered_set<uint64_t> g_class_set;

void scan_class_descriptors();
