// ---------------------------------------------------------------------
// vdc.cpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include "vdc.hpp"

#include <cstdlib>

void vdc_t::clear(uint8_t color)
{
    // Fast bulk fill of the entire indexed framebuffer with `color`.
    std::memset(buffer.data(), color, buffer.size());
}

void vdc_t::blit_sprite(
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
    uint8_t  sprite_count,
    uint8_t  color_override
)
{
    if (!ram) return;

    if (sprite_count > 0 && sprite_id >= sprite_count) {
        return;
    }

    // Compute rendered (post-scaling) dimensions in screen pixels.
    // Using `int` avoids uint16_t overflow when doubling sizes up to MAX_SPRITE_WIDTH * 2
    const int scale_x = double_x ? 2 : 1;
    const int scale_y = double_y ? 2 : 1;
    const int draw_w  = static_cast<int>(sprite_w) * scale_x;
    const int draw_h  = static_cast<int>(sprite_h) * scale_y;

    // 1. Early rejection if the sprite has zero size or lies completely
    //    outside the visible framebuffer rectangle [0..PIXELS_PER_SCANLINE) x
    //    [0..SCANLINES).
    if (sprite_w == 0 || sprite_h == 0 ||
        sprite_w > MAX_SPRITE_WIDTH || sprite_h > MAX_SPRITE_HEIGHT ||
        dst_x >= PIXELS_PER_SCANLINE || dst_y >= SCANLINES ||
        dst_x + draw_w <= 0 || dst_y + draw_h <= 0) {
        return;
    }

    // 2. Clip the scaled destination rectangle against screen boundaries.
    //    Preserve `orig_dst_x` and `orig_dst_y` so we can recover each clipped
    //    pixel's offset relative to the unclipped top-left corner of the sprite.
    const int orig_dst_x = dst_x;
    const int orig_dst_y = dst_y;
    int w_clip = draw_w;
    int h_clip = draw_h;

    if (dst_x < 0) {
        // Left edge is off-screen: `dst_x` is negative, so `w_clip += dst_x`
        // trims the off-screen width and `dst_x` clamps to 0.
        w_clip += dst_x;
        dst_x = 0;
    }
    if (dst_y < 0) {
        // Top edge is off-screen: `dst_y` is negative, so `h_clip += dst_y`
        // trims the off-screen height and `dst_y` clamps to 0.
        h_clip += dst_y;
        dst_y = 0;
    }
    if (dst_x + w_clip > PIXELS_PER_SCANLINE) {
        // Clamp right edge to screen width.
        w_clip = PIXELS_PER_SCANLINE - dst_x;
    }
    if (dst_y + h_clip > SCANLINES) {
        // Clamp bottom edge to screen height.
        h_clip = SCANLINES - dst_y;
    }

    // Defensive guard in case clipping leaves an empty region.
    if (w_clip <= 0 || h_clip <= 0) {
        return;
    }

    // 3. Locate the requested frame. Reads wrap modulo RAM_SIZE (same policy
    //    as tilemap reads), so there is no out-of-range case to reject.
    const uint32_t frame_addr =
        (gfx_addr + static_cast<uint32_t>(sprite_id) * sprite_w * sprite_h) & (RAM_SIZE - 1);

    // 4. Blit clipped screen pixels. Per-pixel flip/double math is hoisted:
    //    each row starts at a precomputed source column `sx` and walks it by
    //    `step` (+1, or -1 when flipped).
    const int sw    = static_cast<int>(sprite_w);
    const int sh    = static_cast<int>(sprite_h);
    const int off_x = dst_x - orig_dst_x;           // output columns clipped off the left (>= 0)
    const int step  = flip_x ? -1 : 1;

    // With double_x each texel covers two output pixels, and a left clip can
    // start us on the second of the two (`second0`).
    const int  u0       = double_x ? (off_x >> 1) : off_x;
    const int  sx_start = flip_x ? (sw - 1 - u0) : u0;
    const bool second0  = double_x && (off_x & 1);

    uint8_t* __restrict dst_row = buffer.data() + (dst_y * PIXELS_PER_SCANLINE) + dst_x;

    for (int dy = 0; dy < h_clip; ++dy) {
        const int screen_off_y = (dst_y - orig_dst_y) + dy;
        const int unflipped_sy = double_y ? (screen_off_y >> 1) : screen_off_y;
        const int sy = flip_y ? ((sh - 1) - unflipped_sy) : unflipped_sy;
        const uint32_t row = frame_addr + static_cast<uint32_t>(sy * sw);

        int sx = sx_start;

        if (!double_x) {
            for (int dx = 0; dx < w_clip; ++dx, sx += step) {
                const uint8_t val = ram[(row + static_cast<uint32_t>(sx)) & (RAM_SIZE - 1)];
                if (val) dst_row[dx] = color_override ? color_override : val;
            }
        } else {
            bool second = second0;
            for (int dx = 0; dx < w_clip; ++dx) {
                const uint8_t val = ram[(row + static_cast<uint32_t>(sx)) & (RAM_SIZE - 1)];
                if (val) dst_row[dx] = color_override ? color_override : val;
                if (second) sx += step;
                second = !second;
            }
        }

        dst_row += PIXELS_PER_SCANLINE;
    }
}

void vdc_t::blit_tilemap(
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
)
{
    if (!ram) return;

    // Nothing to draw if either the map grid or an individual tile has a zero dimension.
    if (map_w == 0 || map_h == 0 || sprite_w == 0 || sprite_h == 0
        || sprite_w > MAX_SPRITE_WIDTH || sprite_h > MAX_SPRITE_HEIGHT
    ) {
        return;
    }

    // Rendered pixel pitch per tile cell after accounting for optional 2x scaling.
    const int draw_tile_w = static_cast<int>(sprite_w) * (double_x ? 2 : 1);
    const int draw_tile_h = static_cast<int>(sprite_h) * (double_y ? 2 : 1);

    // Euclidean / floor integer division so negative screen offsets (`dst_x`, `dst_y`)
    // map consistently to negative grid indices (`tx`, `ty`) without C++ truncating
    // division toward zero.
    auto floor_div = [](int a, int b) -> int {
        int q = a / b;
        int r = a % b;
        if ((r != 0) && ((r < 0) != (b < 0))) {
            --q;
        }
        return q;
    };

    // 1. Compute the half-open range `[x_start, x_end) x [y_start, y_end)` of
    //    grid cells that overlap the visible screen `[0..PIXELS_PER_SCANLINE-1]`
    //    and `[0..SCANLINES-1]`.
    int x_start = floor_div(-dst_x, draw_tile_w);
    int y_start = floor_div(-dst_y, draw_tile_h);
    int x_end   = floor_div(PIXELS_PER_SCANLINE - 1 - dst_x, draw_tile_w) + 1;
    int y_end   = floor_div(SCANLINES - 1 - dst_y, draw_tile_h) + 1;

    // For non-repeating axes, clamp grid coordinates to the finite `[0, map_w)`
    // and/or `[0, map_h)` map bounds.
    if (!repeat_x) {
        if (x_start < 0) x_start = 0;
        if (x_end > map_w) x_end = map_w;
    }
    if (!repeat_y) {
        if (y_start < 0) y_start = 0;
        if (y_end > map_h) y_end = map_h;
    }
    if (x_start >= x_end || y_start >= y_end) {
        return;
    }

    // 2. Iterate over visible grid cells in row-major order and delegate all
    //    actual pixel drawing and clipping to `blit_sprite`.
    for (int ty = y_start; ty < y_end; ++ty) {
        const int16_t py = static_cast<int16_t>(dst_y + (ty * draw_tile_h));
        // Wrap `ty` into `[0, map_h)` when `repeat_y` is enabled (handling negative `ty`).
        const int map_y = repeat_y ? (((ty % map_h) + map_h) % map_h) : ty;
        const uint32_t row_map_offset = map_addr + (map_y * map_w);

        for (int tx = x_start; tx < x_end; ++tx) {
            // Wrap `tx` into `[0, map_w)` when `repeat_x` is enabled (handling negative `tx`).
            const int map_x = repeat_x ? (((tx % map_w) + map_w) % map_w) : tx;
            const uint8_t tile_id = ram[(row_map_offset + map_x) & (RAM_SIZE - 1)];
            const int16_t px = static_cast<int16_t>(dst_x + (tx * draw_tile_w));

            blit_sprite(
                gfx_addr,
                px,
                py,
                sprite_w,
                sprite_h,
                tile_id,
                flip_x,
                flip_y,
                double_x,
                double_y
            );
        }
    }
}

void vdc_t::pset(int16_t x, int16_t y, uint8_t col)
{
    if ((x < 0) || (x >= PIXELS_PER_SCANLINE) || (y < 0) || (y >= SCANLINES)) {
        return;
    }
    buffer[(static_cast<std::size_t>(y) * PIXELS_PER_SCANLINE) + static_cast<std::size_t>(x)] = col;
}

void vdc_t::line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col)
{
    int x = x0;
    int y = y0;

    const int dx = std::abs(static_cast<int>(x1) - static_cast<int>(x0));
    const int dy = std::abs(static_cast<int>(y1) - static_cast<int>(y0));
    const int sx = (x0 < x1) ? 1 : -1;
    const int sy = (y0 < y1) ? 1 : -1;

    int err = dx - dy;

    while (true) {
        pset(static_cast<int16_t>(x), static_cast<int16_t>(y), col);

        if (x == x1 && y == y1) {
            break;
        }

        const int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }
}

void vdc_t::text(int16_t x, int16_t y, const char *str, uint8_t tint)
{
    if (!str || font.sprite_w == 0 || font.sprite_h == 0) return;

    sprite_t g = font;                       // size, address, scale flags from the font
    g.color_override = tint;

    const int adv_x = font.sprite_w * (font.double_x ? 2 : 1);
    const int adv_y = font.sprite_h * (font.double_y ? 2 : 1);

    int cx = x, cy = y;
    for (const uint8_t *p = reinterpret_cast<const uint8_t *>(str); *p; ++p) {
        if (*p == '\n') { cx = x; cy += adv_y; continue; }
        if (cy >= SCANLINES) break;          // everything below is off-screen
        if (cx < PIXELS_PER_SCANLINE) {      // skip glyphs past the right edge
            g.sprite_id = *p;
            g.dst_x = static_cast<int16_t>(cx);
            g.dst_y = static_cast<int16_t>(cy);
            blit_sprite(g);                  // clips partial glyphs at left/top
        }
        cx += adv_x;
    }
}
