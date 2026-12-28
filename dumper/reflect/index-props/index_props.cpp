#include "reflect/index-props/index_props.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/decode-accessor/decode_accessor.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include "reflect/derive-member-layout/derive_member_layout.h"
#include "reflect/scan-members/scan_members.h"
#include "rtti/base-offset/base_offset.h"
#include "rtti/rtti-of/rtti_of.h"
#include <map>
#include <vector>

std::unordered_map<std::string, PropEntry> g_props;

void index_props() {
    // a hidden stub moves the instance to the class that owns the getter, that is the base class offset from rtti
    std::unordered_map<std::string, int64_t> adjs;
    // content props point at the url string, its place inside a content comes from the getters that copy it inline
    std::vector<std::string> contents;
    std::map<int64_t, int> urls;
    for (const Member& m : g_members) {
        if (m.rtti.find("PropDescriptor@V") == std::string::npos)
            continue;
        std::string klass = read_rstr(read_qword(read_qword(m.addr + g_m_owner) + g_cd_name));
        std::string name = read_rstr(read_qword(m.addr + g_m_name));
        uint64_t acc = 0;
        const std::string* r = nullptr;
        for (uint32_t o = g_m_acc; o < g_m_acc + 0x20 && !acc; o += 8) {
            uint64_t p = read_qword(m.addr + o);
            r = rtti_of(p);
            if (r && (r->find("GetSetImpl") != std::string::npos || r->find("GetImpl") != std::string::npos) && r->find("Style") == std::string::npos)
                acc = p;
        }
        if (klass.empty() || name.empty() || !acc)
            continue;
        Decoded d = decode_accessor(acc);
        if (!d.known) {
            size_t a = r->find("@P8");
            size_t c = r->find("PropDescriptor@V");
            int64_t adj = -1;
            if (a != std::string::npos && c != std::string::npos) {
                std::string owner = r->substr(a + 3, r->find("@@", a) - a - 3);
                std::string desc = r->substr(c + 16, r->find("@@", c) - c - 16);
                auto it = adjs.find(owner + "|" + desc);
                adj = it != adjs.end() ? it->second : (adjs[owner + "|" + desc] = base_offset(desc, owner));
            }
            d.off += adj;
            d.off1 += adj;
            if (adj < 0 || (int64_t)d.off < 0) {
                d.ok = false;
                d.chain = false;
            }
        }
        auto it = g_props.find(klass + "." + name);
        if (it == g_props.end() || (!it->second.ok && d.ok)) {
            g_props[klass + "." + name] = { d.off, d.off1, d.off2, d.ok, d.ind, d.chain, m.rtti.find("RefPropDescriptor") != std::string::npos, d.mask };
            if (d.ok && d.content)
                contents.push_back(klass + "." + name);
        }
        if (d.ok && d.content && d.url > 0)
            urls[d.url]++;
    }
    int64_t url = 0;
    int top = 0;
    for (const auto& kv : urls)
        if (kv.second > top) {
            top = kv.second;
            url = kv.first;
        }
    for (const std::string& k : contents) {
        g_props[k].off += url;
        g_props[k].ok = url != 0;
    }
    // a content prop XContent shares its content with the older X, XId or XID prop, whose getter may be hidden
    for (const std::string& k : contents) {
        const PropEntry e = g_props[k];
        if (!e.ok || k.size() < 7 || k.compare(k.size() - 7, 7, "Content") != 0)
            continue;
        std::string base = k.substr(0, k.size() - 7);
        for (const std::string& twin : { base, base + "Id", base + "ID" }) {
            auto it = g_props.find(twin);
            if (it != g_props.end() && !it->second.ok)
                it->second = e;
        }
    }
}
