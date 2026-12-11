// ---------------------------------------------------------------------
// system.cpp (punch)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include <algorithm>
#include <cmath>
#include <iostream>
#include <thread>
#include "system.hpp"
#include "fonts.hpp"
#include "host.hpp"
#include "proton.hpp"
#include "rca.hpp"
#include "stats.hpp"
#include "storage.hpp"
#include "vdc.hpp"

constexpr uint8_t hero_data[] = {
    #embed "hero.bin"
};

constexpr uint8_t punch_data[] = {
    #embed "citric.bin"
};

constexpr uint8_t swordmaster_data[] = {
    #embed "swordmaster.bin"
};

// Initializes virtual RAM with `RAM_SIZE` zero-initialized bytes.
system_t::system_t() : ram (RAM_SIZE, 0)
{
	system_start_time = std::chrono::steady_clock::now();

	//printf("puncgh %i.%i (C)2026-%i elmerucr\n",
	printf("punch %s.%s (C)%s elmerucr\n",
	       PUNCH_YEAR,
	       PUNCH_DATE,
	       PUNCH_YEAR
	);

    host = new host_t(this);
    proton = new proton_t(this);
	sound = new sound_ic(this);
    storage = new storage_t(this);
    vdc = new vdc_t(ram.data());
	stats = new stats_t(this);

    reset();
}

system_t::~system_t()
{
    delete stats;
    delete vdc;
    delete storage;
    delete sound;
    delete proton;
    delete host;

	std::printf("[punch] %.2f seconds running time\n", (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - system_start_time).count() / 1000);
}

void system_t::reset()
{
    // reset ram
    std::ranges::fill(ram, 0);

    alloc_ptr = RAM_HEAP_START;

    sound->reset();

    timers[0].stop();
    timers[1].stop();
    timers[2].stop();
    timers[3].stop();

    storage->load_sprite(font_4x8, font_4x8_data);
    vdc->set_font(font_4x8);

    storage->load_sprite(font_cbm_8x8, font_cbm_8x8_data);
    //vdc->set_font(font_cbm_8x8);

    storage->load_sprite(swordmaster, swordmaster_data);
    ram[0x81] = 1;
    ram[0x83] = 1;
    ram[0x85] = 1;
    ram[0x87] = 1;

    storage->load_sprite(hero, hero_data);
    hero.dst_x = 270;
    hero.dst_y = 149;

    storage->load_sprite(punch, punch_data);
    punch.dst_x = 29;
    punch.dst_y = 27;
}

void system_t::run()
{
    // setting mixing registers
    for (int i=0x80; i<0x88; i++) {
        sound->io_write_byte(i, 0x7f);
    }

    sound->io_write_byte(0x1b,21);
    sound->io_write_byte(0x00,0x0e);
    sound->io_write_byte(0x01,0xa2);
    sound->io_write_byte(0x05,9);
    sound->io_write_byte(0x06,0);
    sound->io_write_byte(0x04,33);


    int16_t y = 0;
    uint8_t t = 0;

    stats->reset();
    stats->set_audio_device_ms(host->get_audio_device_ms());

	// Audio rate control (see loop below)
	const double audio_target_ms = AUDIO_BUFFER_SIZE / host->get_bytes_per_ms();
	constexpr double AUDIO_FILTER         = 0.1;	// low-pass on measured level, per frame
	constexpr double AUDIO_GAIN           = 0.02;	// correction per unit of relative level error
	constexpr double AUDIO_MAX_CORRECTION = 0.002;	// +/- 0.2% cycles per frame
	double audio_level_filtered = audio_target_ms;	// start without transient

	end_of_frame_time = std::chrono::steady_clock::now();

    running = true;

    while (running) {

		/*
		 * Audio: Measure the audio buffer level at the start of the
		 * frame and determine audio_cycles to run. A proportional
		 * correction on a filtered level keeps the buffer near its
		 * target, while pitch and tempo change by 0.2% at most.
		 */
		const double audio_level_ms = host->get_queued_audio_ms();
		stats->set_queued_audio_ms(audio_level_ms);

		double audio_correction = 0.0;
		if (host->audio_available()) {
			audio_level_filtered += AUDIO_FILTER * (audio_level_ms - audio_level_filtered);
			const double audio_error = (audio_level_filtered - audio_target_ms) / audio_target_ms;
			audio_correction = std::clamp(-AUDIO_GAIN * audio_error, -AUDIO_MAX_CORRECTION, AUDIO_MAX_CORRECTION);
		}

		const int32_t audio_cycles = std::lround(SID_CYCLES_PER_FRAME * (1.0 + audio_correction));

        if (host->events_process_events() == QUIT_EVENT) running = false;

		// uint32_t sound_cycle_saldo = core->get_sound_cycle_saldo();
		// if (sound_cycle_saldo < audio_cycles ) {
		// 	core->sound->run(audio_cycles - sound_cycle_saldo);
		// }
        sound->run(audio_cycles);

        if (t == 30) sound->io_write_byte(0x40,0x02);
        if (t == 0) sound->io_write_byte(0x40,0x03);
        t++; if (t == 60) t = 0;

        const bool ver_flip   = host->key_down(input_key_t::v);
        const bool hor_flip   = host->key_down(input_key_t::h);
        const bool hor_double = host->key_down(input_key_t::x);
        const bool ver_double = host->key_down(input_key_t::y);

        if (host->key_down(input_key_t::right)) hero.dst_x++;
        if (host->key_down(input_key_t::left))  hero.dst_x--;
        if (host->key_down(input_key_t::up)) {
            hero.dst_y--;
            hero.sprite_id = 1;
        }
        if (host->key_down(input_key_t::down)) {
            hero.dst_y++;
            hero.sprite_id = 0;
        }

        //vdc->clear(0x93);
        vdc->clear(0x01);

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

        // hero
        hero.flip_x = hor_flip;
        hero.flip_y = ver_flip;
        hero.double_x = hor_double;
        hero.double_y = ver_double;
        vdc->blit_sprite(hero);

        // punch
        vdc->blit_sprite(punch);

        vdc->text(26, 42, "c", 0xee);
        vdc->text(30, 42, "i", 0xee);
        vdc->text(34, 42, "t", 0xee);
        vdc->text(38, 42, "r", 0xee);
        vdc->text(42, 42, "i", 0xee);
        vdc->text(46, 42, "c", 0xee);

        // process TICK
        proton->call("TICK");

		// Time measurement
		stats->start_idle_time();

		// If vsync is enabled, the update screen function takes more
		// time, i.e. it will return after a few milliseconds, exactly
		// when vertical refresh is done. This will avoid tearing.
		// There's no need then to let the system sleep with a
		// calculated value. But we will still have to do a time
		// measurement for estimation of idle time.
		//
		// When there's no vsync, sleep time is done manually.
		//if (host->video_vsync_disabled()) {
		if (host->video_vsync_disabled() || (stats->current_smoothed_framerate() > (FPS + 1))) {
			end_of_frame_time += std::chrono::microseconds(1000000/FPS);
			// If the next update is in the past, calculate a
			// new update moment.
			if (end_of_frame_time > std::chrono::steady_clock::now()) {
				std::this_thread::sleep_until(end_of_frame_time);
			} else {
				end_of_frame_time = std::chrono::steady_clock::now();
			}
		}

        host->video_update_screen(vdc->buffer.data());

		stats->start_core_time();

		stats->process_parameters();

        std::printf("%s", stats->summary());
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

    // DEBUG INFO
    //std::printf("%08x bytes at address %08x\n", size, static_cast<uint32_t>(aligned_addr));
    // DEBUG INFO

    return static_cast<uint32_t>(aligned_addr);
}
