#include "hal_fs.h"
#include "hal_mem.h"
#include <cstdio>
#include <cstring>

namespace hal::fs {

namespace {
#if defined(_XBOX)
    std::string g_base_path = "game:\\assets\\";
#else
    std::string g_base_path = "C:\\ww2x360\\gcm_extract\\";
#endif

    std::string normalize_join(const std::string& base, const std::string& rel) {
        std::string clean_rel = rel;
        for (char& c : clean_rel) {
            if (c == '/') c = '\\';
        }
        while (!clean_rel.empty() && (clean_rel[0] == '\\')) {
            clean_rel.erase(clean_rel.begin());
        }
        if (!base.empty() && base.back() != '\\') {
            return base + "\\" + clean_rel;
        }
        return base + clean_rel;
    }
} // namespace

void set_base_path(const std::string& base_path) {
    g_base_path = base_path;
}

bool exists(const std::string& rel_path) {
    std::string full = normalize_join(g_base_path, rel_path);
    FILE* fp = std::fopen(full.c_str(), "rb");
    if (!fp) return false;
    std::fclose(fp);
    return true;
}

bool read_all_bytes_aligned(const std::string& rel_path, std::vector<uint8_t>& out_data, size_t alignment) {
    std::string full = normalize_join(g_base_path, rel_path);
    FILE* fp = std::fopen(full.c_str(), "rb");
    if (!fp) {
        std::printf("[HAL][FS][ERR] Nao foi possivel abrir: %s\n", full.c_str());
        return false;
    }

    if (std::fseek(fp, 0, SEEK_END) != 0) {
        std::fclose(fp);
        return false;
    }
    long sz = std::ftell(fp);
    if (sz <= 0) {
        std::fclose(fp);
        return false;
    }
    std::rewind(fp);

    size_t raw_size = static_cast<size_t>(sz);
    size_t padded_size = ((raw_size + alignment - 1) / alignment) * alignment;

    uint8_t* buf = static_cast<uint8_t*>(hal::mem::alloc_aligned(padded_size, alignment));
    if (!buf) {
        std::fclose(fp);
        return false;
    }
    std::memset(buf, 0, padded_size);

    size_t read_bytes = std::fread(buf, 1, raw_size, fp);
    std::fclose(fp);

    if (read_bytes != raw_size) {
        hal::mem::free_aligned(buf);
        std::printf("[HAL][FS][ERR] Leitura incompleta (%zu/%zu): %s\n", read_bytes, raw_size, full.c_str());
        return false;
    }

    out_data.assign(buf, buf + raw_size);
    hal::mem::free_aligned(buf);
    return true;
}

} // namespace hal::fs