#include "reflect/derive-class-layout/derive_class_layout.h"
#include "core/add-offset/add_offset.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include <map>
#include <set>
#include <string>

uint32_t g_cd_name;
uint32_t g_cd_base;

void derive_class_layout() {
    auto ident = [](const std::string& s) {
        if (s.empty())
            return false;
        for (char c : s)
            if (!isalnum((unsigned char)c) && c != '_')
                return false;
        return true;
    };
    std::map<uint32_t, std::set<std::string>> names;
    std::map<uint32_t, int> bases;
    for (uint64_t cd : g_class_descs) {
        for (uint32_t o = 8; o < 0x400; o += 8) {
            uint64_t p = read_qword(cd + o);
            if (p == cd)
                continue;
            if (g_class_set.count(p)) {
                bases[o]++;
                continue;
            }
            if (o >= 0x40)
                continue;
            std::string s = read_rstr(p);
            if (ident(s))
                names[o].insert(s);
        }
    }
    size_t best = 0;
    for (const auto& kv : names)
        if (kv.second.size() > best) {
            best = kv.second.size();
            g_cd_name = kv.first;
        }
    int top = 0;
    for (const auto& kv : bases)
        if (kv.second > top) {
            top = kv.second;
            g_cd_base = kv.first;
        }
    add_offset("Instance", "ClassName", g_cd_name);
    add_offset("Reflection", "ClassBase", g_cd_base);
}
