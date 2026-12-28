#pragma once
#include <cstdint>

struct Decoded {
    bool ok;
    bool ind;
    bool chain;
    uint32_t mask;
    uint64_t off;
    uint64_t off1;
    uint64_t off2;
    // false: the stubs are hidden, off and off1 are relative to the subobject of the getter
    bool known;
    int64_t adj;
    bool content;
    int64_t url;
};

Decoded decode_accessor(uint64_t acc);
