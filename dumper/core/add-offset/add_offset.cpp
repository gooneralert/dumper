#include "core/add-offset/add_offset.h"

std::vector<Offset> g_offsets;

void add_offset(const char* ns, const char* name, uint64_t value) {
    for (const Offset& o : g_offsets)
        if (o.ns == ns && o.name == name)
            return;
    g_offsets.push_back({ ns, name, value });
}
