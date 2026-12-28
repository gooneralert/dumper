#include "process/read-rstr/read_rstr.h"
#include "layout/probe-string/probe_string.h"
#include "process/read-bytes/read_bytes.h"
#include "process/read-qword/read_qword.h"

std::string read_rstr(uint64_t obj) {
    uint64_t size = read_qword(obj + g_str_size);
    uint64_t cap = read_qword(obj + g_str_cap);
    if (size > 512)
        return {};
    std::string s(size, '\0');
    uint64_t src = cap > g_str_sso ? read_qword(obj) : obj;
    if (!read_bytes(src, &s[0], size))
        return {};
    return s;
}
