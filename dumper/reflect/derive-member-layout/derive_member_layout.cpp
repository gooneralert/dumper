#include "reflect/derive-member-layout/derive_member_layout.h"
#include "core/add-offset/add_offset.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include "reflect/scan-members/scan_members.h"
#include "rtti/rtti-of/rtti_of.h"
#include <map>
#include <set>
#include <string>

uint32_t g_m_name;
uint32_t g_m_owner;
uint32_t g_m_acc;
uint32_t g_m_acc_alt;

void derive_member_layout() {
    auto ident = [](const std::string& s) {
        if (s.empty())
            return false;
        for (char c : s)
            if (!isalnum((unsigned char)c) && c != '_')
                return false;
        return true;
    };
    auto is_acc = [](uint64_t p) {
        const std::string* r = rtti_of(p);
        return r && (r->find("GetSetImpl") != std::string::npos || r->find("GetImpl") != std::string::npos) && r->find("Style") == std::string::npos;
    };
    std::vector<uint64_t> props;
    for (const Member& m : g_members)
        if (m.rtti.find("PropDescriptor@V") != std::string::npos)
            props.push_back(m.addr);
    std::map<uint32_t, std::set<std::string>> names;
    std::map<uint32_t, int> owners, accs, alts;
    for (uint64_t d : props) {
        for (uint32_t o = 8; o < 0x100; o += 8) {
            uint64_t p = read_qword(d + o);
            if (g_class_set.count(p))
                owners[o]++;
            else if (is_acc(p))
                accs[o]++;
            else if (o < 0x40 && ident(read_rstr(p)))
                names[o].insert(read_rstr(p));
        }
    }
    size_t best = 0;
    for (const auto& kv : names)
        if (kv.second.size() > best) {
            best = kv.second.size();
            g_m_name = kv.first;
        }
    int top = 0;
    for (const auto& kv : owners)
        if (kv.second > top) {
            top = kv.second;
            g_m_owner = kv.first;
        }
    top = 0;
    for (const auto& kv : accs)
        if (kv.second > top) {
            top = kv.second;
            g_m_acc = kv.first;
        }
    for (uint64_t d : props) {
        if (is_acc(read_qword(d + g_m_acc)))
            continue;
        for (uint32_t o = g_m_acc + 8; o < g_m_acc + 0x20; o += 8)
            if (is_acc(read_qword(d + o)))
                alts[o]++;
    }
    top = 0;
    for (const auto& kv : alts)
        if (kv.second > top) {
            top = kv.second;
            g_m_acc_alt = kv.first;
        }
    add_offset("Reflection", "DescName", g_m_name);
    add_offset("Reflection", "DescOwner", g_m_owner);
    add_offset("Reflection", "PropAccessor", g_m_acc);
    add_offset("Reflection", "PropAccessorAlt", g_m_acc_alt);
}
