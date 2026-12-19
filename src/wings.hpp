// Wings for a flying pet, drawn as pixel art in the pet's own pixels. A pet shows them only while it
// flies (see "flying" in pet.cpp). No OBS in here, so tools/wings-preview.cpp can draw them to pictures.
//
// A wing is a few shapes in its own space: u runs from the root (on the pet's shoulders) out to the
// tip, v runs across it to the trailing edge, both in units of its span. Each frame turns it about
// the root by the flap's angle and fills it pixel by pixel, with bones or feather lines on top and a
// dark outline round it, like the pets'. The near wing is drawn over the pet and the far wing, a bit
// darker and a little higher in its flap, behind it.
#pragma once

#include "model3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace obspet::wings {

// Own: the character's own drawing (pack.lua's fly.image, a strip of frames: from_frames below)
enum class Style { None, Dragon, Bat, Feather, Fairy, Own };

inline Style style_of(const std::string &s)
{
	if (s == "own" || s == "custom" || s == "drawn")
		return Style::Own;
	if (s == "dragon")
		return Style::Dragon;
	if (s == "bat")
		return Style::Bat;
	if (s == "feather" || s == "feathered" || s == "bird" || s == "angel")
		return Style::Feather;
	if (s == "fairy" || s == "insect" || s == "bug")
		return Style::Fairy;
	return Style::None;
}
inline const char *style_name(Style s)
{
	switch (s) {
	case Style::Dragon: return "dragon";
	case Style::Bat: return "bat";
	case Style::Feather: return "feather";
	case Style::Fairy: return "fairy";
	case Style::Own: return "own";
	default: return "none";
	}
}
// the colors a style comes in when nobody picks any (0xRRGGBB)
inline uint32_t default_color(Style s)
{
	switch (s) {
	case Style::Dragon: return 0x5f8fbf;
	case Style::Bat: return 0x4a3b45;
	case Style::Feather: return 0xf3efe6;
	case Style::Fairy: return 0xa8e6ff;
	default: return 0xffffff;
	}
}
// how many flaps a second (before the "flap" speed)
inline double flap_hz(Style s)
{
	switch (s) {
	case Style::Dragon: return 1.5;
	case Style::Bat: return 3.4;
	case Style::Feather: return 2.3;
	case Style::Fairy: return 9;
	case Style::Own: return 2;   // (one flap: its frames once through)
	default: return 1.2;
	}
}
// it can hold its wings out and glide (a fairy and a bat just keep flapping)
inline bool glides(Style s) { return s == Style::Dragon || s == Style::Feather; }

struct Look {
	Style style = Style::Dragon;
	uint32_t color = 0x5f8fbf;   // the membrane, the feathers
	uint32_t edge = 0;           // the bones, the feather lines (edge_auto: a darker color)
	bool edge_auto = true;
	double span = 24;            // root to tip, in sprite pixels
	std::string own;             // Style::Own: which drawing (its file and layout), so a changed one is made again
	bool operator==(const Look &o) const
	{
		return style == o.style && color == o.color && edge == o.edge && edge_auto == o.edge_auto && span == o.span && own == o.own;
	}
	bool operator!=(const Look &o) const { return !(*this == o); }
};

// The frames: FLAPS across one flap (0: wings all the way up), then GLIDE (held out), then two
// half-open ones the wings come out and fold away through (FOLD1 the smaller). Row 0 is the near
// wing, row 1 the far one. (rx, ry): the root, in a frame's pixels from its top-left.
// A character's own wings (from_frames) have as many flap frames as it drew, so a Strip says where
// each kind of frame is.
inline const int FLAPS = 8;
inline const int GLIDE = FLAPS, FOLD1 = FLAPS + 1, FOLD2 = FLAPS + 2, NFRAMES = FLAPS + 3;
struct Strip {
	m3d::Image img;
	int fw = 0, fh = 0;
	double rx = 0, ry = 0;
	int flaps = FLAPS, glide = GLIDE, fold1 = FOLD1, fold2 = FOLD2, n = NFRAMES;
	bool can_glide = false;   // it holds its wings out now and then (glides(), or its own glide frame)
	bool empty() const { return img.empty(); }
};
inline const int MAX_OWN_FRAMES = 24;

namespace detail {

struct P {
	double x, y;
};
inline P lerp(P a, P b, double t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
inline P quad(P a, P c, P b, double t)
{
	return {(1 - t) * (1 - t) * a.x + 2 * (1 - t) * t * c.x + t * t * b.x, (1 - t) * (1 - t) * a.y + 2 * (1 - t) * t * c.y + t * t * b.y};
}
// a to b bowed toward `to` by `depth` of its length (a membrane's scallop, a feather's curve)
inline void bow(std::vector<P> &out, P a, P b, P to, double depth, int n = 8)
{
	P m = lerp(a, b, 0.5);
	double len = std::hypot(b.x - a.x, b.y - a.y), dl = std::hypot(to.x - m.x, to.y - m.y);
	P c = dl > 1e-6 ? P{m.x + (to.x - m.x) / dl * len * depth * 2, m.y + (to.y - m.y) / dl * len * depth * 2} : m;
	for (int i = 1; i <= n; i++)
		out.push_back(quad(a, c, b, (double)i / n));
}
inline bool inside(const std::vector<P> &poly, double x, double y)
{
	bool in = false;
	for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
		const P &a = poly[i], &b = poly[j];
		if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
			in = !in;
	}
	return in;
}

// What one wing is made of, in wing space (u along it, v across it to the trailing edge; 1 = its span)
struct Shape {
	std::vector<std::vector<P>> fills;     // filled with the main color
	std::vector<std::vector<P>> lights;    // ... in a lighter one, over the fills (a bird's coverts)
	std::vector<std::pair<P, P>> bones;    // lines in the edge color
	std::vector<std::pair<P, P>> thick;    // ... two pixels thick on a big wing (the arm)
	double alpha = 1;                      // the fills (a fairy's are see-through)
};

inline Shape shape(Style s)
{
	Shape o;
	if (s == Style::Dragon || s == Style::Bat) {
		bool bat = s == Style::Bat;
		P R{0, 0}, W = bat ? P{0.36, -0.08} : P{0.44, -0.07};
		std::vector<P> tips = bat ? std::vector<P>{{1.0, 0.0}, {0.9, 0.34}, {0.7, 0.56}, {0.46, 0.64}, {0.22, 0.58}}
					  : std::vector<P>{{1.0, -0.02}, {0.88, 0.34}, {0.66, 0.56}, {0.38, 0.6}};
		P body{0.0, bat ? 0.36 : 0.4};   // where the membrane meets the back
		double depth = bat ? 0.2 : 0.15;
		std::vector<P> m{R, W, tips[0]};
		for (size_t i = 1; i < tips.size(); i++)
			bow(m, tips[i - 1], tips[i], W, depth);
		bow(m, tips.back(), body, W, depth * 0.8);
		o.fills.push_back(m);
		o.thick.push_back({R, W});
		for (auto &t : tips)
			o.bones.push_back({W, t});
		// the claw on the wrist, hooked forward
		P c1{W.x + 0.02, W.y - 0.1}, c2{W.x - 0.06, W.y - 0.13};
		o.bones.push_back({W, c1});
		o.bones.push_back({c1, c2});
	} else if (s == Style::Feather) {
		P R{0, 0};
		// the leading edge: up over the wrist, out to the tip
		std::vector<P> m{R};
		P wrist{0.4, -0.1}, tip{1.0, 0.1};
		for (int i = 1; i <= 8; i++)
			m.push_back(quad(R, {0.18, -0.12}, wrist, i / 8.0));
		for (int i = 1; i <= 8; i++)
			m.push_back(quad(wrist, {0.75, -0.1}, tip, i / 8.0));
		// the feathers' tips along the trailing edge, long at the tip, short at the root
		const int N = 8;
		std::vector<P> feather_tips, feather_roots;
		for (int k = 0; k < N; k++) {
			double f = (double)k / (N - 1);   // 0: at the tip, 1: at the root
			double ang = 0.12 + f * 1.45;     // fanning round from along the wing to straight back
			double len = 0.6 - f * 0.28;
			P root = lerp(P{0.86, 0.06}, P{0.12, 0.08}, f);
			P t{root.x + std::cos(ang) * len * 0.62, root.y + std::sin(ang) * len};
			if (k == 0)
				t = tip;
			feather_tips.push_back(t);
			feather_roots.push_back(root);
		}
		for (int k = 1; k < N; k++) {
			P a = feather_tips[k - 1], b = feather_tips[k];
			P notch = lerp(lerp(a, b, 0.5), lerp(feather_roots[k - 1], feather_roots[k], 0.5), 0.3);
			m.push_back(notch);
			m.push_back(b);
		}
		m.push_back({0.02, 0.32});
		o.fills.push_back(m);
		for (int k = 1; k < N; k++)
			o.bones.push_back({lerp(feather_roots[k], feather_tips[k], 0.25), lerp(feather_roots[k], feather_tips[k], 0.86)});
		// the coverts: the small feathers over the arm, a lighter band along the leading edge
		std::vector<P> cov{R};
		for (int i = 1; i <= 8; i++)
			cov.push_back(quad(R, {0.18, -0.12}, wrist, i / 8.0));
		for (int i = 1; i <= 6; i++)
			cov.push_back(quad(wrist, {0.62, -0.08}, {0.8, 0.02}, i / 6.0));
		for (int k = 6; k >= 0; k--) {
			double f = k / 6.0;
			P a = lerp(P{0.8, 0.02}, P{0.04, 0.2}, 1 - f);
			cov.push_back({a.x, a.y + 0.07 * (k % 2)});
		}
		o.lights.push_back(cov);
		o.thick.push_back({R, wrist});
	} else if (s == Style::Fairy) {
		auto lobe = [](P c, double len, double wid, double ang) {
			std::vector<P> e;
			for (int i = 0; i < 28; i++) {
				double t = i / 28.0 * 2 * 3.14159265358979;
				double x = std::cos(t) * len / 2, y = std::sin(t) * wid / 2;
				e.push_back({c.x + x * std::cos(ang) - y * std::sin(ang), c.y + x * std::sin(ang) + y * std::cos(ang)});
			}
			return e;
		};
		o.fills.push_back(lobe({0.52, -0.04}, 1.0, 0.46, -0.12));
		o.fills.push_back(lobe({0.32, 0.3}, 0.6, 0.32, 0.75));
		o.bones.push_back({{0.04, 0}, {0.88, -0.1}});
		o.bones.push_back({{0.3, -0.02}, {0.7, 0.12}});
		o.bones.push_back({{0.04, 0.04}, {0.42, 0.42}});
		o.alpha = 0.62;
	}
	return o;
}

inline uint32_t mix(uint32_t a, uint32_t b, double t)
{
	auto ch = [&](int sh) {
		double x = ((a >> sh) & 255) * (1 - t) + ((b >> sh) & 255) * t;
		return (uint32_t)std::clamp(std::lround(x), 0L, 255L) << sh;
	};
	return ch(16) | ch(8) | ch(0);
}
inline uint32_t shade(uint32_t c, double k) { return mix(0, c, k); }

// the flap: the wing's angle up from straight back (degrees), at phase ph (0..1, 0: all the way up)
inline double flap_angle(Style s, double ph)
{
	// (not much below level: a wing swept down would hide the pet)
	double up = 80, down = -10;
	if (s == Style::Fairy)
		up = 62, down = 14;
	else if (s == Style::Feather)
		up = 84, down = -14;
	else if (s == Style::Bat)
		up = 76, down = -16;
	// down quicker than up: a powerful stroke, a lazy recovery
	double c = ph < 0.42 ? 0.5 + 0.5 * std::cos(ph / 0.42 * 3.14159265358979) : 0.5 - 0.5 * std::cos((ph - 0.42) / 0.58 * 3.14159265358979);
	return down + (up - down) * c;
}

} // namespace detail

// Draws the wing frames for `L`. Empty for Style::None (it flies with no wings: it just floats).
inline Strip make(const Look &L)
{
	using namespace detail;
	Strip st;
	if (L.style == Style::None || L.style == Style::Own)   // (own wings: from_frames)
		return st;
	const Shape sh = shape(L.style);
	double span = std::clamp(L.span, 4.0, 160.0);
	int half = (int)std::ceil(span * 1.12) + 3;
	st.fw = st.fh = half * 2;
	st.rx = st.ry = half;
	st.can_glide = glides(L.style);
	st.img.reset(st.fw * NFRAMES, st.fh * 2);
	uint32_t base = L.color & 0xffffff;
	uint32_t edge = L.edge_auto ? shade(base, L.style == Style::Feather ? 0.72 : 0.5) : (L.edge & 0xffffff);
	uint32_t ink = mix(0x18141a, edge, 0.18);
	uint32_t light = mix(base, 0xffffff, 0.35);
	uint32_t near_bone = mix(base, edge, 0.35);   // the membrane next to a bone
	uint32_t dark = mix(base, edge, 0.22);        // ... and in the arm's shadow
	bool thick = span >= 26;

	for (int row = 0; row < 2; row++) {
		bool far = row == 1;
		double dim = far ? 0.68 : 1;
		for (int fi = 0; fi < NFRAMES; fi++) {
			double ang, open = 1;
			if (fi < FLAPS)
				ang = flap_angle(L.style, (double)fi / FLAPS);
			else if (fi == GLIDE)
				ang = L.style == Style::Fairy ? 40 : 14;
			else {   // half open: up over its back, small
				open = fi == FOLD1 ? 0.42 : 0.7;
				ang = 64;
			}
			if (far)
				ang += 14;
			double a = ang * 3.14159265358979 / 180;
			// u: up and back from the root; v: its trailing side
			double ux = -std::cos(a), uy = -std::sin(a);
			double vx = -std::sin(a), vy = std::cos(a);
			double s = span * open;
			// a wing seen side on: the v side shows less as the wing comes level (it's seen more edge on)
			double vk = 0.72 + 0.28 * std::abs(std::sin(a));
			auto map = [&](P p) { return P{st.rx + (p.x * ux + p.y * vk * vx) * s, st.ry + (p.x * uy + p.y * vk * vy) * s}; };
			// 0 nothing, 1 fill, 2 light, 3 next to a bone, 4 bone, 5 the fill's shaded band (near the arm)
			std::vector<uint8_t> m((size_t)st.fw * st.fh, 0);
			// how far across the wing a pixel is (v, 0 at the leading edge): the band by the arm is darker
			double det = ux * vk * vy - uy * vk * vx;
			auto across = [&](int x, int y) {
				double dx = (x + 0.5 - st.rx) / s, dy = (y + 0.5 - st.ry) / s;
				return std::abs(det) > 1e-9 ? (ux * dy - uy * dx) / det : 0.0;
			};
			auto fill = [&](const std::vector<P> &poly, uint8_t v) {
				std::vector<P> q;
				for (auto &p : poly)
					q.push_back(map(p));
				double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
				for (auto &p : q)
					x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
				for (int y = std::max(0, (int)y0); y <= std::min(st.fh - 1, (int)y1 + 1); y++)
					for (int x = std::max(0, (int)x0); x <= std::min(st.fw - 1, (int)x1 + 1); x++)
						if (inside(q, x + 0.5, y + 0.5))
							m[(size_t)y * st.fw + x] = v;
			};
			auto line = [&](P a0, P b0, bool two) {
				P a = map(a0), b = map(b0);
				int n = (int)std::ceil(std::max(std::abs(b.x - a.x), std::abs(b.y - a.y))) + 1;
				for (int i = 0; i <= n; i++) {
					P p = lerp(a, b, (double)i / n);
					int x = (int)std::floor(p.x), y = (int)std::floor(p.y);
					for (int k = 0; k < (two ? 2 : 1); k++) {
						int yy = y + k;
						if (x >= 0 && yy >= 0 && x < st.fw && yy < st.fh)
							m[(size_t)yy * st.fw + x] = 4;
					}
				}
			};
			for (auto &f : sh.fills)
				fill(f, 1);
			if (L.style == Style::Dragon || L.style == Style::Bat)
				for (int y = 0; y < st.fh; y++)
					for (int x = 0; x < st.fw; x++)
						if (m[(size_t)y * st.fw + x] == 1 && across(x, y) < 0.13)
							m[(size_t)y * st.fw + x] = 5;
			for (auto &f : sh.lights)
				fill(f, 2);
			for (auto &b : sh.bones)
				line(b.first, b.second, false);
			for (auto &b : sh.thick)
				line(b.first, b.second, thick);
			// the membrane along each bone takes a little of its color
			std::vector<uint8_t> m2 = m;
			for (int y = 0; y < st.fh; y++)
				for (int x = 0; x < st.fw; x++) {
					uint8_t &v = m2[(size_t)y * st.fw + x];
					if (v != 1 || L.style == Style::Fairy)
						continue;
					int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
					for (auto &d : nb) {
						int nx = x + d[0], ny = y + d[1];
						if (nx >= 0 && ny >= 0 && nx < st.fw && ny < st.fh && m[(size_t)ny * st.fw + nx] == 4)
							v = 3;
					}
				}
			m = m2;
			for (int y = 0; y < st.fh; y++)
				for (int x = 0; x < st.fw; x++) {
					uint8_t v = m[(size_t)y * st.fw + x];
					uint32_t c;
					double al = 1;
					if (v) {
						c = v == 1 ? base : v == 2 ? light : v == 3 ? near_bone : v == 5 ? dark : edge;
						if (v != 4)
							al = sh.alpha;
					} else {   // the outline: an empty pixel beside the wing
						bool by = false;
						int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
						for (auto &d : nb) {
							int nx = x + d[0], ny = y + d[1];
							if (nx >= 0 && ny >= 0 && nx < st.fw && ny < st.fh && m[(size_t)ny * st.fw + nx])
								by = true;
						}
						if (!by)
							continue;
						c = L.style == Style::Fairy ? edge : ink;
					}
					c = shade(c, dim);
					uint8_t *o = st.img.at(fi * st.fw + x, row * st.fh + y);
					o[0] = (uint8_t)(c >> 16);
					o[1] = (uint8_t)(c >> 8);
					o[2] = (uint8_t)c;
					o[3] = (uint8_t)std::lround(al * 255);
				}
		}
	}
	return st;
}

// A character's own wings: `img` is its frames side by side (n of them, the flap from start to
// end), each one wing drawn for a pet facing right, with (jx, jy) the pixel that sits on its back.
// glide: the frame held while it glides (-1: it keeps flapping). The two half-open frames the wings
// unfold through are the glide frame (or the first) shrunk toward the joint. Row 1, the far wing,
// is the same drawing a bit darker (behind = false: none).
inline Strip from_frames(const m3d::Image &img, int n, int glide, double jx, double jy, bool behind)
{
	Strip st;
	n = std::clamp(n, 1, MAX_OWN_FRAMES);
	if (img.empty() || img.w < n || img.w / n > 512 || img.h > 512)
		return st;
	int fw = img.w / n, fh = img.h;
	st.fw = fw;
	st.fh = fh;
	st.rx = std::clamp(jx, 0.0, (double)fw);
	st.ry = std::clamp(jy, 0.0, (double)fh);
	st.flaps = n;
	st.can_glide = glide >= 0 && glide < n;
	st.glide = n;
	st.fold1 = n + 1;
	st.fold2 = n + 2;
	st.n = n + 3;
	st.img.reset(fw * st.n, fh * 2);
	auto put = [&](int fi, int src, double k) {
		for (int y = 0; y < fh; y++)
			for (int x = 0; x < fw; x++) {
				// (shrunk toward the joint: each pixel takes the one it comes from, nearest)
				int sx = k >= 1 ? x : (int)std::floor(st.rx + (x + 0.5 - st.rx) / k);
				int sy = k >= 1 ? y : (int)std::floor(st.ry + (y + 0.5 - st.ry) / k);
				if (sx < 0 || sy < 0 || sx >= fw || sy >= fh)
					continue;
				const uint8_t *s = img.at(src * fw + sx, sy);
				if (!s[3])
					continue;
				uint8_t *o = st.img.at(fi * fw + x, y);
				memcpy(o, s, 4);
				if (behind) {
					uint8_t *b = st.img.at(fi * fw + x, fh + y);
					for (int c = 0; c < 3; c++)
						b[c] = (uint8_t)std::lround(s[c] * 0.68);
					b[3] = s[3];
				}
			}
	};
	for (int i = 0; i < n; i++)
		put(i, i, 1);
	int held = st.can_glide ? glide : 0;
	put(st.glide, held, 1);
	put(st.fold1, held, 0.4);
	put(st.fold2, held, 0.72);
	return st;
}

} // namespace obspet::wings
