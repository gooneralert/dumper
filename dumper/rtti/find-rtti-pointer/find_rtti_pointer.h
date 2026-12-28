#pragma once
#include <cstdint>

bool find_rtti_pointer(uint64_t obj, const char* rtti, uint32_t max, uint32_t& off);
