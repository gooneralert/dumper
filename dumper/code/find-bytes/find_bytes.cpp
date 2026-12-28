#include "code/find-bytes/find_bytes.h"
#include "image/find-section/find_section.h"
#include "image/load-image/load_image.h"
#include <cstdlib>
#include <string>

std::vector<uint32_t> find_bytes(const char* sig) {
    std::vector<int> pat;
    for (const char* p = sig; *p;) {
        if (*p == ' ') {
            p++;
        } else if (*p == '?') {
            pat.push_back(-1);
            p += 2;
        } else {
            pat.push_back((int)strtoul(std::string(p, 2).c_str(), nullptr, 16));
            p += 2;
        }
    }
    uint32_t rva = 0, size = 0;
    find_section(".text", rva, size);
    const uint8_t* d = g_image.data();
    std::vector<uint32_t> out;
    for (uint32_t i = rva; i + pat.size() <= rva + size; i++) {
        if (pat[0] >= 0 && d[i] != pat[0])
            continue;
        size_t k = 1;
        while (k < pat.size() && (pat[k] < 0 || d[i + k] == pat[k]))
            k++;
        if (k == pat.size())
            out.push_back(i);
    }
    return out;
}
