#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hal::fs {
    void set_base_path(const std::string& base_path);
    bool exists(const std::string& rel_path);
    bool read_all_bytes_aligned(const std::string& rel_path, std::vector<uint8_t>& out_data, size_t alignment = 128);
}