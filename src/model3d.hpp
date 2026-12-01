// A pet's sprite frame "estimated" into 3D, and drawn turned about its upright axis: the channel-point
// spin and the balloon. No OBS in here, so tools/model3d-preview.cpp can draw it to pictures.
//
// The model is the frame's silhouette blown up like a balloon. Every pixel of the silhouette is the
// centre of a sphere as big as the distance to the silhouette's edge, and the model is all those
// spheres together. The body comes out round and fat, while ears and a tail come out thin. Each
// pixel keeps its colour all the way through, so the far side is the near side mirrored, as it is for
// a pet drawn from the side.
//
// Legs are found and dealt with apart: blown up where they're drawn they'd all hang from the middle
// of the body, one stalk seen from the front. So they're either moved out to its sides (each leg
// drawn twice, near side and far side) or left off, and the body sinks onto where they were.
//
// It is drawn in the pet's own pixels, one voxel per sprite pixel, so it still looks like pixel art.
// Each row of the frame is one horizontal slice, and turning about the upright axis keeps every
// slice in its row, so each row is drawn on its own with a one-row depth buffer.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace obspet::m3d {

// RGBA, straight alpha, rows from the top.
struct Image {
	int w = 0, h = 0;
	std::vector<uint8_t> px;
	void reset(int W, int H)
	{
		w = W;
		h = H;
		px.assign((size_t)std::max(0, W) * std::max(0, H) * 4, 0);
	}
	uint8_t *at(int x, int y) { return &px[((size_t)y * w + x) * 4]; }
	const uint8_t *at(int x, int y) const { return &px[((size_t)y * w + x) * 4]; }
	bool empty() const { return w <= 0 || h <= 0; }
};

struct Model {
	int w = 0, h = 0;
	std::vector<float> D;        // half its thickness at each pixel of the frame (0: nothing there, or a leg left off)
	std::vector<float> zo;       // a leg: how far its middle is out to the side; it's drawn at +zo and -zo (0: not a leg)
	std::vector<float> gx, gy;   // -dD/dx, -dD/dy (for the light)
	std::vector<uint8_t> rgb;    // each pixel's colour
	std::vector<uint8_t> leg;    // 1: the frame's pixel is part of a leg (shown or not)
	std::vector<int> x0, x1;     // each row's first pixel with something there, and one past its last
	double cx = 0;               // the upright axis it turns about, in frame pixels from the left
	double reach = 0;            // the farthest any of it gets from that axis (at puff 1)
	double reach_x = 0;          // the farthest any of it is from that axis across the frame
	double reach_d = 0;          // the farthest any of it is out in front or behind (that grows with puff)
	int legs_h = 0;              // how far its legs reach below the rest of it, in rows (it sinks this far without them)
	bool any = false;
	// the sprite's dark outline (build_fine): taken off the model, it's drawn round what render() draws
	// instead, `ow` pixels thick, so it stays a line at every turn and doesn't spin round as black slabs
	bool outline = false;
	uint8_t oc[3] = {0, 0, 0};
	int ow = 0;
};

// how thick it is for how wide it is: a sphere would be 1. Fatter reads better edge on (and is funnier)
inline const double DEPTH = 1.45;

namespace detail {
// The squared distance transform of one line (Felzenszwalb & Huttenlocher): d[q] = min over p of
// (q - p)^2 + f[p], in time linear in n. v, z: scratch, n and n + 1 long.
inline void edt_line(const double *f, double *d, int n, int *v, double *z)
{
	int k = 0;
	v[0] = 0;
	z[0] = -1e300;
	z[1] = 1e300;
	for (int q = 1; q < n; q++) {
		double s;
		for (;;) {
			int p = v[k];
			s = ((f[q] + (double)q * q) - (f[p] + (double)p * p)) / (2.0 * (q - p));
			if (s > z[k])
				break;
			k--;
		}
		k++;
		v[k] = q;
		z[k] = s;
		z[k + 1] = 1e300;
	}
	k = 0;
	for (int q = 0; q < n; q++) {
		while (z[k + 1] < q)
			k++;
		double dq = q - v[k];
		d[q] = dq * dq + f[v[k]];
	}
}

// ... of a w x h grid, in place: g[x, y] = min over every (i, j) of (x - i)^2 + (y - j)^2 + g[i, j]
inline void edt(std::vector<double> &g, int w, int h)
{
	int L = std::max(w, h);
	std::vector<double> a(L), b(L), z(L + 1);
	std::vector<int> v(L);
	for (int x = 0; x < w; x++) {
		for (int y = 0; y < h; y++)
			a[y] = g[(size_t)y * w + x];
		edt_line(a.data(), b.data(), h, v.data(), z.data());
		for (int y = 0; y < h; y++)
			g[(size_t)y * w + x] = b[y];
	}
	for (int y = 0; y < h; y++) {
		edt_line(&g[(size_t)y * w], b.data(), w, v.data(), z.data());
		std::copy(b.begin(), b.begin() + w, g.begin() + (size_t)y * w);
	}
}

// The shape `in` (w x h, nonzero: in it) blown up: r, how far each pixel of it is from its edge (to
// the centre of the nearest pixel out of it, and outside the grid is out of it, less half a pixel, so
// an edge pixel is 0.5 in); D, half its thickness there, `depth` times the tallest sphere over it, each
// pixel the centre of a sphere of radius r. That most of R^2 - d^2 is the least of d^2 - R^2: the
// same transform again, with each pixel starting at -R^2. 0 out of the shape.
inline void blow_up(const std::vector<uint8_t> &in, int w, int h, double depth, std::vector<float> &r, std::vector<float> &D)
{
	size_t n = (size_t)w * h;
	r.assign(n, 0);
	D.assign(n, 0);
	int W2 = w + 2, H2 = h + 2;   // (a border out of it all round)
	std::vector<double> g((size_t)W2 * H2, 0);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			if (in[(size_t)y * w + x])
				g[(size_t)(y + 1) * W2 + x + 1] = 1e10;
	edt(g, W2, H2);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			if (in[(size_t)y * w + x])
				r[(size_t)y * w + x] = (float)(std::sqrt(g[(size_t)(y + 1) * W2 + x + 1]) - 0.5);
	g.assign(n, 0);
	for (size_t i = 0; i < n; i++)
		g[i] = r[i] > 0 ? -(double)r[i] * r[i] : 1e10;
	edt(g, w, h);
	for (size_t i = 0; i < n; i++)
		if (r[i] > 0)
			D[i] = (float)std::max(0.5, std::sqrt(std::max(0.0, -g[i])) * depth);
}
} // namespace detail

// `legs`: true, its legs are moved out to its sides; false, they're left off (legs_h says how far it
// sinks then). `pet`: the frame without what it wears (the same size), to find its legs by; a wide
// hat brim shouldn't count as its body.
inline Model build(const Image &f, bool legs = true, const Image *pet = nullptr)
{
	Model m;
	m.w = f.w;
	m.h = f.h;
	size_t n = (size_t)std::max(0, f.w) * std::max(0, f.h);
	m.D.assign(n, 0);
	m.zo.assign(n, 0);
	m.gx.assign(n, 0);
	m.gy.assign(n, 0);
	m.rgb.assign(n * 3, 0);
	m.leg.assign(n, 0);
	m.x0.assign(std::max(0, f.h), 0);
	m.x1.assign(std::max(0, f.h), 0);
	if (!n)
		return m;
	const int w = f.w, h = f.h;

	// the silhouette blown up (exact distance transforms, so it takes time in step with the frame's size)
	std::vector<uint8_t> in(n);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			in[(size_t)y * w + x] = f.at(x, y)[3] >= 128;
	std::vector<float> r;
	detail::blow_up(in, w, h, DEPTH, r, m.D);

	// Legs: what's under its belly. Going up from its feet the rows are broken up (legs side by side,
	// maybe a tail) until the body starts, where a row has an unbroken run over half as long as the
	// longest: the belly line. A pet sitting, or a blob, has no such line and no legs. A bit under it
	// with no body over it (a tail hanging down) isn't moved out to the side.
	if (pet && (pet->w != w || pet->h != h))
		pet = nullptr;
	int top = h, bottom = -1, widest = 0;
	std::vector<int> width(h, 0);   // each row's longest run
	for (int y = 0; y < h; y++) {
		for (int x = 0, run = 0; x < w; x++) {
			run = (pet ? pet->at(x, y)[3] >= 128 : r[(size_t)y * w + x] > 0) ? run + 1 : 0;
			width[y] = std::max(width[y], run);
		}
		if (width[y]) {
			top = std::min(top, y), bottom = y;
			widest = std::max(widest, width[y]);
		}
	}
	int belly = bottom + 1;   // the first row of legs
	while (belly - 1 > top && width[belly - 1] * 2 <= widest)
		belly--;
	int legs_rows = bottom + 1 - belly;
	if (bottom >= 0 && legs_rows >= 2 && legs_rows * 2 <= bottom + 1 - top) {
		// how thick the body is over each column, low down (its underside, which the legs stand out from)
		std::vector<float> body_d(w, 0);
		int low = std::max(top, belly - std::max(2, (belly - top) / 4));
		for (int y = low; y < belly; y++)
			for (int x = 0; x < w; x++)
				body_d[x] = std::max(body_d[x], m.D[(size_t)y * w + x]);
		for (int y = belly; y <= bottom; y++)
			for (int x = 0; x < w; x++)
				if (r[(size_t)y * w + x] > 0)
					m.leg[(size_t)y * w + x] = 1;
		if (!legs) {
			for (size_t i = 0; i < n; i++)
				if (m.leg[i])
					m.D[i] = 0;
			m.legs_h = legs_rows;
		} else {
			// each leg round on its own (blown up with the body, its top would be as thick as the body)
			std::vector<float> lr, lD;
			detail::blow_up(m.leg, w, h, 1.0, lr, lD);
			for (size_t i = 0; i < n; i++)
				if (m.leg[i])
					m.D[i] = lD[i];
			// ... and out to the side, under the body a little in from its side
			std::vector<int> seen(n, 0), stack, pix;
			for (size_t s = 0; s < n; s++) {
				if (!m.leg[s] || seen[s])
					continue;
				pix.clear();
				stack.assign(1, (int)s);
				seen[s] = 1;
				float thick = 0;
				double dsum = 0;
				int dn = 0;
				while (!stack.empty()) {
					int i = stack.back();
					stack.pop_back();
					pix.push_back(i);
					int x = i % w, y = i / w;
					thick = std::max(thick, m.D[i]);
					if (body_d[x] > 0)
						dsum += body_d[x], dn++;
					const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
					for (auto &o : nb) {
						int X = x + o[0], Y = y + o[1];
						if (X < 0 || Y < 0 || X >= w || Y >= h)
							continue;
						size_t j = (size_t)Y * w + X;
						if (m.leg[j] && !seen[j]) {
							seen[j] = 1;
							stack.push_back((int)j);
						}
					}
				}
				if (!dn)
					continue;
				float out = (float)std::max((double)thick + 0.5, 0.6 * dsum / dn - thick * 0.5);
				for (int i : pix)
					if (body_d[i % w] > 0)
						m.zo[i] = out;
			}
		}
	}

	double sx = 0, sw = 0;
	for (int y = 0; y < h; y++) {
		int a = w, b = 0;
		for (int x = 0; x < w; x++) {
			size_t i = (size_t)y * w + x;
			if (m.D[i] <= 0)
				continue;
			a = std::min(a, x), b = x + 1;
			const uint8_t *c = f.at(x, y);
			m.rgb[i * 3] = c[0], m.rgb[i * 3 + 1] = c[1], m.rgb[i * 3 + 2] = c[2];
			if (!m.leg[i]) {
				sx += (x + 0.5) * m.D[i];
				sw += m.D[i];
			}
		}
		m.x0[y] = a < b ? a : 0;
		m.x1[y] = a < b ? b : 0;
	}
	if (sw <= 0)
		return m;
	m.any = true;
	m.cx = sx / sw;   // it turns about its middle, weighted by how thick it is there (the body, not the tail)
	// the slope of its thickness, among its own part (a leg's thickness doesn't run into the body's)
	auto Dat = [&](int x, int y, size_t self) {
		if (x < 0 || y < 0 || x >= w || y >= h)
			return 0.0f;
		size_t j = (size_t)y * w + x;
		return m.zo[j] == m.zo[self] ? m.D[j] : m.D[self];
	};
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			size_t i = (size_t)y * w + x;
			if (m.D[i] <= 0)
				continue;
			m.gx[i] = -(Dat(x + 1, y, i) - Dat(x - 1, y, i)) / 2;
			m.gy[i] = -(Dat(x, y + 1, i) - Dat(x, y - 1, i)) / 2;
			double X = std::abs(x + 0.5 - m.cx), Z = (double)m.D[i] + m.zo[i];
			m.reach = std::max(m.reach, std::sqrt(X * X + Z * Z));
			m.reach_x = std::max(m.reach_x, X);
			m.reach_d = std::max(m.reach_d, Z);
		}
	return m;
}

// How big a picture render needs: wide enough for it at any turn and puff. `shift` is the whole number
// of pixels that frame column x is moved by at angle 0 (frame x -> picture x + shift).
inline void canvas(const Model &m, double puff, int &W, int &shift)
{
	double R = puff <= 1 ? m.reach : std::sqrt(m.reach_x * m.reach_x + m.reach_d * puff * m.reach_d * puff);
	int half = (int)std::ceil(R) + 2 + (m.outline ? m.ow : 0);
	W = 2 * half;
	shift = (int)std::lround(half - m.cx);
}

struct Light {
	double ambient = 0.66, diffuse = 0.5;
	double lx = -0.42, ly = -0.55, lz = 0.72;   // towards the light: from the upper left, in front
	int steps = 5;                              // the light comes in this many steps (pixel art), 0: smooth
	// stage lighting (the spin's disco light); the defaults leave the plain light above as it is
	double key[3] = {1, 1, 1};     // the light's color (times the pet's own)
	double tint[3] = {0, 0, 0};    // ... and a glow of it added on top, whatever color the pet is
	double amb[3] = {1, 1, 1};     // the room's color (times `ambient`)
	double fall = 0;               // the light is this much weaker at its feet than at the top of it (a spotlight from above)
	double rim = 0;                // a glow on the edges turned away from you, in `rim_c` (half its own color, half added)
	double rim_c[3] = {1, 1, 1};
	double spec = 0;               // a shine where the light glances off towards you, in the light's color
	int shine = 10;                // ... how tight that shine is
	double bounce = 0;             // light from below and in front (the pool at its feet), so its underside isn't lost in the dark
	double bounce_c[3] = {1, 1, 1};
};

// The colors of the spin's disco light, one a syllable of the chant
inline const float *disco_color(int i)
{
	static const float PAL[5][3] = {{1.0f, 0.35f, 0.78f}, {0.3f, 0.9f, 1.0f}, {1.0f, 0.88f, 0.3f}, {0.62f, 0.45f, 1.0f}, {0.4f, 1.0f, 0.55f}};
	return PAL[((i % 5) + 5) % 5];
}

// The light on it while it spins: the plain light above turned, by `I` (0..1), into the disco light
// of beat `beat`: a spotlight in that beat's color from above and a little in front, a cool violet
// room like a club's, a rim and a shine, and the pool of light at its feet lighting its belly
inline Light disco_light(double I, int beat)
{
	Light L;
	if (I <= 0)
		return L;
	I *= 0.5;   // (on the pet itself only halfway: it still looks like itself under the colored light)
	// each light's rim in a color that goes with it (pink: cyan, cyan: purple, yellow: purple,
	// purple: cyan, green: pink)
	static const int RIM[5] = {1, 3, 3, 1, 0};
	int bi = ((beat % 5) + 5) % 5;
	const float *kc = disco_color(bi), *rc = disco_color(RIM[bi]);
	const float acc[3] = {0.72f, 0.62f, 1.0f};
	auto lerp = [&](double a, double b) { return a + (b - a) * I; };
	L.ambient = lerp(L.ambient, 0.55);
	L.diffuse = lerp(L.diffuse, 0.95);
	L.lx = lerp(L.lx, 0.0), L.ly = lerp(L.ly, -0.9), L.lz = lerp(L.lz, 0.45);
	L.fall = 0.15 * I;
	L.rim = 0.7 * I;
	L.spec = 0.6 * I;
	L.bounce = 0.45 * I;
	for (int ch = 0; ch < 3; ch++) {
		L.key[ch] = lerp(1, 0.7 + 0.45 * kc[ch]);
		L.tint[ch] = 0.14 * I * kc[ch];
		L.amb[ch] = lerp(1, acc[ch]);
		L.rim_c[ch] = rc[ch];
		L.bounce_c[ch] = 0.5 + 0.5 * kc[ch];
	}
	return L;
}

// Draws the model turned by `angle` (radians; 0: as drawn, then its far side comes round to the right)
// into `out`, which canvas() sized (`W` x m.h) with frame column x at x + shift when angle is 0. `puff`
// makes it fatter (1: as built). Rows from `to_row` down are left alone (a scan in progress).
inline void render(const Model &m, double angle, double puff, Image &out, int shift, int to_row = -1, const Light &L = Light())
{
	int W = out.w;
	if (to_row < 0 || to_row > m.h)
		to_row = m.h;
	to_row = std::min(to_row, out.h);
	for (int y = 0; y < to_row; y++)
		std::fill(out.at(0, y), out.at(0, y) + (size_t)W * 4, 0);
	if (!m.any)
		return;
	const float c = (float)std::cos(angle), s = (float)std::sin(angle), P = (float)puff;
	const float hw = 0.5f * (std::abs(c) + std::abs(s));   // how wide one voxel looks from here
	const float axis = (float)(m.cx + shift);              // the axis, in the picture's pixels
	double ll = std::sqrt(L.lx * L.lx + L.ly * L.ly + L.lz * L.lz);
	const double lx = L.lx / ll, ly = L.ly / ll, lz = L.lz / ll;
	// the half-way between the light and you (straight out of the screen), for the shine
	double hl = std::sqrt(lx * lx + ly * ly + (lz + 1) * (lz + 1));
	const double hx = lx / hl, hy = ly / hl, hz = (lz + 1) / hl;
	auto step = [&](double v) { return L.steps > 0 ? std::round(v * L.steps) / L.steps : v; };
	const bool stage = L.rim > 0 || L.spec > 0 || L.fall > 0 || L.key[0] != 1 || L.key[1] != 1 || L.key[2] != 1 ||
			   L.bounce > 0 || L.amb[0] != 1 || L.amb[1] != 1 || L.amb[2] != 1 || L.tint[0] != 0 || L.tint[1] != 0 || L.tint[2] != 0;
	std::vector<float> zb(W);
	std::vector<int> who(W);
	std::vector<float> wz(W);
	for (int y = 0; y < to_row; y++) {
		int xa = m.x0[y], xb = m.x1[y];
		if (xa >= xb)
			continue;
		std::fill(zb.begin(), zb.end(), -1e30f);
		std::fill(who.begin(), who.end(), -1);
		size_t row = (size_t)y * m.w;
		for (int x = xa; x < xb; x++) {
			size_t i = row + x;
			float D = m.D[i] * P;
			if (D <= 0)
				continue;
			float zo = m.zo[i] * P, X = (float)(x + 0.5 - m.cx);
			int nz = std::max(1, (int)std::lround(2 * D));
			// only its shell can be seen: the voxels at the front and back, and the ones beside a
			// thinner neighbour in the row of its own part (the inside of a slice is behind those)
			float Dl = x > 0 && m.zo[i - 1] == m.zo[i] ? m.D[i - 1] * P : 0;
			float Dr = x + 1 < m.w && m.zo[i + 1] == m.zo[i] ? m.D[i + 1] * P : 0;
			float inner = std::max(0.0f, std::min({Dl, Dr, D}) - 1.5f);
			float c0 = (nz - 1) / 2.0f;
			int ja = (int)std::floor(c0 - inner), jb = (int)std::ceil(c0 + inner);
			for (int side = zo > 0 ? -1 : 1; side <= 1; side += 2) {   // a leg twice: near side and far side
				float zc = zo * side - c0;   // Z of voxel j is j + zc
				float u0 = axis + X * c + zc * s, w0 = -X * s + zc * c;
				for (int j = 0; j < nz; j = (j == ja && jb > ja + 1) ? jb : j + 1) {
					float u = u0 + j * s, wv = w0 + j * c;
					int k0 = (int)std::ceil(u - hw - 0.5f), k1 = (int)std::floor(u + hw - 0.5f);
					if (k1 < k0)
						k0 = k1 = (int)std::floor(u);
					k0 = std::max(0, k0), k1 = std::min(W - 1, k1);
					for (int k = k0; k <= k1; k++)
						if (wv > zb[k]) {
							zb[k] = wv;
							who[k] = (int)i;
							wz[k] = (j - c0) / D;
						}
				}
			}
		}
		for (int k = 0; k < W; k++) {
			if (who[k] < 0)
				continue;
			size_t i = (size_t)who[k];
			// its surface's way out: across the slice from the thickness's slope, front or back from where in it
			double nx = m.gx[i] * puff, ny = m.gy[i] * puff, nzz = wz[k] * std::max(1.0, m.D[i] * puff * 0.5);
			double nl = std::sqrt(nx * nx + ny * ny + nzz * nzz);
			if (nl <= 0)
				nl = 1;
			nx /= nl, ny /= nl, nzz /= nl;
			double vx = nx * c + nzz * s, vz = -nx * s + nzz * c;   // turned with it
			double lam = std::max(0.0, vx * lx + ny * ly + vz * lz);
			uint8_t *o = out.at(k, y);
			o[3] = 255;
			if (!stage) {
				double sh = step(L.ambient + L.diffuse * lam);
				for (int ch = 0; ch < 3; ch++)
					o[ch] = (uint8_t)std::min(255.0, m.rgb[i * 3 + ch] * sh + 0.5);
				continue;
			}
			// each part of the light in steps of its own, so it stays pixel art
			double d = step(L.diffuse * lam * (1 - L.fall * (y + 0.5) / m.h));
			double r = L.rim > 0 ? step(L.rim * std::pow(1 - std::max(0.0, vz), 2)) : 0;
			double sp = L.spec > 0 ? step(L.spec * std::pow(std::max(0.0, vx * hx + ny * hy + vz * hz), L.shine)) : 0;
			double bo = L.bounce > 0 ? step(L.bounce * std::max(0.0, ny * 0.75 + vz * 0.66)) : 0;   // (from below, in front)
			for (int ch = 0; ch < 3; ch++) {
				double base = m.rgb[i * 3 + ch];
				double v = base * (L.ambient * L.amb[ch] + d * L.key[ch]) + 255 * d * L.tint[ch] + r * L.rim_c[ch] * (0.45 * base + 110) +
					   255 * sp * L.key[ch] + base * bo * L.bounce_c[ch];
				o[ch] = (uint8_t)std::clamp(v + 0.5, 0.0, 255.0);
			}
		}
	}
	// the outline round it: every empty pixel within `ow` of it (a square, like a pixel-art line)
	if (m.outline && m.ow > 0) {
		const int t = m.ow;
		std::vector<uint8_t> solid((size_t)W * to_row);
		for (int y = 0; y < to_row; y++)
			for (int x = 0; x < W; x++)
				solid[(size_t)y * W + x] = out.at(x, y)[3] != 0;
		// across first (how far to the nearest solid pixel in the row, up to t), then down
		std::vector<uint8_t> near((size_t)W * to_row);
		for (int y = 0; y < to_row; y++)
			for (int x = 0; x < W; x++) {
				bool any = false;
				for (int k = std::max(0, x - t); k <= std::min(W - 1, x + t) && !any; k++)
					any = solid[(size_t)y * W + k];
				near[(size_t)y * W + x] = any;
			}
		for (int y = 0; y < to_row; y++)
			for (int x = 0; x < W; x++) {
				if (solid[(size_t)y * W + x])
					continue;
				bool any = false;
				for (int j = std::max(0, y - t); j <= std::min(to_row - 1, y + t) && !any; j++)
					any = near[(size_t)j * W + x];
				if (any) {
					uint8_t *o = out.at(x, y);
					o[0] = m.oc[0], o[1] = m.oc[1], o[2] = m.oc[2], o[3] = 255;
				}
			}
	}
}

namespace detail {
inline uint32_t px32(const Image &f, int x, int y)
{
	if (x < 0 || y < 0 || x >= f.w || y >= f.h)
		return 0;
	const uint8_t *c = f.at(x, y);
	return c[3] < 128 ? 0 : (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | 0xff000000u;
}
inline void put32(Image &f, int x, int y, uint32_t v)
{
	uint8_t *o = f.at(x, y);
	o[0] = v & 255, o[1] = (v >> 8) & 255, o[2] = (v >> 16) & 255, o[3] = v >> 24;
}
} // namespace detail

// Pixel art made `n` (2 or 3) times finer with Scale2x / Scale3x: its staircases come out as smoother
// slopes and its colours stay its own, so a small sprite gets a rounder 3D shape. Anything else: as it is
// with each pixel n x n.
inline Image scale_px(const Image &f, int n)
{
	using detail::px32;
	Image o;
	o.reset(f.w * n, f.h * n);
	for (int y = 0; y < f.h; y++)
		for (int x = 0; x < f.w; x++) {
			uint32_t A = px32(f, x - 1, y - 1), B = px32(f, x, y - 1), C = px32(f, x + 1, y - 1);
			uint32_t D = px32(f, x - 1, y), E = px32(f, x, y), F = px32(f, x + 1, y);
			uint32_t G = px32(f, x - 1, y + 1), H = px32(f, x, y + 1), I = px32(f, x + 1, y + 1);
			uint32_t e[9];
			std::fill(e, e + 9, E);
			if (n == 2) {
				if (B != H && D != F) {
					e[0] = D == B ? D : E;
					e[1] = B == F ? F : E;
					e[3] = D == H ? D : E;
					e[4] = H == F ? F : E;
				}
				for (int j = 0; j < 2; j++)
					for (int i = 0; i < 2; i++)
						detail::put32(o, x * 2 + i, y * 2 + j, e[j * 3 + i]);
				continue;
			}
			if (n == 3 && B != H && D != F) {
				e[0] = D == B ? D : E;
				e[1] = (D == B && E != C) || (B == F && E != A) ? B : E;
				e[2] = B == F ? F : E;
				e[3] = (D == B && E != G) || (D == H && E != A) ? D : E;
				e[5] = (B == F && E != I) || (H == F && E != C) ? F : E;
				e[6] = D == H ? D : E;
				e[7] = (D == H && E != I) || (H == F && E != G) ? H : E;
				e[8] = H == F ? F : E;
			}
			for (int j = 0; j < n; j++)
				for (int i = 0; i < n; i++)
					detail::put32(o, x * n + i, y * n + j, n == 3 ? e[j * 3 + i] : E);
		}
	return o;
}

// ... each pixel n x n (the flat frame, to go with a model built n times finer)
inline Image scale_nearest(const Image &f, int n)
{
	Image o;
	o.reset(f.w * n, f.h * n);
	for (int y = 0; y < o.h; y++)
		for (int x = 0; x < o.w; x++)
			std::copy(f.at(x / n, y / n), f.at(x / n, y / n) + 4, o.at(x, y));
	return o;
}

// A dark outline round the sprite, as much pixel art has: most of its edge pixels (the ones next to
// nothing, out of the frame counts) one colour, and that well darker than the inside of it. False:
// none (its edge is its own colours, or the whole pet is dark).
inline bool find_outline(const Image &f, uint8_t oc[3])
{
	auto edge = [&](int x, int y) {
		for (int j = -1; j <= 1; j++)
			for (int i = -1; i <= 1; i++)
				if (!detail::px32(f, x + i, y + j))
					return true;
		return false;
	};
	std::vector<std::pair<uint32_t, int>> count;
	int edges = 0, inner = 0;
	double inner_l = 0;
	auto luma = [](uint32_t v) { return 0.299 * (v & 255) + 0.587 * ((v >> 8) & 255) + 0.114 * ((v >> 16) & 255); };
	for (int y = 0; y < f.h; y++)
		for (int x = 0; x < f.w; x++) {
			uint32_t v = detail::px32(f, x, y);
			if (!v)
				continue;
			if (!edge(x, y)) {
				inner++, inner_l += luma(v);
				continue;
			}
			edges++;
			auto it = std::find_if(count.begin(), count.end(), [&](auto &p) { return p.first == v; });
			if (it == count.end())
				count.push_back({v, 1});
			else
				it->second++;
		}
	if (edges < 8 || inner < 8 || count.empty())
		return false;
	auto best = *std::max_element(count.begin(), count.end(), [](auto &a, auto &b) { return a.second < b.second; });
	if (best.second * 2 < edges || luma(best.first) > 0.5 * inner_l / inner)
		return false;
	oc[0] = best.first & 255, oc[1] = (best.first >> 8) & 255, oc[2] = (best.first >> 16) & 255;
	return true;
}

// The outline's pixels on the sprite's edge taken off (made empty); the ones inside it (between its
// legs, its eyes) stay.
inline void strip_outline(Image &f, const uint8_t oc[3])
{
	uint32_t c = (uint32_t)oc[0] | (uint32_t)oc[1] << 8 | (uint32_t)oc[2] << 16 | 0xff000000u;
	Image src = f;
	for (int y = 0; y < f.h; y++)
		for (int x = 0; x < f.w; x++) {
			if (detail::px32(src, x, y) != c)
				continue;
			bool edge = false;
			for (int j = -1; j <= 1 && !edge; j++)
				for (int i = -1; i <= 1 && !edge; i++)
					edge = !detail::px32(src, x + i, y + j);
			if (edge)
				f.at(x, y)[3] = 0;
		}
}

// build(), for a sprite small enough to be modelled `up` (1-3) times finer than it's drawn: its
// outline (if it has one) taken off and drawn round it instead, and made finer with scale_px. `flat`
// gets the frame as it is, each pixel up x up (for the rows a scan hasn't reached yet).
inline Model build_fine(const Image &f, int up, bool legs, const Image *pet, Image &flat)
{
	up = std::clamp(up, 1, 3);
	if (pet && (pet->w != f.w || pet->h != f.h))
		pet = nullptr;
	uint8_t oc[3];
	bool ol = find_outline(pet ? *pet : f, oc);
	Image shape = f, bare = pet ? *pet : Image();
	if (ol) {
		strip_outline(shape, oc);
		if (pet)
			strip_outline(bare, oc);
	}
	// Scale3x rounds its outline, but inside it a one-pixel detail (an eye) would be "smoothed" into a
	// slash too: so the shape from scale_px, the colours each pixel up x up where it was already there
	auto finer = [&](const Image &img) {
		Image s = scale_px(img, up), n = scale_nearest(img, up);
		for (int y = 0; y < s.h; y++)
			for (int x = 0; x < s.w; x++)
				if (s.at(x, y)[3] >= 128 && n.at(x, y)[3] >= 128)
					std::copy(n.at(x, y), n.at(x, y) + 4, s.at(x, y));
		return s;
	};
	if (up > 1) {
		shape = finer(shape);
		if (pet)
			bare = finer(bare);
	}
	flat = up > 1 ? scale_nearest(f, up) : f;
	Model m = build(shape, legs, pet ? &bare : nullptr);
	if (ol && m.any) {
		m.outline = true;
		std::copy(oc, oc + 3, m.oc);
		m.ow = up;
	}
	return m;
}

// The frame itself, flat, into rows [from_row, to_row) of a picture that render() drew (where the
// scan line hasn't reached yet).
inline void flat_rows(const Image &f, Image &out, int shift, int from_row, int to_row)
{
	for (int y = std::max(0, from_row); y < std::min({to_row, f.h, out.h}); y++) {
		std::fill(out.at(0, y), out.at(0, y) + (size_t)out.w * 4, 0);
		for (int x = 0; x < f.w; x++) {
			int k = x + shift;
			if (k < 0 || k >= out.w)
				continue;
			const uint8_t *c = f.at(x, y);
			if (c[3] < 128)
				continue;
			uint8_t *o = out.at(k, y);
			o[0] = c[0], o[1] = c[1], o[2] = c[2], o[3] = 255;
		}
	}
}

} // namespace obspet::m3d
