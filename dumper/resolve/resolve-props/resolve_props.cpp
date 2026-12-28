#include "resolve/resolve-props/resolve_props.h"
#include "core/add-offset/add_offset.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include "reflect/index-props/index_props.h"
#include "reflect/scan-class-descriptors/scan_class_descriptors.h"
#include "resolve/prop-rows/prop_rows.h"
#include <unordered_map>

void resolve_props() {
    std::unordered_map<std::string, uint64_t> cds;
    for (uint64_t cd : g_class_descs)
        cds[read_rstr(read_qword(cd + g_cd_name))] = cd;
    for (size_t i = 0; i < g_prop_rows_n; i++) {
        const char* const* r = g_prop_rows[i];
        auto c = cds.find(r[0]);
        // the property belongs to the nearest class that declares it
        uint64_t cd = c == cds.end() ? 0 : c->second;
        for (int depth = 0; cd && depth < 32; depth++, cd = read_qword(cd + g_cd_base)) {
            auto it = g_props.find(read_rstr(read_qword(cd + g_cd_name)) + "." + r[1]);
            if (it == g_props.end())
                continue;
            if (it->second.ok && (!it->second.ind || it->second.ref))
                add_offset(r[0], r[1], it->second.off);
            break;
        }
    }
}
