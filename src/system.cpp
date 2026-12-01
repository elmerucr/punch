// ---------------------------------------------------------------------
// system.cpp
// hydra
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include <iostream>
#include <thread>
#include "system.hpp"
#include "host.hpp"
#include "nerve.hpp"
#include "rca.hpp"
#include "vdc.hpp"

constexpr uint8_t hero[] = {
    #embed "hero.bin"
};

constexpr uint8_t hydra_data[] = {
    #embed "hydra.bin"
};

// 10 bytes header
// 16x16 Heroine with a Sword (0x00 = transparent, 0x01..0x0F = dark to bright greyscale)
// [0..255]: facing front, sword on right (sprite_id 0)
// [256..511]: facing back, sword on right (sprite_id 1)
constexpr uint8_t swordmaster_data[(16 * 32) + 10] = {
    'h','y','d','r','a',0,16,0,16,2,
    0x00, 0x00, 0x00, 0x04, 0x05, 0x05, 0x05, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 0: Top of hair
    0x00, 0x00, 0x04, 0x07, 0x08, 0x08, 0x07, 0x05, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x00, // Row 1: Hair & sword tip
    0x00, 0x04, 0x0c, 0x0d, 0x0d, 0x0d, 0x0c, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00, 0x0e, 0x0f, 0x00, // Row 2: Headband & blade
    0x00, 0x04, 0x06, 0x0b, 0x0c, 0x0b, 0x0c, 0x06, 0x04, 0x00, 0x00, 0x00, 0x0d, 0x0f, 0x0e, 0x00, // Row 3: Forehead & blade
    0x00, 0x04, 0x05, 0x0b, 0x01, 0x0b, 0x01, 0x05, 0x04, 0x00, 0x00, 0x0d, 0x0f, 0x0e, 0x00, 0x00, // Row 4: Eyes & blade
    0x00, 0x03, 0x05, 0x0a, 0x0b, 0x0b, 0x0a, 0x05, 0x03, 0x00, 0x0d, 0x0f, 0x0e, 0x00, 0x00, 0x00, // Row 5: Cheeks & blade
    0x00, 0x00, 0x03, 0x04, 0x09, 0x09, 0x04, 0x03, 0x00, 0x0d, 0x0f, 0x0e, 0x00, 0x00, 0x00, 0x00, // Row 6: Chin & blade
    0x00, 0x00, 0x03, 0x07, 0x08, 0x08, 0x07, 0x03, 0x08, 0x0b, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 7: Shoulders & crossguard
    0x00, 0x02, 0x0a, 0x07, 0x09, 0x09, 0x07, 0x0a, 0x0b, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 8: Arms, tunic & hilt
    0x00, 0x02, 0x0a, 0x06, 0x08, 0x08, 0x06, 0x0a, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 9: Torso & hands
    0x00, 0x00, 0x02, 0x03, 0x04, 0x04, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 10: Belt
    0x00, 0x00, 0x05, 0x07, 0x08, 0x08, 0x07, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 11: Tunic skirt
    0x00, 0x02, 0x05, 0x06, 0x07, 0x07, 0x06, 0x05, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 12: Lower tunic
    0x00, 0x00, 0x02, 0x09, 0x00, 0x00, 0x09, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 13: Legs
    0x00, 0x00, 0x02, 0x03, 0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 14: Boots
    0x00, 0x01, 0x02, 0x02, 0x00, 0x00, 0x02, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 15: Boot soles

    0x00, 0x00, 0x00, 0x04, 0x05, 0x05, 0x05, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 0 (back): Crown of hair
    0x00, 0x00, 0x04, 0x06, 0x07, 0x07, 0x06, 0x05, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x00, // Row 1 (back): Back of hair & sword tip
    0x00, 0x04, 0x06, 0x07, 0x08, 0x08, 0x07, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00, 0x0e, 0x0f, 0x00, // Row 2 (back): Back of head & blade
    0x00, 0x04, 0x06, 0x07, 0x08, 0x08, 0x07, 0x06, 0x04, 0x00, 0x00, 0x00, 0x0d, 0x0f, 0x0e, 0x00, // Row 3 (back): Hair shading & blade
    0x00, 0x04, 0x05, 0x06, 0x07, 0x07, 0x06, 0x05, 0x04, 0x00, 0x00, 0x0d, 0x0f, 0x0e, 0x00, 0x00, // Row 4 (back): Hair shading & blade
    0x00, 0x03, 0x05, 0x06, 0x06, 0x06, 0x06, 0x05, 0x03, 0x00, 0x0d, 0x0f, 0x0e, 0x00, 0x00, 0x00, // Row 5 (back): Lower hair & blade
    0x00, 0x00, 0x03, 0x04, 0x05, 0x05, 0x04, 0x03, 0x00, 0x0d, 0x0f, 0x0e, 0x00, 0x00, 0x00, 0x00, // Row 6 (back): Neck/hair & blade
    0x00, 0x00, 0x03, 0x06, 0x07, 0x07, 0x06, 0x03, 0x08, 0x0b, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 7 (back): Back shoulders & crossguard
    0x00, 0x02, 0x08, 0x06, 0x07, 0x07, 0x06, 0x08, 0x0b, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 8 (back): Back/arms & hilt
    0x00, 0x02, 0x08, 0x05, 0x07, 0x07, 0x05, 0x08, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 9 (back): Mid back
    0x00, 0x00, 0x02, 0x03, 0x04, 0x04, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 10 (back): Waist/belt
    0x00, 0x00, 0x05, 0x06, 0x07, 0x07, 0x06, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 11 (back): Back of tunic
    0x00, 0x02, 0x05, 0x06, 0x06, 0x06, 0x06, 0x05, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 12 (back): Lower back tunic
    0x00, 0x00, 0x02, 0x08, 0x00, 0x00, 0x08, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 13 (back): Back of legs
    0x00, 0x00, 0x02, 0x03, 0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Row 14 (back): Boots
    0x00, 0x01, 0x02, 0x02, 0x00, 0x00, 0x02, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00  // Row 15 (back): Boot soles
};

// Initializes virtual RAM with `RAM_SIZE` zero-initialized bytes.
system_t::system_t() : ram (RAM_SIZE, 0)
{
	system_start_time = std::chrono::steady_clock::now();

	//printf("hydra %i.%i (C)2026-%i elmerucr\n",
	printf("hydra %s.%s (C)%s elmerucr\n",
	       HYDRA_YEAR,
	       HYDRA_DATE,
	       HYDRA_YEAR
	);

    host = new host_t();
    nerve = new nerve_t(this);
    vdc = new vdc_t(ram.data());

    r = 0;
    g = 0;
    b = 0;
}

system_t::~system_t()
{
    delete vdc;
    delete nerve;
    delete host;

	printf("[hydra] %.2f seconds running time\n", (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - system_start_time).count() / 1000);
}

void system_t::run()
{
    sprite_t swordmaster;
    load_sprite(swordmaster, swordmaster_data);
    std::printf("Swordmaster: %08x\n", swordmaster.gfx_addr);

    sprite_t hero_girl;
    load_sprite(hero_girl, hero);
    hero_girl.dst_x = 155;
    hero_girl.dst_y = 149;
    std::printf("Hero girl: %08x\n", hero_girl.gfx_addr);

    sprite_t hydra;
    load_sprite(hydra, hydra_data);
    hydra.dst_x = 96;
    hydra.dst_y = 64;
    std::printf("Hydra: %08x\n", hydra.gfx_addr);

    typedef struct {
        int x;
        int y;
        int dx;
        int dy;
    } pos;

    rca_t rca;
    pos swordmaster_array[100];
    for (int i = 0; i < 100; i++) {
        swordmaster_array[i].x = rca.next_range(0, PIXELS_PER_SCANLINE - 16);
        swordmaster_array[i].y = rca.next_range(0, SCANLINES - 16);
        swordmaster_array[i].dx = rca.next_bit() ? 1 : -1;
        swordmaster_array[i].dy = rca.next_bit() ? 1 : -1;
    }

    for (int i = 0; i < 64; i++) {
        ram[0x000000 + i] = 0x18;
        ram[0x000040 + i] = 0x45;
    }
    ram[0x80] = 0;
    ram[0x81] = 1;
    ram[0x82] = 0;
    ram[0x83] = 1;
    ram[0x84] = 0;
    ram[0x85] = 1;
    ram[0x86] = 0;
    ram[0x87] = 1;
    ram[0x88] = 0;

    int16_t x = -48;
    int16_t y = -48;

    running = true;

	end_of_frame_time = std::chrono::steady_clock::now();

    while (running) {

        if (host->events_process_events() == QUIT_EVENT) running = false;
        if (host->key_pressed(input_key_t::space)) nerve->call("on_space_pressed");

        const bool ver_flip   = host->key_down(input_key_t::v);
        const bool hor_flip   = host->key_down(input_key_t::h);
        const bool hor_double = host->key_down(input_key_t::x);
        const bool ver_double = host->key_down(input_key_t::y);

        if (host->key_down(input_key_t::right)) hero_girl.dst_x++;
        if (host->key_down(input_key_t::left))  hero_girl.dst_x--;
        if (host->key_down(input_key_t::up))    hero_girl.dst_y--;
        if (host->key_down(input_key_t::down))  hero_girl.dst_y++;

        vdc->clear(0x93);

        vdc->blit_tilemap(
            0x000080,
            136, y,
            3,3,
            hor_flip,
            ver_flip,
            hor_double,
            ver_double,
            false,
            true,
            swordmaster.gfx_addr,
            16,
            16
        );
        vdc->blit_tilemap(
            0x000080,
            184, -y,
            3,3,
            hor_flip,
            ver_flip,
            hor_double,
            ver_double,
            false,
            true,
            swordmaster.gfx_addr,
            16,
            16
        );
        x++; y++;
        if (x == 48) { x = -48; y = -48; }

        for (int i = 0; i < 100; i++) {
            vdc->blit_sprite(
                swordmaster.gfx_addr,
                swordmaster_array[i].x,
                swordmaster_array[i].y,
                16,
                16,
                swordmaster_array[i].dy == 1 ? 0 : 1,
                swordmaster_array[i].dx == 1 ? false : true,
                false,
                false,
                false
            );
            swordmaster_array[i].x += swordmaster_array[i].dx;
            if (swordmaster_array[i].x < 1 || swordmaster_array[i].x > (PIXELS_PER_SCANLINE - 16)) swordmaster_array[i].dx = -swordmaster_array[i].dx;
            swordmaster_array[i].y += swordmaster_array[i].dy;
            if (swordmaster_array[i].y < 1 || swordmaster_array[i].y > (SCANLINES - 16)) swordmaster_array[i].dy = -swordmaster_array[i].dy;
        }

        // do checkerboard
        vdc->blit_tilemap(
            0x000080,
            43,
            43,
            3,
            3,
            false,
            false,
            false,
            false,
            false,
            false,
            0x000000,
            8,
            8
        );

        // hero girl
        hero_girl.flip_x = hor_flip;
        hero_girl.flip_y = ver_flip;
        hero_girl.double_x = hor_double;
        hero_girl.double_y = ver_double;
        vdc->blit_sprite(&hero_girl);

        vdc->blit_sprite(&hydra);

        nerve->call("TICK");

		// If vsync is enabled, the update screen function takes more
		// time, i.e. it will return after a few milliseconds, exactly
		// when vertical refresh is done. This will avoid tearing.
		// There's no need then to let the system sleep with a
		// calculated value. But we will still have to do a time
		// measurement for estimation of idle time.
		//
		// When there's no vsync, sleep time is done manually.
		if (host->video_vsync_disabled()) {
		//if (host->video_vsync_disabled() || (stats->current_smoothed_framerate() > (FPS + 1))) {
			end_of_frame_time += std::chrono::microseconds(1000000/FPS);
			// If the next update is in the past, calculate a
			// new update moment.
			if (end_of_frame_time > std::chrono::steady_clock::now()) {
				std::this_thread::sleep_until(end_of_frame_time);
			} else {
				end_of_frame_time = std::chrono::steady_clock::now();
			}
		}

        host->video_update_screen(vdc->buffer.data(), r, g, b);
    }
}

uint32_t system_t::bump(uint32_t size, uint32_t align)
{
    if (size == 0) {
        return RAM_INVALID_ADDR;
    }

    // Ensure alignment is a non-zero power of two; fall back to 1 if not.
    const uint32_t mask = (align > 0 && (align & (align - 1)) == 0) ? (align - 1) : 0;
    const uint64_t aligned_addr = (static_cast<uint64_t>(alloc_ptr) + mask) & ~static_cast<uint64_t>(mask);
    const uint64_t end_addr = aligned_addr + static_cast<uint64_t>(size);

    if (end_addr > static_cast<uint64_t>(RAM_SIZE)) {
        return RAM_INVALID_ADDR;
    }

    alloc_ptr = static_cast<uint32_t>(end_addr);
    return static_cast<uint32_t>(aligned_addr);
}

bool system_t::load_sprite(sprite_t &sprite, const uint8_t *blob)
{
    if (!blob) {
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

    const uint32_t addr = bump(static_cast<uint32_t>(payload_size));
    if (addr == RAM_INVALID_ADDR) {
        return false;
    }

    std::memcpy(ram.data() + addr, blob + 10, payload_size);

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
