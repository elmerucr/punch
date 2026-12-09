// ---------------------------------------------------------------------
// stats.hpp (punch)
//
// Copyright © 2020-2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include <cstdint>
#include <chrono>
#include "system.hpp"

#ifndef STATS_HPP
#define STATS_HPP

class stats_t {
private:
	std::chrono::time_point<std::chrono::steady_clock> start_core;
	std::chrono::time_point<std::chrono::steady_clock> start_core_old;
	std::chrono::time_point<std::chrono::steady_clock> start_idle;

	int64_t total_time;
	int64_t total_sound_time;
	int64_t total_core_time;
	int64_t total_idle_time;

	uint8_t framecounter;               // keeps track of no of frames since last evaluation
	uint8_t framecounter_interval;      // amount of frames between two evaluations

	uint8_t status_bar_framecounter;    // the status bar at the bottom is refreshed every few frames
	uint8_t status_bar_framecounter_interval;

	double alpha;                       // exponential smoothing constant

	double framerate;
	double smoothed_framerate;

	double audio_queue_size_ms;
	double smoothed_audio_queue_size_ms;
	double audio_device_ms{0.0};        // buffer inside the audio device, constant

	double core_per_frame;
	double smoothed_core_per_frame;
	double idle_per_frame;
	double smoothed_idle_per_frame;

	double cpu_percentage;

	char statistics_string[256]{};

	system_t *system;

public:
	stats_t(system_t *s) {
		system = s;
	}

	void reset();

	uint32_t frametime;      // in microseconds

	inline void start_core_time()
	{
		start_core = std::chrono::steady_clock::now();
		total_idle_time += std::chrono::duration_cast<std::chrono::microseconds>(start_core - start_idle).count();
		total_time += std::chrono::duration_cast<std::chrono::microseconds>(start_core - start_core_old).count();
		start_core_old = start_core;
	}

	inline void start_idle_time()
	{
		start_idle = std::chrono::steady_clock::now();
		total_core_time += std::chrono::duration_cast<std::chrono::microseconds>(start_idle - start_core).count();
	}

	inline void set_queued_audio_ms(double b)
	{
		audio_queue_size_ms = b;
	}

	inline void set_audio_device_ms(double d) { audio_device_ms = d; }

	inline double get_smoothed_audio_queue_size_ms() { return smoothed_audio_queue_size_ms; }

	// process calculations on parameters (fps/mhz/buffersize)
	void process_parameters();

	inline double current_framerate()          { return framerate; }
	inline double current_smoothed_framerate() { return smoothed_framerate; }
	inline char   *summary()                   { return statistics_string; }
};

#endif
