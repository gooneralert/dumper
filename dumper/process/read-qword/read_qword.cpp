#include "process/read-qword/read_qword.h"
#include "process/read-bytes/read_bytes.h"

uint64_t read_qword(uint64_t addr) {
    uint64_t v = 0;
    read_bytes(addr, &v, 8);
    return v;
}
