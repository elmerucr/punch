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
#include "storage.hpp"
#include "vdc.hpp"

constexpr uint8_t hero[] = {
    #embed "hero.bin"
};

constexpr uint8_t hydra_data[] = {
    #embed "hydra.bin"
};

constexpr uint8_t bird_data[] = {
    #embed "bird.bin"
};

constexpr uint8_t swordmaster_data[] = {
    #embed "swordmaster.bin"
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

    host = new host_t(this);
    nerve = new nerve_t(this);
    storage = new storage_t(this);
    vdc = new vdc_t(ram.data());

    r = 0;
    g = 0;
    b = 0;
}

system_t::~system_t()
{
    delete vdc;
    delete storage;
    delete nerve;
    delete host;

	printf("[hydra] %.2f seconds running time\n", (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - system_start_time).count() / 1000);
}

void system_t::run()
{
    sprite_t bird;
    storage->load_sprite(bird, bird_data);
    bird.dst_x = 10;
    bird.dst_y = 13;

    sprite_t swordmaster;
    storage->load_sprite(swordmaster, swordmaster_data);

    sprite_t hero_girl;
    storage->load_sprite(hero_girl, hero);
    hero_girl.dst_x = 155;
    hero_girl.dst_y = 149;

    sprite_t hydra;
    storage->load_sprite(hydra, hydra_data);
    hydra.dst_x = 96;
    hydra.dst_y = 64;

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

    int16_t y = 0;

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
        y++;
        if (y == 48) { y = 0; }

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

        // hero girl
        hero_girl.flip_x = hor_flip;
        hero_girl.flip_y = ver_flip;
        hero_girl.double_x = hor_double;
        hero_girl.double_y = ver_double;
        vdc->blit_sprite(&hero_girl);

        vdc->blit_sprite(&bird);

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

void system_t::reset()
{
    //
}
