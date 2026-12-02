// ---------------------------------------------------------------------
// storage.cpp
// hydra
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include "storage.hpp"

#include <cstdio>
#include <physfs.h>

#include "system.hpp"
#include "vdc.hpp"

storage_t::storage_t(system_t *system) : sys(system)
{
    physfs_init_host();
}

storage_t::~storage_t()
{
    physfs_shutdown_host();
}

bool storage_t::read_file(const char *path, std::vector<uint8_t> &out)
{
    out.clear();
    if (!path || *path == '\0') {
        return false;
    }

    PHYSFS_File *file = PHYSFS_openRead(path);
    if (!file) {
        std::printf("PhysicsFS open failed for '%s': %s\n", path, PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
        return false;
    }

    const PHYSFS_sint64 file_len = PHYSFS_fileLength(file);
    if (file_len < 10) {
        PHYSFS_close(file);
        return false;
    }

    out.resize(static_cast<std::size_t>(file_len));
    const PHYSFS_sint64 bytes_read = PHYSFS_readBytes(file, out.data(), static_cast<PHYSFS_uint64>(file_len));
    PHYSFS_close(file);

    if (bytes_read != file_len) {
        out.clear();
        return false;
    }

    return true;
}

bool storage_t::load_sprite(sprite_t &sprite, const uint8_t *blob)
{
    if (!sys || !blob) {
        return false;
    }

    // Verify 5-byte ASCII magic signature "hydra"
    if (blob[0] != 'h' || blob[1] != 'y' || blob[2] != 'd' || blob[3] != 'r' || blob[4] != 'a') {
        return false;
    }

    // Big-endian uint16_t width and height, followed by uint8_t frame/tile count
    const uint16_t w = static_cast<uint16_t>(
        (static_cast<uint16_t>(blob[5]) << 8) | static_cast<uint16_t>(blob[6])
    );
    const uint16_t h = static_cast<uint16_t>(
        (static_cast<uint16_t>(blob[7]) << 8) | static_cast<uint16_t>(blob[8])
    );
    const uint8_t count = blob[9];

    if (w == 0 || h == 0 || count == 0 || w > 512 || h > 512) {
        return false;
    }

    const std::size_t payload_size =
        static_cast<std::size_t>(w) *
        static_cast<std::size_t>(h) *
        static_cast<std::size_t>(count);

    if (payload_size > static_cast<std::size_t>(UINT32_MAX)) {
        return false;
    }

    const uint32_t addr = sys->bump(static_cast<uint32_t>(payload_size));
    if (addr == RAM_INVALID_ADDR) {
        return false;
    }

    std::memcpy(sys->ram.data() + addr, blob + 10, payload_size);

    sprite = {
        .gfx_addr     = addr,
        .dst_x        = 0,
        .dst_y        = 0,
        .sprite_w     = w,
        .sprite_h     = h,
        .sprite_id    = 0,
        .sprite_count = count,
        .flip_x       = false,
        .flip_y       = false,
        .double_x     = false,
        .double_y     = false
    };

    return true;
}

bool storage_t::load_sprite_file(sprite_t &sprite, const char *path)
{
    std::vector<uint8_t> temp_buffer;
    if (!read_file(path, temp_buffer)) {
        return false;
    }

    return load_sprite(sprite, temp_buffer.data());
}

void storage_t::physfs_init_host()
{
    if (physfs_initialized) {
        return;
    }
    if (!PHYSFS_init(nullptr)) {
        std::printf("[host] PHYSFS_init failed: %s\n",
                    PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
        return;
    }

    std::printf("[host] PhysicsFS %i.%i.%i initialised\n",
        PHYSFS_VER_MAJOR,
        PHYSFS_VER_MINOR,
        PHYSFS_VER_PATCH
    );

    physfs_initialized = true;
}

void storage_t::physfs_shutdown_host()
{
    if (!physfs_initialized) {
        return;
    }
    if (!mounted_path.empty()) {
        std::printf("[storage] unmounting %s\n", mounted_path.c_str());
        PHYSFS_unmount(mounted_path.c_str());
        mounted_path.clear();
    }
    if (!PHYSFS_deinit()) {
        std::printf("[host] PHYSFS_deinit failed: %s\n",
                    PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
    }
    physfs_initialized = false;
}

bool storage_t::mount_drop(const char *path, bool is_dir)
{
    if (!path || *path == '\0') {
        return false;
    }

    if (!physfs_initialized) {
        physfs_init_host();
        if (!physfs_initialized) {
            return false;
        }
    }

    if (!mounted_path.empty()) {
        std::printf("[storage] unmounting %s\n", mounted_path.c_str());
        PHYSFS_unmount(mounted_path.c_str());
        mounted_path.clear();
    }

    // PHYSFS_mount mounts archives and directories read-only in PhysicsFS.
    if (!PHYSFS_mount(path, nullptr, 0)) {
        std::printf("[storage] failed to mount %s (%s): %s\n",
                    path,
                    is_dir ? "directory" : "zip",
                    PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
        return false;
    }

    mounted_path = path;
    std::printf("[storage] mounted %s (%s) read-only\n",
                path,
                is_dir ? "directory" : "zip");
    return true;
}
