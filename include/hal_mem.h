#pragma once
#include <cstddef>
#include <cstdint>

namespace hal::mem {
    void* alloc_aligned(size_t size, size_t alignment = 128);
    void  free_aligned(void* ptr);
}