#include "resolve/resolve-sky/resolve_sky.h"
#include "code/function-start/function_start.h"
#include "code/scan-lea-refs/scan_lea_refs.h"
#include "core/add-offset/add_offset.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include <algorithm>
#include <cstring>
#include <vector>

void resolve_sky() {
    uint32_t rr = 0, rs = 0, tr = 0, ts = 0;
    if (!find_section(".rdata", rr, rs) || !find_section(".text", tr, ts))
        return;
    const uint8_t* d = g_image.data();
    auto literal = [&](const char* s) -> uint32_t {
        size_t n = strlen(s);
        for (uint32_t i = rr; i + n + 1 < rr + rs; i++)
            if ((i == rr || d[i - 1] == 0) && !memcmp(d + i, s, n + 1))
                return i;
        return 0;
    };
    auto next_fn = [&](uint32_t from) -> uint32_t {
        for (uint32_t a = (from + 16) & ~0xFu; a + 1 < tr + ts; a += 16)
            if (d[a - 1] == 0xCC && d[a - 2] == 0xCC && d[a] != 0xCC && d[a] != 0)
                return a;
        return 0;
    };
    uint32_t skyvs = literal("SkyVS");
    auto at = g_lea.find(skyvs);
    if (!skyvs || at == g_lea.end())
        return;
    std::vector<uint32_t> fns;
    for (uint32_t site : at->second) {
        uint32_t f = function_start(site);
        if (f && std::find(fns.begin(), fns.end(), f) == fns.end())
            fns.push_back(f);
    }
    if (fns.empty())
        return;
    std::sort(fns.begin(), fns.end());
    uint32_t setup = fns.back();
    uint32_t after = next_fn(setup);
    if (!after)
        return;
    uint32_t setup_end = after;
    while (setup_end > setup && d[setup_end - 1] == 0xCC)
        setup_end--;
    add_offset("Sky", "Setup", setup);
    add_offset("Sky", "SetupEnd", setup_end);
    uint32_t alt = fns.size() > 1 ? fns.front() : 0;
    if (alt && alt < setup)
        add_offset("Sky", "SetupAlt", alt);
    uint32_t advs = literal("AdvSkyVS");
    uint32_t adv = 0;
    if (advs) {
        auto ls = g_lea.find(advs);
        if (ls != g_lea.end())
            for (uint32_t site : ls->second) {
                uint32_t f = function_start(site);
                if (f && f > setup && (!adv || f < adv))
                    adv = f;
            }
    }
    if (adv) {
        add_offset("Sky", "AdvSky", adv);
        uint32_t dend = next_fn(adv);
        if (dend)
            add_offset("Sky", "DrawEnd", dend);
    }
    auto calls = [&](uint32_t lo, uint32_t hi, std::vector<uint32_t>& out) {
        for (uint32_t i = lo; i + 5 < hi; i++) {
            if (d[i] != 0xE8)
                continue;
            int64_t t = (int64_t)i + 5 + *(const int32_t*)(d + i + 1);
            if (t > after && t < tr + ts && function_start((uint32_t)t) == (uint32_t)t && std::find(out.begin(), out.end(), (uint32_t)t) == out.end())
                out.push_back((uint32_t)t);
        }
    };
    std::vector<uint32_t> from, prior;
    calls(setup, after, from);
    uint32_t lo = alt ? alt : (setup > 0x3000 ? setup - 0x3000 : tr);
    uint32_t hi = alt ? next_fn(alt) : setup;
    if (!hi || hi > setup)
        hi = setup;
    calls(lo, hi, prior);
    uint32_t draw = 0;
    for (uint32_t t : from) {
        if (std::find(prior.begin(), prior.end(), t) == prior.end())
            continue;
        if (!draw)
            draw = t;
        else if (t != draw) {
            draw = 0;
            break;
        }
    }
    if (draw)
        add_offset("Sky", "Draw", draw);
}
