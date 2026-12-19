// Draws src/wings.hpp's wing frames to a raw RGBA file, to look at without OBS.
//
//   wings-preview STYLE COLOR EDGE SPAN OUT.rgba
//
// STYLE: dragon, bat, feather or fairy. COLOR and EDGE: rrggbb (EDGE "auto": a darker COLOR). SPAN:
// root to tip in sprite pixels. Prints "W H FW FH RX RY NFRAMES" (the strip's size, one frame's size,
// the root in a frame). tools/wings-preview.py puts them on a pet and saves a PNG.
#include "../src/wings.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace obspet;

int main(int argc, char **argv)
{
	if (argc < 6) {
		fprintf(stderr, "usage: wings-preview STYLE COLOR EDGE SPAN OUT.rgba\n");
		return 2;
	}
	wings::Look L;
	L.style = wings::style_of(argv[1]);
	L.color = (uint32_t)strtoul(argv[2], nullptr, 16);
	L.edge_auto = strcmp(argv[3], "auto") == 0;
	L.edge = L.edge_auto ? 0 : (uint32_t)strtoul(argv[3], nullptr, 16);
	L.span = atof(argv[4]);
	wings::Strip s = wings::make(L);
	if (s.empty()) {
		fprintf(stderr, "no wings for %s\n", argv[1]);
		return 1;
	}
	FILE *o = fopen(argv[5], "wb");
	if (!o)
		return 1;
	fwrite(s.img.px.data(), 1, s.img.px.size(), o);
	fclose(o);
	printf("%d %d %d %d %g %g %d\n", s.img.w, s.img.h, s.fw, s.fh, s.rx, s.ry, wings::NFRAMES);
	return 0;
}
