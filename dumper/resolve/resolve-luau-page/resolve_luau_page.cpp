#include "resolve/resolve-luau-page/resolve_luau_page.h"
#include "core/add-offset/add_offset.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include <algorithm>
#include <cstdint>
#include <vector>

void resolve_luau_page() {
    // the page capacity, the same value on every page of this allocator
    const uint32_t cap = 0x3fe8;
    std::vector<uint8_t> buf(0x200000);
    std::vector<uint64_t> pages;
    MEMORY_BASIC_INFORMATION mbi{};
    int small = 0;
    for (uint64_t a = 0x10000; a < 0x00007FFFFFFFFFFF && small < 24 && pages.size() < 200 && VirtualQueryEx(g_proc, (LPCVOID)a, &mbi, sizeof(mbi)) == sizeof(mbi); a = (uint64_t)mbi.BaseAddress + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || mbi.Type == MEM_IMAGE || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)))
            continue;
        for (uint64_t o = 0; o < mbi.RegionSize && small < 24 && pages.size() < 200; o += buf.size()) {
            size_t n = (size_t)std::min<uint64_t>(buf.size(), mbi.RegionSize - o);
            if (!read_bytes((uint64_t)mbi.BaseAddress + o, buf.data(), n))
                continue;
            for (size_t i = 0; i + 8 <= n && small < 24 && pages.size() < 200; i += 4) {
                uint32_t size = *(uint32_t*)(buf.data() + i);
                uint32_t block = *(uint32_t*)(buf.data() + i + 4);
                if (size != cap || block < 16 || block > 512 || (block & 7))
                    continue;
                uint64_t s = (uint64_t)mbi.BaseAddress + o + i;
                uint64_t base = s - 0x20;
                uint64_t q0 = 0, q1 = 0;
                uint32_t t0 = 0, t1 = 0;
                if (!read_bytes(base, &q0, 8) || !read_bytes(base + 8, &q1, 8))
                    continue;
                if (q0)
                    read_bytes(q0 + 0x20, &t0, 4);
                if (q1)
                    read_bytes(q1 + 0x20, &t1, 4);
                if (t0 != cap && t1 != cap)
                    continue;
                pages.push_back(base);
                if (block <= 0x40)
                    small++;
            }
        }
    }
    if (pages.size() < 4)
        return;
    add_offset("LuauObject", "page_size", 0x20);
    add_offset("LuauObject", "page_block", 0x24);
    add_offset("LuauGlobal", "page_next_all", 8);
    int at[8] = {};
    int len_at[16] = {};
    int tag[4] = {};
    for (uint64_t base : pages) {
        uint32_t block = 0;
        if (!read_bytes(base + 0x24, &block, 4) || block < 16 || block > 512)
            continue;
        if (block > 0x40)
            continue;
        uint8_t obj[0x40] = {};
        for (int n = 0; n < 8; n++) {
            if (!read_bytes(base + 0x40 + (uint64_t)n * block, obj, block))
                break;
            int len_off = -1;
            for (int off = 0; off + 8 <= (int)block && off < 0x20; off += 4) {
                uint32_t len = *(uint32_t*)(obj + off);
                if (len < 3 || len > 32 || off + 4 + (int)len > (int)block)
                    continue;
                bool ascii = true;
                for (uint32_t k = 0; k < len && ascii; k++)
                    ascii = obj[off + 4 + k] >= 32 && obj[off + 4 + k] < 127;
                if (!ascii)
                    continue;
                len_off = off;
                break;
            }
            if (len_off < 0)
                continue;
            len_at[len_off / 4]++;
            at[0]++;
            for (int b = 0; b < 4; b++)
                if (obj[b] >= 1 && obj[b] <= 15)
                    tag[b]++;
            break;
        }
    }
    int data_pages = at[0];
    if (!data_pages)
        return;
    add_offset("LuauObject", "page_data", 0x40);
    int best = 0, bi = -1;
    for (int i = 0; i < 16; i++)
        if (len_at[i] > best) {
            best = len_at[i];
            bi = i;
        }
    if (best >= 3) {
        add_offset("LuauObject", "string_len", bi * 4);
        add_offset("LuauObject", "string_data", bi * 4 + 4);
    }
    best = 0;
    bi = -1;
    for (int b = 0; b < 4; b++)
        if (tag[b] > best) {
            best = tag[b];
            bi = b;
        }
    if (bi > 0 && best * 2 >= data_pages)
        add_offset("LuauObject", "tt", bi);
}
