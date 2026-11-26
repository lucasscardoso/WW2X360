#include "hal_mem.h"
#include <cstdlib>
#include <cstdio>

#if defined(_WIN32) || defined(_XBOX)
#include <malloc.h>
#endif

namespace hal::mem {

void* alloc_aligned(size_t size, size_t alignment) {
    if (alignment < 32) {
        alignment = 32; // Mínimo recomendado para linhas de cache / DMA
    }
    if (size == 0) {
        size = alignment;
    }

    void* ptr = nullptr;
#if defined(_WIN32) || defined(_XBOX)
    ptr = _aligned_malloc(size, alignment);
#else
    if (posix_memalign(&ptr, alignment, size) != 0) {
        ptr = nullptr;
    }
#endif

    if (!ptr) {
        std::printf("[HAL][MEM][ERR] Falha ao alocar %zu bytes (align=%zu)\n", size, alignment);
    }
    return ptr;
}

void free_aligned(void* ptr) {
    if (!ptr) return;
#if defined(_WIN32) || defined(_XBOX)
    _aligned_free(ptr);
#else
    std::free(ptr);
#endif
}

} // namespace hal::mem