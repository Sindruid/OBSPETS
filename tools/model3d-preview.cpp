// Draws src/model3d.hpp's 3D estimate of one sprite frame at several turns, to look at without OBS.
//
//   model3d-preview IN.rgba W H OUT.rgba N [PUFF] [LEGS] [BARE.rgba]
//
// IN is the frame as raw RGBA (W x H). OUT gets N pictures side by side, each at a turn of i/N of a
// full turn, as raw RGBA; their size is printed as "WIDTH HEIGHT LEGS_H UP" (LEGS_H: how many rows it
// sinks with its legs left off). OUT.mask gets the frame's leg pixels (W x H bytes, 1: leg). LEGS: 1
// (the default) moves the legs out to its sides, 0 leaves them off. BARE: the frame without its hat,
// to find its legs by (as the plugin does). How long building it took and the
// slowest render (it runs on OBS's graphics thread each frame of a stunt) go to stderr.
// tools/model3d-preview.py does the PNG side: it cuts a frame out of a sheet, runs this, and saves the
// strip scaled up. OBSPET_UP=N builds it N times finer (with its outline drawn round it), as the
// plugin does a small sprite; the strip is then N times bigger and LEGS_H in its rows.
#include "../src/model3d.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace obspet;

static double ms_since(std::chrono::steady_clock::time_point t0)
{
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main(int argc, char **argv)
{
	if (argc < 6) {
		fprintf(stderr, "usage: model3d-preview IN.rgba W H OUT.rgba N [PUFF] [LEGS]\n");
		return 2;
	}
	m3d::Image f;
	f.reset(atoi(argv[2]), atoi(argv[3]));
	FILE *in = fopen(argv[1], "rb");
	if (!in || fread(f.px.data(), 1, f.px.size(), in) != f.px.size()) {
		fprintf(stderr, "can't read %s\n", argv[1]);
		return 1;
	}
	fclose(in);
	int n = std::max(1, atoi(argv[5]));
	double puff = argc > 6 ? atof(argv[6]) : 1.0;
	bool legs = argc > 7 ? atoi(argv[7]) != 0 : true;
	m3d::Image bare;
	if (argc > 8) {
		bare.reset(f.w, f.h);
		FILE *bf = fopen(argv[8], "rb");
		if (!bf || fread(bare.px.data(), 1, bare.px.size(), bf) != bare.px.size()) {
			fprintf(stderr, "can't read %s\n", argv[8]);
			return 1;
		}
		fclose(bf);
	}
	auto t0 = std::chrono::steady_clock::now();
	// OBSPET_UP=N: modelled N (1-3) times finer, as the plugin does a small sprite (default 1)
	const char *ups = getenv("OBSPET_UP");
	int up = ups ? std::clamp(atoi(ups), 1, 3) : 1;
	m3d::Image flat;
	m3d::Model m = m3d::build_fine(f, up, legs, argc > 8 ? &bare : nullptr, flat);
	double built = ms_since(t0);
	int W, shift;
	m3d::canvas(m, puff, W, shift);
	// OBSPET_DISCO=BEAT: lit as the spin's disco light at full on that beat (0-4) shows it
	const char *disco = getenv("OBSPET_DISCO");
	m3d::Light light = disco ? m3d::disco_light(1.0, atoi(disco)) : m3d::Light();
	m3d::Image strip;
	strip.reset(W * n, m.h);
	m3d::Image one;
	one.reset(W, m.h);
	double worst = 0, total = 0;
	int runs = 0;
	for (int rep = 0; rep < 20; rep++)   // (again and again, for a steady time)
		for (int i = 0; i < n; i++) {
			t0 = std::chrono::steady_clock::now();
			m3d::render(m, 2 * 3.14159265358979 * i / n, puff, one, shift, -1, light);
			double t = ms_since(t0);
			total += t, runs++;
			if (rep)
				worst = std::max(worst, t);
			if (!rep)
				for (int y = 0; y < m.h; y++)
					std::copy(one.at(0, y), one.at(0, y) + (size_t)W * 4, strip.at(W * i, y));
		}
	FILE *out = fopen(argv[4], "wb");
	if (!out)
		return 1;
	fwrite(strip.px.data(), 1, strip.px.size(), out);
	fclose(out);
	if (FILE *mk = fopen((std::string(argv[4]) + ".mask").c_str(), "wb")) {
		fwrite(m.leg.data(), 1, m.leg.size(), mk);
		fclose(mk);
	}
	fprintf(stderr, "build: %.2f ms, render: %.3f ms on average, %.3f ms at worst\n", built, total / runs, worst);
	printf("%d %d %d %d\n", strip.w, strip.h, m.legs_h, up);
	return 0;
}
