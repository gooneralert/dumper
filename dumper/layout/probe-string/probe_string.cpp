#include "layout/probe-string/probe_string.h"
#include "core/add-offset/add_offset.h"
#include <string>

uint32_t g_str_size;
uint32_t g_str_cap;
uint32_t g_str_sso;

void probe_string() {
    std::string s(40, 'a');
    s.reserve(100);
    const uint64_t* w = (const uint64_t*)&s;
    for (uint32_t i = 0; i < sizeof(s) / 8; i++) {
        if (w[i] == s.size())
            g_str_size = i * 8;
        if (w[i] == s.capacity())
            g_str_cap = i * 8;
    }
    g_str_sso = (uint32_t)std::string().capacity();
    add_offset("RobloxString", "Size", g_str_size);
    add_offset("RobloxString", "SsoCapacity", g_str_sso);
}
