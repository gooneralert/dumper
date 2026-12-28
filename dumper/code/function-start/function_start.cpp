#include "code/function-start/function_start.h"
#include "image/load-image/load_image.h"

uint32_t function_start(uint32_t rva) {
    // compilers pad between functions with int3 and align the next entry to 16
    for (uint32_t b = rva & ~0xFu; b > 16; b -= 16)
        if (g_image[b - 1] == 0xCC && g_image[b] != 0xCC)
            return b;
    return 0;
}
