// ---------------------------------------------------------------------
// vdc.hpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef VDC_HPP
#define VDC_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "common.hpp"

// POD-style descriptor bundling a sprite's source location in `ram`,
// destination screen coordinates, frame dimensions and index, and flip/2x-scale
// flags for convenient passing and reuse (including Lua bindings).
struct sprite_t {
    uint32_t gfx_addr{};
    int16_t  dst_x{};
    int16_t  dst_y{};
    uint16_t sprite_w{};
    uint16_t sprite_h{};
    uint8_t  sprite_id{};
    uint8_t  sprite_count{};
    uint8_t  color_override{};
    bool     flip_x{};
    bool     flip_y{};
    bool     double_x{};
    bool     double_y{};
};

// Virtual Display Controller (VDC) for the hydra engine.
// Manages the indexed framebuffer (`buffer`, 320x180 by default via
// PIXELS_PER_SCANLINE x SCANLINES) and reads virtual RAM through a
// non-owning pointer supplied by `system_t`, providing screen clearing,
// sprite/tilemap blitting, and pixel/line primitives.
class vdc_t {
private:
    // Non-owning pointer to `system_t::ram` (`RAM_SIZE` bytes).
    uint8_t *ram;

    sprite_t font{};

public:
    explicit vdc_t(uint8_t *r) : ram(r) {}

    // 64-byte aligned indexed pixel framebuffer (palette indices 0x00..0xFF).
    // In `blit_sprite`, index `0x00` is transparent; `pset` and `line`
    // treat `0x00` as an opaque palette index (index 0).
    alignas(64) std::array<uint8_t, PIXELS_PER_SCANLINE * SCANLINES> buffer{};

    // Fills the entire display framebuffer with a single palette index `color`.
    void clear(uint8_t color);

    // Blits a single sprite frame (`sprite_id`) from `ram` at `gfx_addr`
    // onto `buffer` at signed screen coordinates `(dst_x, dst_y)`.
    //
    // Sprite layout in RAM:
    //   - Each frame is `sprite_w * sprite_h` contiguous bytes in row-major order.
    //   - Frame `sprite_id` begins at `gfx_addr + sprite_id * sprite_w * sprite_h`
    //     (masked with `RAM_SIZE - 1`).
    //
    // Transformations and clipping:
    //   - `double_x` / `double_y` independently double width / height (2x nearest-
    //     neighbor pixel replication) in screen space.
    //   - `flip_x` / `flip_y` mirror the source sprite horizontally / vertically
    //     relative to its unclipped sprite bounds, so partial visibility at screen
    //     edges reveals the opposite side of the sprite cleanly.
    //   - Any portion outside `[0, PIXELS_PER_SCANLINE) x [0, SCANLINES)` is clipped;
    //     index `0x00` is transparent and never overwrites `buffer`.
    void blit_sprite(
        uint32_t gfx_addr,
        int16_t  dst_x,
        int16_t  dst_y,
        uint16_t sprite_w,
        uint16_t sprite_h,
        uint8_t  sprite_id,
        bool     flip_x,
        bool     flip_y,
        bool     double_x,
        bool     double_y,
        uint8_t  sprite_count = 0,
        uint8_t  color_override = 0
    );

    // Convenience overload that unpacks a `sprite_t` descriptor reference and
    // forwards its fields directly to the explicit `blit_sprite` implementation.
    inline void blit_sprite(const sprite_t &s) {
        blit_sprite(
            s.gfx_addr,
            s.dst_x,
            s.dst_y,
            s.sprite_w,
            s.sprite_h,
            s.sprite_id,
            s.flip_x,
            s.flip_y,
            s.double_x,
            s.double_y,
            s.sprite_count,
            s.color_override
        );
    }

    // Renders a `map_w x map_h` grid of byte-sized tile indices starting at
    // `map_addr` in `ram`, using `blit_sprite` to draw every visible cell.
    //
    // Grid and scaling behavior:
    //   - Each cell's on-screen footprint is `sprite_w * (double_x ? 2 : 1)` by
    //     `sprite_h * (double_y ? 2 : 1)` pixels starting at `(dst_x, dst_y)`.
    //   - `repeat_x` and `repeat_y` independently control whether grid indices
    //     wrap across `[0, map_w)` and `[0, map_h)` (including negative indices)
    //     or clamp to the finite map bounds.
    //   - `flip_x`, `flip_y`, `double_x`, and `double_y` are forwarded directly to
    //     `blit_sprite` for each individual tile.
    void blit_tilemap(
        uint32_t map_addr,
        int16_t  dst_x,
        int16_t  dst_y,
        uint8_t  map_w,
        uint8_t  map_h,
        bool     flip_x,
        bool     flip_y,
        bool     double_x,
        bool     double_y,
        bool     repeat_x,
        bool     repeat_y,
        uint32_t gfx_addr,
        uint16_t sprite_w,
        uint16_t sprite_h
    );

    // Writes palette index `col` (including `0x00`) at `(x, y)` if within
    // `[0, PIXELS_PER_SCANLINE) x [0, SCANLINES)`.
    void pset(int16_t x, int16_t y, uint8_t col);

    // Draws a line from `(x0, y0)` to `(x1, y1)` in palette index `col`
    // using Bresenham's algorithm and `pset` for bounds clipping.
    void line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col);

    // font explanation to be done...
    // to be done...
    void set_font(const sprite_t &f) { font = f; }
    void text(int16_t x, int16_t y, const char *str, uint8_t tint = 0);
};

#endif // VDC_HPP
