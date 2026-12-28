#include "reflect/find-bound-func/find_bound_func.h"
#include "process/read-qword/read_qword.h"
#include "process/read-rstr/read_rstr.h"
#include "reflect/derive-class-layout/derive_class_layout.h"
#include "reflect/derive-member-layout/derive_member_layout.h"
#include "reflect/scan-members/scan_members.h"

uint64_t find_bound_func(const char* klass, const char* name, const char* sub) {
    for (const Member& m : g_members) {
        if (m.rtti.find("FuncDesc@V") == std::string::npos || m.rtti.find(sub) == std::string::npos)
            continue;
        if (read_rstr(read_qword(m.addr + g_m_name)) != name)
            continue;
        if (read_rstr(read_qword(read_qword(m.addr + g_m_owner) + g_cd_name)) != klass)
            continue;
        return m.addr;
    }
    return 0;
}
