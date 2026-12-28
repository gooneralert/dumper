#include "code/decode-insn/decode_insn.h"
#include "image/load-image/load_image.h"
#include "process/attach/attach.h"
#include "process/read-bytes/read_bytes.h"
#include <algorithm>
#include <cstring>

bool decode_insn(uint64_t addr, ZydisDecodedInstruction& insn, ZydisDecodedOperand* ops) {
    static ZydisDecoder dec;
    static bool ready = false;
    if (!ready) {
        ZydisDecoderInit(&dec, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
        ready = true;
    }
    uint8_t buf[16] = {};
    size_t n = 16;
    if ((addr & 0xFFF) + n > 0x1000)
        n = 0x1000 - (addr & 0xFFF);
    if (addr >= g_base && addr + n <= g_base + g_size) {
        // the image holds every code page seen so far, a page that never came back is all zeros
        memcpy(buf, &g_image[addr - g_base], n);
        if (std::all_of(buf, buf + n, [](uint8_t b) { return !b; }))
            return false;
    } else if (!read_bytes(addr, buf, n)) {
        return false;
    }
    return ZYAN_SUCCESS(ZydisDecoderDecodeFull(&dec, buf, n, &insn, ops));
}
