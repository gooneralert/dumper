#pragma once
#include <cstdint>

bool find_section(const char* name, uint32_t& rva, uint32_t& size);
