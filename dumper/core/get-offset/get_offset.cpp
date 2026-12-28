#include "core/get-offset/get_offset.h"
#include "core/add-offset/add_offset.h"

uint64_t get_offset(const char* ns, const char* name) {
    for (const Offset& o : g_offsets)
        if (o.ns == ns && o.name == name)
            return o.value;
    return 0;
}
