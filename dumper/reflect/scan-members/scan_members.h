#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Member {
    uint64_t addr;
    std::string rtti;
};

extern std::vector<Member> g_members;

void scan_members();
