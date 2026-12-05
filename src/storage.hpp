// ---------------------------------------------------------------------
// storage.hpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef STORAGE_HPP
#define STORAGE_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

class system_t;
struct sprite_t;

class storage_t {
private:
    system_t *sys;

    // filesystem / drop related
    bool physfs_initialized{false};
    std::string mounted_path;
    void physfs_init_host();
    void physfs_shutdown_host();

public:
    explicit storage_t(system_t *system);
    ~storage_t();

    bool mount_drop(const char *path, bool is_dir);

    bool read_file(const char *path, std::vector<uint8_t> &out);
    bool load_sprite(sprite_t &sprite, std::span<const uint8_t> blob);
    bool load_sprite_file(sprite_t &sprite, const char *path);
};

#endif // STORAGE_HPP
