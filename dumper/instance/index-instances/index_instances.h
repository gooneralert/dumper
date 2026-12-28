#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

extern std::unordered_map<std::string, std::vector<uint64_t>> g_inst;

void index_instances();
