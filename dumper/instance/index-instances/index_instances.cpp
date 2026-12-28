#include "instance/index-instances/index_instances.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include <unordered_set>

std::unordered_map<std::string, std::vector<uint64_t>> g_inst;

void index_instances() {
    std::vector<uint64_t> queue = { g_dm };
    std::unordered_set<uint64_t> seen;
    for (size_t h = 0; h < queue.size() && seen.size() < 100000; h++) {
        uint64_t a = queue[h];
        if (!a || !seen.insert(a).second)
            continue;
        std::vector<uint64_t>& v = g_inst[read_rstr(read_qword(read_qword(a + g_i_cd) + g_cd_name))];
        if (v.size() < 64)
            v.push_back(a);
        uint64_t p = read_qword(a + g_i_children);
        uint64_t b = read_qword(p), e = read_qword(p + sizeof(void*));
        for (; b && b < e && e - b < 0x400000; b += g_i_stride)
            queue.push_back(read_qword(b));
    }
}
