#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "rtti/find-vtable/find_vtable.h"

std::vector<uint64_t> g_class_descs;
std::unordered_set<uint64_t> g_class_set;

void scan_class_descriptors() {
    std::unordered_set<uint64_t> vts;
    for (uint32_t v : find_vtable(".?AVClassDescriptor@Reflection@RBX@@"))
        vts.insert(g_base + v);
    uint32_t rva = 0, size = 0;
    find_section(".data", rva, size);
    for (uint32_t s = rva; s + 8 <= rva + size; s += 8) {
        if (!vts.count(*(const uint64_t*)(g_image.data() + s)))
            continue;
        g_class_descs.push_back(g_base + s);
        g_class_set.insert(g_base + s);
    }
}
