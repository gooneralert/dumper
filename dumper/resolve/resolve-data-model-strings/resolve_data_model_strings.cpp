#include "resolve/resolve-data-model-strings/resolve_data_model_strings.h"
#include "core/add-offset/add_offset.h"
#include "instance/derive-instance-layout/derive_instance_layout.h"
#include "process/read-rstr/read_rstr.h"
#include <string>

void resolve_data_model_strings() {
    // job id is a guid, server ip is "a.b.c.d|port"
    auto is_guid = [](const std::string& s) {
        if (s.size() != 36)
            return false;
        for (size_t i = 0; i < s.size(); i++) {
            bool dash = i == 8 || i == 13 || i == 18 || i == 23;
            if (dash ? s[i] != '-' : !isxdigit((unsigned char)s[i]))
                return false;
        }
        return true;
    };
    auto is_ip = [](const std::string& s) {
        size_t bar = s.find('|');
        if (bar == std::string::npos || bar + 1 >= s.size())
            return false;
        int dots = 0;
        for (size_t i = 0; i < s.size(); i++) {
            if (i == bar)
                continue;
            if (s[i] == '.' && i < bar)
                dots++;
            else if (!isdigit((unsigned char)s[i]))
                return false;
        }
        return dots == 3;
    };
    for (uint32_t o = 0; o < 0x1000; o += 8) {
        std::string s = read_rstr(g_dm + o);
        if (is_guid(s))
            add_offset("DataModel", "JobId", o);
        else if (is_ip(s))
            add_offset("DataModel", "ServerIP", o);
    }
}
