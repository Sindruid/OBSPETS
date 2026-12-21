// The OBS side: the OBSPETS source (settings, properties, the tick, the hub's events coming in,
// and the rules for which of its pets are on screen and who reacts), and each pet's settings.
#include "pet.hpp"
#include "chat-source.hpp"
#include "editor.hpp"
#include "settings.hpp"
#include "dialog-tweaks.hpp"

#include <obs-frontend-api.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/platform.h>
#include <util/threading.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>

namespace obspet {

const char *PET_SOURCE_ID = "obspet";   // OBS saves sources by this id: changing it orphans existing Pets
static const char *DEFAULT_PACKS[] = {"cat-ginger"};   // the first one found is the default character
// the characters pets 2, 3, ... start as (the default character if one isn't there)
static const char *EXTRA_PACKS[] = {"dog-retriever", "cat-black", "dog-husky", "cat-tabby", "dog-akita"};

static const struct {
	const char *id;
	Hear h;
} HEAR[] = {{"both", Hear::Both}, {"stream", Hear::Stream}, {"me", Hear::Me}, {"off", Hear::Off}};

static Hear hear_of(const std::string &id)
{
	for (auto &h : HEAR)
		if (id == h.id)
			return h.h;
	return Hear::Both;
}

static std::mutex g_pets_mu;
static std::set<PetSource *> g_pets;

void with_pets(const std::function<void(PetSource &)> &f)
{
	std::lock_guard<std::mutex> g(g_pets_mu);   // (a source can't be destroyed while this is held)
	for (auto *p : g_pets)
		f(*p);
}

static std::string slot_key(const char *base, int slot)
{
	return slot ? base + std::to_string(slot + 1) : std::string(base);
}

// Every reaction a pet can be set not to do (each pet's "Reactions" list): the alert kinds,
// channel points (REWARD_KINDS) and the chat reactions (MOOD_NAMES). Pet N does it unless "do_<id>N" is off.
static const struct {
	const char *id, *label;
} REACTS[] = {
	{"follow", "Follows"},
	{"sub", "Subs"},
	{"gift", "Gifted subs"},
	{"bits", "Bits, Kicks and Super Chats"},
	{"raid", "Raids"},
	{"pet", "Channel points: pets"},
	{"toy", "Channel points: ball"},
	{"spin", "Channel points: OIIA spin"},
	{"happy", "Chat: happy hop"},
	{"love", "Chat: hearts"},
	{"greet", "Chat: says hi"},
	{"curious", "Chat: curious"},
	{"show_off", "Chat: shows off"},
	{"play", "Chat: plays"},
	{"zoomies", "Chat: zoomies"},
	{"vibe", "Chat: bobs to music"},
	{"beg", "Chat: begs"},
	{"sleepy", "Chat: naps"},
	{"hop_on", "Chat: hops onto the chat"},
	{"hop_off", "Chat: hops off the chat"},
	{"swat_chat", "Chat: swats at the chat"},
	{"judge", "Chat: unimpressed"},
	{"sulk", "Chat: sulks"},
	{"startled", "Chat: startled"},
	{"scared", "Chat: scared"},
	{"angry", "Chat: angry"},
	{"yank", "Chat: rips a message out"},
};

// Who hears each reaction's sounds: "sfx_<id>" (both, stream, me or off) for every REACTS id and
// these two. Unset: the source's "hear".
static const char *SFX_MORE[] = {"automod", "idle"};   // Auto mod ripping a message out, and its own doings

static std::string do_key(const char *id, int slot)
{
	return slot_key((std::string("do_") + id).c_str(), slot);
}

std::string Pet::k(const char *base) const
{
	return slot_key(base, slot);
}

// ------------------------------------------------------------------ packs

static std::string default_pack()
{
	auto all = list_packs();
	for (const char *want : DEFAULT_PACKS)
		for (auto &p : all)
			if (p.id == want)
				return p.id;
	return all.empty() ? "" : all[0].id;
}

// (only the first pet can use a folder from anywhere)
static std::string pack_path(obs_data_t *s, int slot)
{
	std::string dir = slot ? "" : str(s, "pack_dir");
	if (!dir.empty())
		return dir;
	std::string want = str(s, slot_key("pack", slot).c_str());
	auto all = list_packs();
	for (auto &p : all)
		if (p.id == want)
			return p.path;
	std::string def = default_pack();
	for (auto &p : all)
		if (p.id == def)
			return p.path;
	return "";
}

// The sprite sheet as a texture, its colors changed by the pack's look (see Look in pack.hpp). The
// editor's preview (lookPixels in editor.js) does the same steps; this is done once, on the pixels.
// `cpu`: also a copy of those pixels as RGBA (for the 3D estimate, model3d.hpp).
static void to_rgba(const uint8_t *data, gs_color_format fmt, uint32_t cx, uint32_t cy, m3d::Image &out)
{
	out = m3d::Image();
	if (fmt != GS_RGBA && fmt != GS_BGRA && fmt != GS_BGRX)
		return;
	out.reset((int)cx, (int)cy);
	bool swap = fmt != GS_RGBA;
	for (size_t i = 0, n = (size_t)cx * cy; i < n; i++) {
		const uint8_t *p = data + i * 4;
		uint8_t *o = &out.px[i * 4];
		o[0] = swap ? p[2] : p[0];
		o[1] = p[1];
		o[2] = swap ? p[0] : p[2];
		o[3] = fmt == GS_BGRX ? 255 : p[3];
	}
}

static gs_texture_t *sheet_texture(const std::string &path, const Look &L, m3d::Image *cpu = nullptr)
{
	enum gs_color_format fmt = GS_UNKNOWN;
	uint32_t cx = 0, cy = 0;
	uint8_t *data = gs_create_texture_file_data(path.c_str(), &fmt, &cx, &cy);
	if (!data)
		return nullptr;
	bool rgba = fmt == GS_RGBA, bgra = fmt == GS_BGRA || fmt == GS_BGRX;
	if (L.any() && (rgba || bgra)) {
		double r = L.hue * 3.14159265358979 / 180, a = std::cos(r), b = std::sin(r);
		const double m[3][3] = {
			{0.213 + 0.787 * a - 0.213 * b, 0.715 - 0.715 * a - 0.715 * b, 0.072 - 0.072 * a + 0.928 * b},
			{0.213 - 0.213 * a + 0.143 * b, 0.715 + 0.285 * a + 0.140 * b, 0.072 - 0.072 * a - 0.283 * b},
			{0.213 - 0.213 * a - 0.787 * b, 0.715 - 0.715 * a + 0.715 * b, 0.072 + 0.928 * a + 0.072 * b}};
		const double tint[3] = {L.tint.r, L.tint.g, L.tint.b};
		int ri = rgba ? 0 : 2, bi = rgba ? 2 : 0;
		for (size_t i = 0, n = (size_t)cx * cy; i < n; i++) {
			uint8_t *px = data + i * 4;
			if (fmt != GS_BGRX && !px[3])
				continue;
			uint32_t key = ((uint32_t)px[ri] << 16) | ((uint32_t)px[1] << 8) | px[bi];
			if (!L.recolor.empty()) {
				auto it = L.recolor.find(key);
				if (it != L.recolor.end())
					key = it->second;
			}
			double c[3] = {(key >> 16) / 255.0, ((key >> 8) & 255) / 255.0, (key & 255) / 255.0};
			if (L.hue != 0) {
				double o[3];
				for (int k = 0; k < 3; k++)
					o[k] = m[k][0] * c[0] + m[k][1] * c[1] + m[k][2] * c[2];
				for (int k = 0; k < 3; k++)
					c[k] = o[k];
			}
			if (L.saturation != 1) {
				double y = 0.213 * c[0] + 0.715 * c[1] + 0.072 * c[2];
				for (double &v : c)
					v = y + (v - y) * L.saturation;
			}
			for (int k = 0; k < 3; k++) {
				double v = std::clamp(c[k], 0.0, 1.0);
				v = (v - 0.5) * L.contrast + 0.5;
				v = std::clamp(v, 0.0, 1.0);
				v = L.lightness >= 0 ? v + (1 - v) * L.lightness : v * (1 + L.lightness);
				v = v * (1 - L.tint_amount) + v * tint[k] * L.tint_amount;
				c[k] = v;
			}
			px[ri] = (uint8_t)std::clamp(std::round(c[0] * 255), 0.0, 255.0);
			px[1] = (uint8_t)std::clamp(std::round(c[1] * 255), 0.0, 255.0);
			px[bi] = (uint8_t)std::clamp(std::round(c[2] * 255), 0.0, 255.0);
		}
	}
	if (cpu)
		to_rgba(data, fmt, cx, cy, *cpu);
	obs_enter_graphics();
	gs_texture_t *t = gs_texture_create(cx, cy, fmt, 1, (const uint8_t **)&data, 0);
	obs_leave_graphics();
	bfree(data);
	return t;
}

// a picture file's pixels as RGBA (empty: it won't load)
static void rgba_file(const std::string &path, m3d::Image &out)
{
	out = m3d::Image();
	if (path.empty())
		return;
	gs_color_format fmt = GS_UNKNOWN;
	uint32_t cx = 0, cy = 0;
	uint8_t *px = gs_create_texture_file_data(path.c_str(), &fmt, &cx, &cy);
	if (px && cx && cy && cx <= 4096 && cy <= 4096)
		to_rgba(px, fmt, cx, cy, out);
	bfree(px);
}

// A fine hat's mipmaps (4 bytes a pixel, alpha last): the picture in the corner of a power-of-two
// square (OBS has mipmaps only for those), then each level half the last. The see-through pixels
// take the colour next to them first, so the smooth scaling never darkens its edge.
static std::vector<std::vector<uint8_t>> hat_mips(const uint8_t *px, uint32_t cx, uint32_t cy, uint32_t &W, uint32_t &H)
{
	W = H = 1;
	while (W < cx)
		W <<= 1;
	while (H < cy)
		H <<= 1;
	std::vector<uint8_t> l0((size_t)W * H * 4, 0);
	for (uint32_t y = 0; y < cy; y++)
		memcpy(&l0[(size_t)y * W * 4], px + (size_t)y * cx * 4, (size_t)cx * 4);
	std::vector<uint8_t> known((size_t)W * H, 0);
	for (size_t i = 0; i < known.size(); i++)
		known[i] = l0[i * 4 + 3] > 0;
	for (int pass = 0; pass < 8; pass++) {   // (a few pixels out is all the smoothing ever reaches)
		std::vector<uint8_t> was = known;
		for (uint32_t y = 0; y < H; y++)
			for (uint32_t x = 0; x < W; x++) {
				size_t i = (size_t)y * W + x;
				if (was[i])
					continue;
				int sum[3] = {0, 0, 0}, n = 0;
				for (int dy = -1; dy <= 1; dy++)
					for (int dx = -1; dx <= 1; dx++) {
						int nx = (int)x + dx, ny = (int)y + dy;
						if (nx < 0 || ny < 0 || nx >= (int)W || ny >= (int)H || !was[(size_t)ny * W + nx])
							continue;
						for (int c = 0; c < 3; c++)
							sum[c] += l0[((size_t)ny * W + nx) * 4 + c];
						n++;
					}
				if (!n)
					continue;
				for (int c = 0; c < 3; c++)
					l0[i * 4 + c] = (uint8_t)(sum[c] / n);
				known[i] = 1;
			}
	}
	std::vector<std::vector<uint8_t>> out;
	out.push_back(std::move(l0));
	for (uint32_t w = W, h = H; w > 1 || h > 1;) {
		uint32_t w2 = std::max(1u, w / 2), h2 = std::max(1u, h / 2);
		const std::vector<uint8_t> &a = out.back();
		std::vector<uint8_t> b((size_t)w2 * h2 * 4);
		for (uint32_t y = 0; y < h2; y++)
			for (uint32_t x = 0; x < w2; x++) {
				int alpha = 0, col[3] = {0, 0, 0}, plain[3] = {0, 0, 0};
				for (uint32_t sy = 0; sy < 2; sy++)
					for (uint32_t sx = 0; sx < 2; sx++) {
						const uint8_t *p = &a[((size_t)std::min(h - 1, y * 2 + sy) * w + std::min(w - 1, x * 2 + sx)) * 4];
						alpha += p[3];
						for (int c = 0; c < 3; c++) {
							col[c] += p[c] * p[3];
							plain[c] += p[c];
						}
					}
				uint8_t *q = &b[((size_t)y * w2 + x) * 4];
				for (int c = 0; c < 3; c++)
					q[c] = (uint8_t)(alpha ? col[c] / alpha : plain[c] / 4);
				q[3] = (uint8_t)(alpha / 4);
			}
		out.push_back(std::move(b));
		w = w2;
		h = h2;
	}
	return out;
}

// the character's hat picture as a texture (nullptr: it has none, or it won't load). w, h: the
// picture's size (a fine hat's texture is bigger: see hat_mips)
static gs_texture_t *hat_texture(const Pack &P, uint32_t &w, uint32_t &h)
{
	w = h = 0;
	if (P.hat.image.empty())
		return nullptr;
	// (the file is read outside the graphics lock: raid visitors' hats load on a thread of their own)
	gs_color_format fmt = GS_UNKNOWN;
	uint32_t cx = 0, cy = 0;
	uint8_t *px = gs_create_texture_file_data(P.hat.image.c_str(), &fmt, &cx, &cy);
	gs_texture_t *t = nullptr;
	if (px && !hat_pixel_art(P.hat.size) && (fmt == GS_RGBA || fmt == GS_BGRA) && cx && cy && cx <= 2048 && cy <= 2048) {
		uint32_t W = 0, H = 0;
		auto levels = hat_mips(px, cx, cy, W, H);
		std::vector<const uint8_t *> ptrs;
		for (auto &l : levels)
			ptrs.push_back(l.data());
		obs_enter_graphics();
		t = gs_texture_create(W, H, fmt, (uint32_t)ptrs.size(), ptrs.data(), 0);
		obs_leave_graphics();
	}
	if (!t && px) {   // pixel art, or a fine hat that can't have mipmaps: the picture as it is
		obs_enter_graphics();
		t = gs_texture_create(cx, cy, fmt, 1, (const uint8_t **)&px, 0);
		obs_leave_graphics();
	}
	bfree(px);
	if (t) {
		w = cx;
		h = cy;
	} else {
		warn("%s: the hat's picture didn't load: %s", P.name.c_str(), P.hat.image.c_str());
	}
	return t;
}

// every sound file a character can play (its own, and the default ones it falls back on)
static std::vector<std::string> sound_files(const Pack &P)
{
	std::set<std::string> all;
	for (auto &[role, r] : P.sounds)
		all.insert(r.files.begin(), r.files.end());
	return {all.begin(), all.end()};
}

void Pet::use_pack(const std::string &dir)
{
	std::string err;
	if (dir.empty()) {
		err = "no characters found. Reinstall OBSPETS or add one via Character Folders → Open Folder in settings.";
	} else {
		std::shared_ptr<Pack> P = load_pack(dir, err);
		if (P) {
			auto sheet_rgba = std::make_shared<m3d::Image>();
			gs_texture_t *t = sheet_texture(P->sheet, P->look, sheet_rgba.get());
			uint32_t w = 0, h = 0;
			if (t) {
				obs_enter_graphics();
				w = gs_texture_get_width(t);
				h = gs_texture_get_height(t);
				obs_leave_graphics();
			}
			if (!t) {
				err = "the sprite sheet didn't load: " + P->sheet;
			} else {
				// frames past the edge of the sheet
				auto check = [&](const std::string &what, const Cell &c) {
					if ((c.col + 1) * P->cw > (int)w || (c.row + 1) * P->ch > (int)h)
						P->warnings.push_back(what + " uses the cell at column " + std::to_string(c.col) + ", row " +
								      std::to_string(c.row) + ", past the edge of the sheet");
				};
				std::set<const Anim *> seen;
				for (const char *k : ANIMS) {
					const Anim &a = P->anim(k);
					if (seen.insert(&a).second)
						for (auto &c : a.cells)
							check(std::string("animation ") + k, c);
				}
				for (const char *k : POSES)
					for (auto &c : P->poses[k].cells)
						check(std::string("pose ") + k, c);
				for (auto &w8 : P->warnings)
					warn("%s: %s", P->name.c_str(), w8.c_str());
				uint32_t hw = 0, hh = 0;
				gs_texture_t *ht = hat_texture(*P, hw, hh);
				obs_enter_graphics();
				if (tex)
					gs_texture_destroy(tex);
				if (hat_tex)
					gs_texture_destroy(hat_tex);
				obs_leave_graphics();
				tex = t;
				tw = w;
				th = h;
				hat_tex = ht;
				hat_w = hw;
				hat_h = hh;
				pack = P;
				// for the 3D estimate (a stunt under way builds it again from these)
				sheet_cpu = sheet_rgba;
				auto hat_rgba = std::make_shared<m3d::Image>();
				rgba_file(P->hat.image, *hat_rgba);
				hat_cpu = hat_rgba;
				model.reset();
				info("character %s from %s", P->name.c_str(), P->dir.c_str());
			}
		}
	}
	if (!err.empty())
		warn("%s", err.c_str());
	{
		std::lock_guard<std::mutex> g(mu_);
		pack_err = err;
		ui.pack = pack;
		ui.pack_err = err;
	}
	if (slot == 0) {
		std::lock_guard<std::mutex> g(owner->mu_);
		owner->ui.pack = pack;
		owner->ui.pack_err = err;
	}
}

std::string PetSource::pack_status()
{
	PackPtr P;
	std::string err;
	{
		std::lock_guard<std::mutex> g(mu_);
		P = ui.pack;
		err = ui.pack_err;
	}
	if (!P)
		return "No character loaded: " + (err.empty() ? std::string("pick one above.") : err);
	int own = 0;
	for (auto &kv : P->sounds)
		own += kv.second.fallback ? 0 : 1;
	std::string s = P->name + (!P->nsounds ? " is loaded. It has no sounds."
				   : own == P->nsounds ? " is loaded, with its own sounds."
				   : own ? " is loaded, with its own sounds and OBSPETS's " + P->sound_set + " sounds for the rest."
					 : " is loaded, with OBSPETS's " + P->sound_set + " sounds.");
	if (!P->borrowed.empty())
		s += "\nStand-ins for missing animations: " + P->borrowed + ".";
	std::string off;
	for (auto &r : REACTS) {
		std::string need = P->lacks(r.id);
		if (!need.empty())
			off += (off.empty() ? "" : "; ") + std::string(r.label) + " (needs " + need + ")";
	}
	if (!off.empty())
		s += "\nOff until it has the animation: " + off + ".";
	if (!err.empty())
		s += "\nThe last reload failed, so this is still the old one: " + err;
	for (size_t i = 0; i < P->warnings.size(); i++) {
		if (i >= 6) {
			s += "\n(and " + std::to_string(P->warnings.size() - 6) + " more in the log)";
			break;
		}
		s += "\n\xE2\x80\xA2 " + P->warnings[i];
	}
	return s;
}

void PetSource::reload_pack(const std::string &id)
{
	post([id](PetSource &o) {
		Data s(obs_source_get_settings(o.source));
		for (auto &p : o.pets) {
			bool uses = id.empty() || (p->pack && p->pack->id == id) ||
				    (str(s.get(), p->k("pack").c_str()) == id && (p->slot || str(s.get(), "pack_dir").empty()));
			if (!uses)
				continue;
			p->pack_key.clear();
			p->update(s.get());
		}
		o.drop_sheets();   // (raid visitors load it afresh; ones on screen keep theirs)
		o.profile_changed();
		o.status_dirty_ = true;
	});
}

std::vector<PackPtr> PetSource::packs_shown()
{
	std::vector<PackPtr> out;
	std::lock_guard<std::mutex> g(pets_mu_);
	for (auto &p : pets) {
		std::lock_guard<std::mutex> g2(p->mu_);
		if (p->ui.pack)
			out.push_back(p->ui.pack);
	}
	return out;
}

// ------------------------------------------------------------------ who hears it

static obs_monitoring_type monitoring_of(Hear h)
{
	return h == Hear::Stream ? OBS_MONITORING_TYPE_NONE
	       : h == Hear::Me   ? OBS_MONITORING_TYPE_MONITOR_ONLY
				 : OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT;
}

// OBS 33 has monitoring on or off only (monitored sources always reach the stream too), and its
// monitoring "type" calls are deprecated (each logs a warning). We build against older headers,
// so the new calls are looked up at run time.
using SetMonitoring = void (*)(obs_source_t *, bool);
using GetMonitoring = bool (*)(const obs_source_t *);
static FARPROC obs_proc(const char *name)
{
	HMODULE m = GetModuleHandleW(L"obs.dll");
	return m ? GetProcAddress(m, name) : nullptr;
}
static SetMonitoring set_monitoring_enabled()
{
	static auto f = reinterpret_cast<SetMonitoring>(obs_proc("obs_source_set_monitoring_enabled"));
	return f;
}
static GetMonitoring get_monitoring_enabled()
{
	static auto f = reinterpret_cast<GetMonitoring>(obs_proc("obs_source_get_monitoring_enabled"));
	return f;
}

static void apply_monitoring(obs_source_t *s, Hear h)
{
	if (auto f = set_monitoring_enabled())
		f(s, h != Hear::Stream);
	else
		obs_source_set_monitoring_type(s, monitoring_of(h));
}

static const char *read_monitoring(obs_source_t *s)
{
	if (auto f = get_monitoring_enabled())
		return f(s) ? "both" : "stream";
	obs_monitoring_type m = obs_source_get_monitoring_type(s);
	return m == OBS_MONITORING_TYPE_NONE ? "stream" : m == OBS_MONITORING_TYPE_MONITOR_ONLY ? "me" : "both";
}

// OBS 32 and newer stop the echo themselves: when a Desktop Audio (Audio Output Capture) source
// records the monitoring device, OBS leaves monitored sources out of the tracks it shares, so the
// stream gets the pet once, through the capture. Older OBS sends it twice.
bool obs_prevents_monitoring_echo()
{
	return obs_get_version() >= MAKE_SEMANTIC_VERSION(32, 0, 0);
}

// The source itself is the stream's side, so it's never monitored; its ears are the streamer's,
// always monitored (audio.hpp). On the UI thread, which owns monitoring.
static void set_sides(obs_source_t *src, obs_source_t *ears, bool all_tracks)
{
	struct A {
		obs_weak_source_t *w, *e;
		bool all;
	};
	obs_queue_task(
		OBS_TASK_UI,
		[](void *p) {
			auto *a = static_cast<A *>(p);
			if (obs_source_t *s = obs_weak_source_get_source(a->w)) {
				if (a->all)
					obs_source_set_audio_mixers(s, 0x3F);
				if (strcmp(read_monitoring(s), "stream") != 0) {
					info("%s: monitoring off (who hears each sound is set in OBSPETS Settings, Sound)",
					     obs_source_get_name(s));
					apply_monitoring(s, Hear::Stream);
				}
				obs_source_release(s);
			}
			if (obs_source_t *e = a->e ? obs_weak_source_get_source(a->e) : nullptr) {
				if (strcmp(read_monitoring(e), "stream") == 0)
					apply_monitoring(e, Hear::Me);
				obs_source_release(e);
			}
			obs_weak_source_release(a->w);
			obs_weak_source_release(a->e);
			delete a;
		},
		new A{obs_source_get_weak_source(src), ears ? obs_source_get_weak_source(ears) : nullptr, all_tracks}, false);
}

// On the first frame. A Pet saved by 0.1 (which had no sound) comes back with no audio tracks at
// all, and loading a scene sets the tracks and monitoring from the save after the source is made.
// So this waits for the first frame (this thread), and hands it to the UI thread, where it runs
// after the loading. The first time: every audio track. Every time: the two sides (set_sides).
static void first_audio(obs_source_t *src, obs_source_t *ears, bool first)
{
	set_sides(src, ears, first);
}

// ------------------------------------------------------------------ settings

// The size that suits the canvas: 5 on 1080p, more on bigger canvases, less on smaller ones.
static int default_scale()
{
	obs_video_info ovi;
	if (!obs_get_video_info(&ovi) || !ovi.base_height)
		return 5;
	return std::clamp((int)std::lround(5.0 * ovi.base_height / 1080.0), 2, 12);
}

static std::string extra_pack(int slot)
{
	std::string want = EXTRA_PACKS[(slot - 1) % (int)(sizeof EXTRA_PACKS / sizeof *EXTRA_PACKS)];
	for (auto &p : list_packs())
		if (p.id == want)
			return want;
	return default_pack();
}

void PetSource::defaults(obs_data_t *s)
{
	// more pets (pet 1 is "pack", "name", "scale", "weight"; pet 2 is "pack2", ...)
	obs_data_set_default_int(s, "pets", 1);
	for (int i = 0; i < MAX_PETS; i++) {
		if (i) {
			obs_data_set_default_string(s, slot_key("pack", i).c_str(), extra_pack(i).c_str());
			obs_data_set_default_string(s, slot_key("name", i).c_str(), "");   // (empty: its character's name)
			obs_data_set_default_int(s, slot_key("scale", i).c_str(), default_scale());
		}
		obs_data_set_default_int(s, slot_key("weight", i).c_str(), 5);
		obs_data_set_default_bool(s, slot_key("hat", i).c_str(), true);
		// movement (read_move, read_fly; OBSPETS Settings, Movement): "" / -1 is its character's own, so a
		// new character brings its own way of moving. How its wings look is the character's alone.
		obs_data_set_default_string(s, slot_key("fly", i).c_str(), "");        // "", "on", "off"
		obs_data_set_default_string(s, slot_key("fly_jumps", i).c_str(), "");  // "", "on", "off"
		for (const char *k : {"fly_often", "fly_high"})   // percent
			obs_data_set_default_int(s, slot_key(k, i).c_str(), -1);
		obs_data_set_default_int(s, slot_key("fly_secs", i).c_str(), -1);
		for (const char *k : {"move_walk", "move_run", "move_jump", "move_hops", "move_climbs", "move_runs"})   // percent
			obs_data_set_default_int(s, slot_key(k, i).c_str(), -1);
		for (auto &r : REACTS)
			obs_data_set_default_bool(s, do_key(r.id, i).c_str(), true);
	}
	obs_data_set_default_string(s, "who", "turns");      // turns, random, all
	obs_data_set_default_int(s, "at_once", MAX_PETS);    // (more than there are: all of them)
	obs_data_set_default_int(s, "swap_min", 10);         // (0: never)
	obs_data_set_default_bool(s, "swap_alert", false);
	obs_data_set_default_string(s, "next_in", "turns");  // turns, random

	obs_data_set_default_string(s, "pack", default_pack().c_str());
	obs_data_set_default_string(s, "pack_dir", "");
	obs_data_set_default_string(s, "name", "");
	obs_data_set_default_int(s, "scale", default_scale());
	obs_data_set_default_int(s, "floor", 24);
	obs_data_set_default_string(s, "perch", "");   // empty: found by name ("chat"); NO_SOURCE: none
	obs_data_set_default_string(s, "avoid", "");   // (before 0.2: names, comma separated; now avoid_list)
	obs_data_set_default_string(s, "avoid_add", "");
	obs_data_set_default_double(s, "visit", 0.5);
	obs_data_set_default_bool(s, "perch_box", false);    // another chat (not OBSPETS Chat): sit on it
	obs_data_set_default_bool(s, "other_yank", false);   // another chat: yank messages out of it
	obs_data_set_default_double(s, "naps", 1);
	obs_data_set_default_double(s, "energy", 1);
	obs_data_set_default_string(s, "alert", "");   // empty: found by name ("alert"); NO_SOURCE: none
	obs_data_set_default_bool(s, "reactions", true);
	obs_data_set_default_bool(s, "twitch_alerts", true);
	// each channel-point reward's title ({name}: the pet's) and price, used when OBSPETS makes it (and
	// set on it when changed)
	for (const RewardKind &rk : REWARD_KINDS) {
		obs_data_set_default_string(s, rk.key, rk.title);
		obs_data_set_default_int(s, rk.cost_key, rk.cost);
	}
	obs_data_set_default_int(s, "toy_secs", 60);   // how long a pet plays with a ball it's given
	obs_data_set_default_bool(s, "hide_legs", true);   // the spin's 3D estimate leaves its legs off
	obs_data_set_default_bool(s, "moods", true);
	obs_data_set_default_int(s, "chat_sound_every", 20);   // s: when small and clear chat reactions are heard again (0: always; mood-pace.hpp)
	obs_data_set_default_bool(s, "allow_delete", true);
	obs_data_set_default_bool(s, "automod", true);
	obs_data_set_default_bool(s, "automod_show", true);   // (before 0.10; now automod_rip 0 or 100)
	obs_data_set_default_int(s, "automod_rip", 100);      // % of Auto mod's deletes a pet rips out on stream
	obs_data_set_default_bool(s, "automod_hide", true);   // ... with the text turned into a bar
	obs_data_set_default_string(s, "personality", "");
	obs_data_set_default_string(s, "ignore", DEFAULT_BOTS);
	obs_data_set_default_string(s, "label_after", " pet {name}");
	obs_data_set_default_int(s, "label_color", 0xFFDEE4EC);
	Data f = data_new();
	obs_data_set_string(f.get(), "face", strcmp(text_id(), "text_gdiplus") == 0 ? "Segoe UI Semibold" : "Sans Serif");
	obs_data_set_int(f.get(), "size", 26);
	obs_data_set_default_obj(s, "label_font", f.get());
	// (alert overlays read these: "me" and "off" mean the stream doesn't hear the pet)
	obs_data_set_default_string(s, "hear", "both");
	obs_data_set_default_double(s, "ear_vol", 1.0);
	obs_data_set_default_double(s, "stream_vol", 1.0);
	obs_data_set_default_string(s, "test_pick", "follow");
	obs_data_set_default_string(s, "test_more", "mood:happy");
	obs_data_set_default_bool(s, "advanced", false);
	// raids (RaidRules)
	obs_data_set_default_int(s, "raid_min", 1);
	obs_data_set_default_int(s, "raid_big", 10);
	obs_data_set_default_int(s, "raid_huge", 50);
	obs_data_set_default_string(s, "raid_style", "party");
	obs_data_set_default_bool(s, "raid_all", true);
	obs_data_set_default_bool(s, "raid_label", true);
	obs_data_set_default_string(s, "raid_text", "{raider} is raiding with {viewers}!");
	obs_data_set_default_bool(s, "raid_confetti", true);
	obs_data_set_default_bool(s, "raid_guests", true);
	obs_data_set_default_int(s, "raid_per", 5);
	obs_data_set_default_int(s, "raid_max", 8);
	obs_data_set_default_int(s, "raid_stay", 25);
	obs_data_set_default_string(s, "raid_from", "random");
	obs_data_set_default_string(s, "raid_packs", "");   // pack ids, comma separated ("list")
	obs_data_set_default_string(s, "raid_side", "both");
	obs_data_set_default_bool(s, "raid_guest_sounds", false);
}

// The sources to keep off: the list in the properties, plus the old comma-separated text.
static std::vector<std::string> avoid_list(obs_data_t *s)
{
	std::vector<std::string> out;
	auto add = [&](const std::string &n0) {
		std::string n = trim(n0);
		if (!n.empty() && std::find(out.begin(), out.end(), n) == out.end())
			out.push_back(n);
	};
	obs_data_array_t *arr = obs_data_get_array(s, "avoid_list");
	for (size_t i = 0; arr && i < obs_data_array_count(arr); i++) {
		obs_data_t *it = obs_data_array_item(arr, i);
		add(str(it, "value"));
		obs_data_release(it);
	}
	obs_data_array_release(arr);
	for (auto &n : split(str(s, "avoid"), ','))
		add(n);
	return out;
}

static std::string fill_name(std::string s, const std::string &name)
{
	for (size_t at; (at = s.find("{name}")) != std::string::npos;)
		s.replace(at, 6, name);
	return s;
}

// ------------------------------------------------------------------ flying

static bool hex_u32(std::string h, uint32_t &out)
{
	h = trim(h);
	if (!h.empty() && h[0] == '#')
		h = h.substr(1);
	if (h.size() != 6 || h.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
		return false;
	out = (uint32_t)std::stoul(h, nullptr, 16);
	return true;
}

static std::string hat_sig(const std::string &path);

// How this pet flies (FlyRules): its character's `fly` (pack.lua), with how much and how it flies
// changed by its settings. "fly" turns it on or off for any character ("": as its character does);
// every other key left at "" or -1 is its character's own (or the built-in default, for a character
// with no `fly`). Its wings are its character's: those are set in Characters. A raid visitor flies as
// its character does.
static void read_fly(Pet &d, obs_data_t *s)
{
	static const Fly none;
	const Fly &pf = d.pack ? d.pack->fly : none;
	auto text = [&](const char *base) { return d.guest ? std::string() : lower(trim(str(s, d.k(base).c_str()))); };
	auto pct = [&](const char *base, double dflt, double lo, double hi, double k) {
		long long v = d.guest ? -1 : obs_data_get_int(s, d.k(base).c_str());
		return v < 0 ? dflt : std::clamp(v * k, lo, hi);
	};
	FlyRules r;
	std::string mode = text("fly");
	r.on = mode == "on" || (mode != "off" && pf.on);
	r.look.style = wings::style_of(pf.wings);
	if (r.look.style == wings::Style::Own) {
		if (pf.image.empty())
			r.look.style = wings::Style::Dragon;
		else   // (the file's contents too: the editor saves over it)
			r.look.own = pf.image + "|" + std::to_string(pf.frames) + "|" + std::to_string(pf.glide) + "|" + std::to_string(pf.joint_x) +
				     "|" + std::to_string(pf.joint_y) + "|" + (pf.behind ? "1" : "0") + "|" + hat_sig(pf.image);
	}
	std::string col = pf.color, edge = pf.edge;
	if (!hex_u32(col, r.look.color))
		r.look.color = wings::default_color(r.look.style);
	r.look.edge_auto = !hex_u32(edge, r.look.edge);
	if (r.look.edge_auto)
		r.look.edge = 0;
	// the span: about its height, or a bit more than its length, times "size"
	double size = pf.size;
	double body = d.pack ? std::max(d.pack->half * 1.3, d.pack->top) : 15;
	r.look.span = std::round(std::clamp(body * size, 6.0, 140.0));
	r.often = pct("fly_often", pf.often, 0, 1, 0.01);
	r.high = pct("fly_high", pf.high, 0, 1, 0.01);
	r.secs = pct("fly_secs", pf.secs, 2, 120, 1);
	r.flap = pf.flap;
	std::string j = text("fly_jumps");
	r.jumps = j.empty() ? pf.jumps : j == "on";
	// where the wings join its back: pack.lua's fly.at, else over its shoulders
	r.at_x = pf.has_at ? pf.at_x : d.pack ? d.pack->head * 0.12 : 0;
	r.at_y = pf.has_at ? pf.at_y : d.pack ? d.pack->top * 0.74 : 11;
	r.pair = pf.pair;
	d.fly = r;
}

// How this pet gets about on its feet (MoveRules): its character's `move`, or its own settings
// (move_*, percent; -1: its character's). A raid visitor moves as its character does.
static void read_move(Pet &d, obs_data_t *s)
{
	static const Move none;
	const Move &pm = d.pack ? d.pack->move : none;
	auto pct = [&](const char *base, double dflt, double lo, double hi) {
		long long v = d.guest ? -1 : obs_data_get_int(s, d.k(base).c_str());
		return v < 0 ? dflt : std::clamp(v * 0.01, lo, hi);
	};
	MoveRules m;
	m.walk = pct("move_walk", 1, 0.25, 3);
	m.run = pct("move_run", 1, 0.25, 3);
	m.jump = pct("move_jump", pm.jump, 0.3, 2.5);
	m.hops = pct("move_hops", pm.hops, 0, 3);
	m.climbs = pct("move_climbs", pm.climbs, 0, 3);
	m.runs = pct("move_runs", pm.runs, 0, 3);
	d.mv = m;
}

wings::Strip own_wing_strip(const Pack &P)
{
	const Fly &f = P.fly;
	m3d::Image img;
	rgba_file(f.image, img);
	return wings::from_frames(img, f.frames, f.glide, f.joint_x, f.joint_y, f.behind);
}

void make_wings(Pet &d)
{
	if (!d.fly.on || (d.wing_made && d.wing_drawn == d.fly.look))
		return;
	wings::Strip st = d.fly.look.style == wings::Style::Own && d.pack ? own_wing_strip(*d.pack) : wings::make(d.fly.look);
	gs_texture_t *t = nullptr;
	obs_enter_graphics();
	if (!st.empty()) {
		const uint8_t *px = st.img.px.data();
		t = gs_texture_create((uint32_t)st.img.w, (uint32_t)st.img.h, GS_RGBA, 1, &px, 0);
	}
	if (d.wing_tex)
		gs_texture_destroy(d.wing_tex);
	obs_leave_graphics();
	d.wing_tex = t;
	st.img = m3d::Image();   // (only its size is kept)
	d.wing_meta = st;
	d.wing_drawn = d.fly.look;
	d.wing_made = true;
}

// A raid visitor: the first pet's size and the scene's rules. It has no settings of its own, and
// is heard only if "raid_guest_sounds" (then like the raid's own sounds).
void Pet::update_guest(obs_data_t *s)
{
	const Pet &L = *owner->lead_;
	px = L.px;
	S = px * (pack ? pack->unit : 1);
	floor_px = (double)obs_data_get_int(s, "floor");
	perch_name = L.perch_name;
	avoid_names = L.avoid_names;
	sit_names = L.sit_names;
	alert_name = L.alert_name;
	visit = naps = weight = 0;
	energy = 1.4;
	perch_box = other_yank = false;   // (no reading another chat's pixels for each visitor)
	reactions = twitch_alerts = automod = automod_show = false;
	hide_legs = L.hide_legs;
	name = pack ? pack->name : "Pet";
	sfx.clear();
	hear = Hear::Off;
	if (owner->raid.guest_sounds) {
		auto it = L.sfx.find("raid");
		hear = it != L.sfx.end() ? it->second : L.hear;
	}
	wont.clear();
	read_fly(*this, s);
	read_move(*this, s);
	make_wings(*this);
}

// what a hat picture is, to tell when it changes: its bytes, hashed ("": none)
static std::string hat_sig(const std::string &path)
{
	if (path.empty())
		return "";
	FILE *f = os_fopen(path.c_str(), "rb");
	if (!f)
		return "";
	std::string b;
	char buf[16384];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		b.append(buf, n);
	fclose(f);
	return b.empty() ? "" : std::to_string(b.size()) + ":" + std::to_string(std::hash<std::string>{}(b));
}

void Pet::update(obs_data_t *s)
{
	if (guest) {
		update_guest(s);
		return;
	}
	// the pack first: everything below is measured in it
	std::string key = str(s, k("pack").c_str()) + "|" + (slot ? "" : str(s, "pack_dir"));
	if (key != pack_key) {
		pack_key = key;
		clips.clear();
		PackPtr had = pack;
		use_pack(pack_path(s, slot));
		Mixer *m = mixer ? mixer : ears;
		sound_keep = pack && m ? preload_wavs(sound_files(*pack), m->rate()) : nullptr;
		// a character swapped in while it runs starts afresh (the old one's timers are in its units)
		if (had && pack != had && started) {
			mode = Mode::Ground;
			fixed.clear();
			on_frame.clear();
			wiggling = busy = false;
			fl = Flight();
			anim = "idle";
			at = 0;
			has_timer = true;
			timer = 2;
			cb = decide;
			done = nullptr;
		}
	}
	double unit = pack ? pack->unit : 1;
	px = (double)std::clamp<long long>(obs_data_get_int(s, k("scale").c_str()), 1, 12);
	weight = (double)std::clamp<long long>(obs_data_get_int(s, k("weight").c_str()), 0, 10);
	hat_on = obs_data_get_bool(s, k("hat").c_str());
	// a hat put on, taken off or swapped for another (the editor saved, or the "hat" box): it pops.
	// Not for another character, nor before it's on screen.
	if (pack) {
		std::string pic = hat_on && hat_tex ? hat_sig(pack->hat.image) : "";
		if (started && hat_pack == pack->id && pic != hat_pic)
			hat_pop_due = true;
		hat_pack = pack->id;
		hat_pic = pic;
	}
	S = px * unit;   // motion unit: one pixel of a 32 px tall pet, on screen
	read_fly(*this, s);
	read_move(*this, s);
	make_wings(*this);
	floor_px = (double)obs_data_get_int(s, "floor");
	perch_name = trim(str(s, "perch"));
	avoid_names = avoid_list(s);
	sit_names.clear();
	if (obs_data_array_t *arr = obs_data_get_array(s, "sit_on")) {
		for (size_t i = 0; i < obs_data_array_count(arr); i++) {
			obs_data_t *it = obs_data_array_item(arr, i);
			std::string n = trim(str(it, "value"));
			if (!n.empty())
				sit_names.insert(n);
			obs_data_release(it);
		}
		obs_data_array_release(arr);
	}
	visit = obs_data_get_double(s, "visit");
	perch_box = obs_data_get_bool(s, "perch_box");
	other_yank = obs_data_get_bool(s, "other_yank");
	naps = obs_data_get_double(s, "naps");
	energy = obs_data_get_double(s, "energy");
	alert_name = trim(str(s, "alert"));
	reactions = obs_data_get_bool(s, "reactions");
	twitch_alerts = obs_data_get_bool(s, "twitch_alerts");
	automod = obs_data_get_bool(s, "automod");
	automod_show = obs_data_get_int(s, "automod_rip") > 0;
	name = trim(str(s, k("name").c_str()));
	if (name.empty())
		name = pack ? pack->name : "Pet";
	reward = lower(trim(fill_name(str(s, "reward"), name)));
	toy_reward = lower(trim(fill_name(str(s, "toy_reward"), name)));
	stunt_reward.clear();
	for (const char *kind : STUNTS)
		if (const RewardKind *rk = reward_kind(kind))
			stunt_reward[kind] = lower(trim(fill_name(str(s, rk->key), name)));
	toy_secs = (double)std::clamp<long long>(obs_data_get_int(s, "toy_secs"), 10, 600);
	hide_legs = obs_data_get_bool(s, "hide_legs");
	label_after = fill_name(str(s, "label_after"), name);
	label_color = (uint32_t)obs_data_get_int(s, "label_color");
	{
		Data font(obs_data_get_obj(s, "label_font"));
		std::string fkey = font ? obs_data_get_json(font.get()) : "";
		if (fkey != font_key) {
			if (!font_key.empty())
				for (obs_source_t *t : {lname, lrest, yname, ytext})
					if (t) {
						Data u = data_new();
						obs_data_set_obj(u.get(), "font", font.get());
						obs_source_update(t, u.get());
					}
			font_key = fkey;
			if (label_k != 1) {   // (the label went back to the font's own size: keep its outline so too)
				Data u = data_new();
				obs_data_set_int(u.get(), "outline_size", 4);
				for (obs_source_t *t : {lname, lrest})
					if (t)
						obs_source_update(t, u.get());
				label_k = 1;
			}
		}
	}
	hear = hear_of(str(s, "hear"));
	sfx.clear();
	auto route = [&](const char *id) {
		std::string key = std::string("sfx_") + id;
		if (obs_data_has_user_value(s, key.c_str()))
			sfx[id] = hear_of(str(s, key.c_str()));
	};
	for (auto &r : REACTS)
		route(r.id);
	for (const char *id : SFX_MORE)
		route(id);
	owner->scene_t = 0;   // (look at the scene again: the chat, alert or kept-off sources may have changed)

	// what the chat-mood engine needs from this Pet
	// Auto mod runs whether or not the pet reacts to chat; with no chat reactions, it's all the AI
	// is asked about
	bool react_chat = reactions && obs_data_get_bool(s, "moods");
	mood.on = react_chat || automod;
	mood.automod_only = !react_chat;
	mood.allow_delete = automod;
	mood.name = name;
	mood.describe = pack ? pack->describe : "";
	mood.pronouns = pack && !pack->pronouns.empty() ? pack->pronouns : "they";   // the editor saves "they" as empty
	std::string pers = slot ? "" : trim(str(s, "personality"));
	mood.personality = pers.empty() && pack ? pack->personality : pers;
	ignore_own.clear();
	for (auto &n : split(str(s, "ignore"), ',')) {
		std::string u = lower(trim(n));
		if (!u.empty() && u[0] == '@')
			u = u.substr(1);
		if (!u.empty())
			ignore_own.push_back(u);
	}
	merge_ignore(*this);
	wont.clear();
	mood.skip.clear();
	for (auto &r : REACTS)
		// off by choice, or the character has no animation it needs (REACT_NEEDS)
		if (!obs_data_get_bool(s, do_key(r.id, slot).c_str()) || (pack && !pack->lacks(r.id).empty())) {
			wont.insert(r.id);
			// (a rip is also how Auto mod deletes: the model may still pick it; this pet just won't act it out)
			if (strncmp(r.label, "Chat:", 5) == 0 && strcmp(r.id, "yank") != 0)
				mood.skip.push_back(r.id);
		}
	// ripping a deleted message out on stream takes a pet that reacts, and does "yank"
	mood.show_deletes = automod_show && reactions && !wont.count("yank");
	mood.rip_pct = std::clamp((int)obs_data_get_int(s, "automod_rip"), 0, 100);
	mood.hide_deletes = obs_data_get_bool(s, "automod_hide");
	if (mood.automod_only) {   // the model is only offered "none" and "yank" (how Auto mod deletes)
		mood.skip.clear();
		for (int i = 0; i < MOOD_COUNT; i++)
			if (strcmp(MOOD_NAMES[i], "yank") != 0)
				mood.skip.push_back(MOOD_NAMES[i]);
	}
	if (slot == 0) {
		std::lock_guard<std::mutex> g(owner->mu_);
		owner->ui.name = name;
	}
}

// ------------------------------------------------------------------ lifetime

Pet::Pet(PetSource *o, int sl, obs_data_t *settings) : owner(o), slot(sl), source(o->source)
{
	W = o->W;
	H = o->H;
	obs_enter_graphics();
	char *err = nullptr;
	effect = gs_effect_create(EFFECT, "obspet.effect", &err);
	obs_leave_graphics();
	if (!effect)
		warn("the effect didn't compile: %s", err ? err : "?");
	bfree(err);
	if (effect) {
		p_image = gs_effect_get_param_by_name(effect, "image");
		p_frame = gs_effect_get_param_by_name(effect, "frame");
		p_texsize = gs_effect_get_param_by_name(effect, "texsize");
		p_flip = gs_effect_get_param_by_name(effect, "flip");
		p_color = gs_effect_get_param_by_name(effect, "color");
		p_alpha = gs_effect_get_param_by_name(effect, "alpha");
	}
	mixer = o->mixer.get();
	ears = o->ear_mixer.get();
	update(settings);
	Data font(obs_data_get_obj(settings, "label_font"));
	lname = text_source("obspet label name", font.get());
	lrest = text_source("obspet label rest", font.get());
	yname = text_source("obspet yank name", font.get());
	ytext = text_source("obspet yank text", font.get());
}

Pet::Pet(PetSource *o, SheetPtr sh, obs_data_t *settings) : owner(o), slot(-1), source(o->source), guest(true), sheet(std::move(sh))
{
	W = o->W;
	H = o->H;
	const Pet &L = *o->lead_;   // its effect (the visitor doesn't make one of its own)
	effect = L.effect;
	p_image = L.p_image;
	p_frame = L.p_frame;
	p_texsize = L.p_texsize;
	p_flip = L.p_flip;
	p_color = L.p_color;
	p_alpha = L.p_alpha;
	pack = sheet->pack;
	tex = sheet->tex;
	tw = sheet->w;
	th = sheet->h;
	hat_tex = sheet->hat;
	hat_w = sheet->hat_w;
	hat_h = sheet->hat_h;
	mixer = o->mixer.get();
	ears = o->ear_mixer.get();
	update(settings);   // (no label: a visitor never shows one)
}

Pet::~Pet()
{
	if (guest) {   // (the lead pet's effect, and the sheet's textures)
		effect = nullptr;
		tex = hat_tex = nullptr;
	}
	free_gfx(*this);
}

Sheet::~Sheet()
{
	if (tex || hat) {
		obs_enter_graphics();
		if (tex)
			gs_texture_destroy(tex);
		if (hat)
			gs_texture_destroy(hat);
		obs_leave_graphics();
	}
}

PetSource::PetSource(obs_data_t *settings, obs_source_t *src) : source(src)
{
	box_w = (int)std::clamp<long long>(obs_data_get_int(settings, "box_w"), 0, BOX_MAX);
	box_h = (int)std::clamp<long long>(obs_data_get_int(settings, "box_h"), 0, BOX_MAX);
	size_from_box();
	mixer = std::make_unique<Mixer>(src);
	ears = create_ears(obs_source_get_name(src));
	if (ears)
		ear_mixer = std::make_unique<Mixer>(ears);
	else
		warn("couldn't make the source for what you hear: sounds set to you only won't play");
	// Once, the first time this version runs it: every audio track (see tick: setup_audio).
	if (!obs_data_get_bool(settings, "audio_set")) {
		obs_data_set_bool(settings, "audio_set", true);
		setup_audio = true;
	}
	// before 0.5: a Sounds tick box, and two sliders for how often it reacts to chat
	if (obs_data_has_user_value(settings, "sounds")) {
		if (!obs_data_get_bool(settings, "sounds"))
			obs_data_set_string(settings, "hear", "off");
		obs_data_erase(settings, "sounds");
	}
	// a pet's own "how chatty" (before 0.5 two sliders, then a choice, then seconds in 0.6) is gone:
	// the account's pace was the only one. 0.10's "react_every" (what it acted out) is gone too: it
	// acts every reaction out, and "chat_sound_every" decides which ones are heard
	for (const char *k : {"mood_every", "mood_gap", "chatty", "chatty_s", "react_every"})
		obs_data_erase(settings, k);
	// 0.6: Auto mod has its own switches (it ran when chat reactions did,
	// and "Auto mod only" hid the pet and its reactions: now that's chat reactions off)
	if (!obs_data_has_user_value(settings, "automod")) {
		auto on = [&](const char *k) { return !obs_data_has_user_value(settings, k) || obs_data_get_bool(settings, k); };
		bool only = obs_data_get_bool(settings, "automod_only");
		obs_data_set_bool(settings, "automod", on("allow_delete") && ((on("reactions") && on("moods")) || only));
		if (only) {
			obs_data_set_bool(settings, "moods", false);
			obs_data_set_bool(settings, "automod_show", false);
		}
	}
	obs_data_erase(settings, "automod_only");
	// 0.10: "Pet rips it out" or "It just disappears" became how often it rips (automod_rip, in %)
	if (obs_data_has_user_value(settings, "automod_show")) {
		if (!obs_data_has_user_value(settings, "automod_rip"))
			obs_data_set_int(settings, "automod_rip", obs_data_get_bool(settings, "automod_show") ? 100 : 0);
		obs_data_erase(settings, "automod_show");
	}
	// written by the chat and alert pages that talked to it over obs-websocket (before 0.5)
	for (const char *k : {"chat_top", "chat_h", "chat_seq", "pet_seq", "pet_user", "pet_color", "alert_kind", "alert_n",
			      "alert_seq", "mood_kind", "mood_seq", "mood_user", "mood_color", "mood_text", "mood_fx", "mood_fy",
			      "mood_img", "yank_ack"})
		obs_data_erase(settings, k);
	// the old comma-separated "keep off" text becomes the list
	if (!str(settings, "avoid").empty()) {
		obs_data_array_t *arr = obs_data_array_create();
		for (auto &n : avoid_list(settings)) {
			Data it = data_new();
			obs_data_set_string(it.get(), "value", n.c_str());
			obs_data_array_push_back(arr, it.get());
		}
		obs_data_set_array(settings, "avoid_list", arr);
		obs_data_array_release(arr);
		obs_data_set_string(settings, "avoid", "");
	}
	pets.push_back(std::make_unique<Pet>(this, 0, settings));
	lead_ = pets[0].get();
	// a new pet is called what its character is called (the name box is never blank)
	if (trim(str(settings, "name")).empty() && lead_->pack)
		obs_data_set_string(settings, "name", lead_->pack->name.c_str());
	update(settings);
	{
		std::lock_guard<std::mutex> g(g_pets_mu);
		g_pets.insert(this);
	}
	Hub::get().add(this);
	profile_changed();
}

PetSource::~PetSource()
{
	mixer.reset();             // (its thread stops before the pets go)
	ear_mixer.reset();
	destroy_ears(ears);
	Hub::get().remove(this);   // (after this, no hub thread calls into it)
	{
		std::lock_guard<std::mutex> g(g_pets_mu);
		g_pets.erase(this);
	}
	{
		std::lock_guard<std::mutex> g(loads_.mu);   // (the visitors' loader: it ends after the sheet it's on)
		loads_.quit = true;
	}
	if (loads_.thread.joinable())
		loads_.thread.join();
	guests.clear();   // (before the pets: they use the first one's effect; then their sheets)
	drop_sheets();
	{
		std::lock_guard<std::mutex> g(pets_mu_);
		pets.clear();
	}
	if (box_tr) {
		obs_enter_graphics();
		gs_texrender_destroy(box_tr);
		obs_leave_graphics();
	}
}

void PetSource::update(obs_data_t *s)
{
	box_w = (int)std::clamp<long long>(obs_data_get_int(s, "box_w"), 0, BOX_MAX);
	box_h = (int)std::clamp<long long>(obs_data_get_int(s, "box_h"), 0, BOX_MAX);
	hear = hear_of(str(s, "hear"));
	ear_trim = std::clamp(obs_data_get_double(s, "ear_vol"), 0.0, 2.0);
	if (mixer)   // the stream's side: the source's own fader, times this
		mixer->set_gain((float)std::clamp(obs_data_get_double(s, "stream_vol"), 0.0, 2.0));

	std::string w = str(s, "who");
	who = w == "random" ? Who::Random : w == "all" ? Who::All : Who::Turns;
	at_once = (int)std::clamp<long long>(obs_data_get_int(s, "at_once"), 1, MAX_PETS);
	double every = 60.0 * (double)std::clamp<long long>(obs_data_get_int(s, "swap_min"), 0, 600);
	if (every != swap_every)
		swap_t = every;
	swap_every = every;
	swap_alert = obs_data_get_bool(s, "swap_alert");
	next_random = str(s, "next_in") == "random";

	auto num = [&](const char *k, long long lo, long long hi) { return (int)std::clamp<long long>(obs_data_get_int(s, k), lo, hi); };
	auto one_of = [&](const char *k, std::initializer_list<const char *> ok) {
		std::string v = str(s, k);
		for (const char *o : ok)
			if (v == o)
				return v;
		return std::string(*ok.begin());
	};
	raid.min = num("raid_min", 1, 100000);
	raid.big = num("raid_big", 2, 100000);
	raid.huge = std::max(raid.big + 1, num("raid_huge", 3, 100000));
	raid.style = one_of("raid_style", {"party", "zoomies", "guard", "chill"});
	raid.all = obs_data_get_bool(s, "raid_all");
	raid.label = obs_data_get_bool(s, "raid_label");
	raid.text = str(s, "raid_text").substr(0, 160);
	raid.confetti = obs_data_get_bool(s, "raid_confetti");
	raid.guests = obs_data_get_bool(s, "raid_guests");
	raid.per = num("raid_per", 1, 10000);
	raid.max = num("raid_max", 1, MAX_GUESTS);
	raid.stay = num("raid_stay", 5, 300);
	raid.from = one_of("raid_from", {"random", "mine", "list"});
	raid.packs.clear();
	for (auto &id : split(str(s, "raid_packs"), ','))
		if (!trim(id).empty())
			raid.packs.push_back(trim(id));
	raid.side = one_of("raid_side", {"both", "left", "right"});
	raid.guest_sounds = obs_data_get_bool(s, "raid_guest_sounds");
	chat_sound_every = num("chat_sound_every", 0, 600);

	// the pets: as many as asked for (a new one starts off screen; balance() brings it on)
	int n = (int)std::clamp<long long>(obs_data_get_int(s, "pets"), 1, MAX_PETS);
	{
		std::lock_guard<std::mutex> g(pets_mu_);
		while ((int)pets.size() > n)
			pets.pop_back();
		while ((int)pets.size() < n)
			pets.push_back(std::make_unique<Pet>(this, (int)pets.size(), s));
	}
	for (auto &p : pets)
		p->update(s);
	for (auto &g : guests)
		g->update(s);
	profile_changed();

	// what the channel-point rewards are called: its pets' names and the titles (Hub::want_titles)
	RewardInfo ri;
	ri.source = obs_source_get_name(source) ? obs_source_get_name(source) : "";
	for (auto &p : pets) {
		if (obs_obj_is_private(source))
			break;   // (a private copy isn't a pet on stream: no names, so it doesn't count)
		std::string nm = trim(str(s, p->k("name").c_str()));
		if (nm.empty() && p->pack)
			nm = p->pack->name;
		ri.names.push_back(nm);   // ("" until its character has loaded: the hub waits)
	}
	for (const RewardKind &rk : REWARD_KINDS)
		ri.tmpl[rk.kind] = str(s, rk.key);
	bool changed;
	{
		std::lock_guard<std::mutex> g(reward_mu_);
		changed = ri.names != reward_info_.names || ri.tmpl != reward_info_.tmpl || ri.source != reward_info_.source;
		if (changed)
			reward_info_ = ri;
	}
	if (changed)
		Hub::get().rewards_changed();
}

PetClient::RewardInfo PetSource::reward_info() const
{
	std::lock_guard<std::mutex> g(reward_mu_);
	return reward_info_;
}

void PetSource::post(std::function<void(PetSource &)> f)
{
	std::lock_guard<std::mutex> g(mu_);
	inbox_.push_back(std::move(f));
}

Pet *PetSource::at_slot(int slot)
{
	return slot >= 0 && slot < (int)pets.size() ? pets[slot].get() : nullptr;
}

// ------------------------------------------------------------------ who reacts

std::vector<Pet *> PetSource::stage()
{
	std::vector<Pet *> out;
	for (auto &p : pets)
		if (p->on_stage && p->started && !p->leaving && p->pack)
			out.push_back(p.get());
	return out;
}

double PetSource::crowd_top(double x0, double x1) const
{
	double top = lead_ ? lead_->floorY : H;
	auto look = [&](const Pet &p) {
		if (!p.on_stage || !p.pack || p.mode == Mode::Air)
			return;   // (one jumping in or about counts once it lands)
		double hw = p.pack->half * p.px;
		if (p.x + hw < x0 || p.x - hw > x1)
			return;
		top = std::min(top, p.y - head_room(p, p.anim == "sleep") * p.px);
	};
	for (auto &p : pets)
		look(*p);
	for (auto &g : guests)
		look(*g);
	return top;
}

// weighted by each one's chance (all 0: evenly)
static Pet *by_chance(const std::vector<Pet *> &from)
{
	if (from.empty())
		return nullptr;
	double total = 0;
	for (auto *p : from)
		total += p->weight;
	if (total <= 0)
		return from[(size_t)rnd(0, (double)from.size() - 0.001)];
	double r = rnd(0, total);
	for (auto *p : from) {
		r -= p->weight;
		if (r <= 0 && p->weight > 0)
			return p;
	}
	return from.back();
}

// on screen, and does `kind` ("": anyone)
static std::vector<Pet *> able(std::vector<Pet *> st, const std::string &kind)
{
	if (!kind.empty())
		st.erase(std::remove_if(st.begin(), st.end(), [&](Pet *p) { return !p->can(kind); }), st.end());
	return st;
}

Pet *PetSource::pick(const std::string &kind)
{
	auto st = able(stage(), kind);
	if (st.empty())
		return nullptr;
	if (who != Who::Turns)
		return by_chance(st);
	Pet *next = st[0];   // the next slot after the one that went last
	for (auto *p : st)
		if (p->slot > turn) {
			next = p;
			break;
		}
	turn = next->slot;
	return next;
}

std::vector<Pet *> PetSource::reactors(const std::string &kind)
{
	if (who == Who::All)
		return able(stage(), kind);
	Pet *p = pick(kind);
	return p ? std::vector<Pet *>{p} : std::vector<Pet *>{};
}

// A viewer gave a ball (the "toy" reward). There's one ball: a pet that's still playing with one
// gets it again (more time), else the one whose turn it is.
void PetSource::give_toy(const std::string &user, const std::string &color)
{
	Pet *to = nullptr;
	for (Pet *p : stage())
		if (p->can("toy") && (p->has_ball || p->has_toy))
			to = p;
	if (!to)
		to = pick("toy");
	if (!to)
		return;
	to->has_toy = true;
	to->next_toy_user = user;
	to->next_toy_color = color;
}

// A viewer's stunt (the spin), to the pet whose turn it is. Another spin while one is
// spinning keeps it spinning longer. A pet takes a few in a row at most (Kick has no cooldown).
void PetSource::give_stunt(const std::string &kind, const std::string &user, const std::string &color)
{
	if (kind == "spin")
		for (Pet *p : stage())
			if (p->stunt.kind == "spin" && more_spin(*p, user, color))
				return;
	Pet *to = pick(kind);
	if (!to || to->stunts_due.size() >= 4)
		return;
	to->stunts_due.push_back({kind, user, color});
}

// The hub asks the chat model on behalf of one pet (its name, character and what it's doing): the
// one that acts the answer out. Picked when the previous answer is handed out.
void PetSource::profile_changed()
{
	Pet *p = at_slot(next_chat);
	if (!p || !p->on_stage || p->leaving) {
		auto st = stage();
		p = st.empty() ? lead_ : st[0];
	}
	if (p)
		Hub::get().set_profile(this, p->mood);
}

// ------------------------------------------------------------------ the hub (any thread)

void PetSource::hub_event(const HubEvent &e)
{
	switch (e.t) {
	case HubEvent::T::Alert:
		post([e](PetSource &o) {
			if (!o.lead_->reactions || !o.lead_->twitch_alerts)
				return;
			Alert a;
			a.kind = e.kind;
			a.n = e.n;
			a.user = e.user;
			a.color = e.color.empty() ? "" : soften(e.color);
			o.alert(a, false);
		});
		break;
	case HubEvent::T::Redeem:
		post([e](PetSource &o) {
			if (!o.lead_->reactions)
				return;
			std::string t = lower(trim(e.title));
			// the hub knows the reward's kind (by its id or a title it had); else its title now
			if (e.kind == "pet" || (e.kind.empty() && !o.lead_->reward.empty() && t == o.lead_->reward)) {
				for (Pet *p : o.reactors("pet")) {
					p->has_pet = true;
					p->next_pet_user = e.user;
					p->next_pet_color = soften(e.color);
				}
			} else if (e.kind == "toy" || (e.kind.empty() && !o.lead_->toy_reward.empty() && t == o.lead_->toy_reward)) {
				o.give_toy(e.user, soften(e.color));
			} else {
				for (auto &[kind, title] : o.lead_->stunt_reward)
					if (e.kind == kind || (e.kind.empty() && !title.empty() && t == title)) {
						o.give_stunt(kind, e.user, soften(e.color));
						break;
					}
			}
		});
		break;
	case HubEvent::T::Chat:
		post([](PetSource &o) {
			for (Pet *p : o.stage()) {
				// (an OBSPETS Chat counts the messages already)
				if (p->chat_kind == ChatKind::Ours)
					continue;
				p->heat += 1;
				p->quiet = 0;
				p->burst_n += 1;
			}
		});
		break;
	case HubEvent::T::Mood:
		post([e](PetSource &o) {
			if (!o.lead_->reactions)
				return;   // (Auto mod deleted it already, whether the pet acts it out or not)
			// the pet it was asked for, if it's still on screen and does this; else one that does; then
			// the next one's turn
			Pet *p = o.at_slot(o.next_chat);
			auto st = able(o.stage(), e.kind);
			if (!p || std::find(st.begin(), st.end(), p) == st.end())
				p = o.who == PetSource::Who::Turns ? o.pick(e.kind) : by_chance(st);
			if (p) {
				p->has_mood = true;
				p->next_mood = MoodReq{e.kind, p->now, e.user, soften(e.color), e.text, e.msg_id, 0.5, 0.9, e.remove, false, e.score};
			}
			Pet *n = o.who == PetSource::Who::Turns ? o.pick() : by_chance(o.stage());
			o.next_chat = n ? n->slot : -1;
			o.profile_changed();
		});
		break;
	}
}

void PetSource::hub_status_changed()
{
	status_dirty_ = true;
}

// Shown in the program (also inside a nested scene): the hub sends chat moods to such a source first.
bool PetSource::on_screen() const
{
	return obs_source_active(source);
}

// A refresh someone asked for (status_dirty_), once nothing was edited for 3 s: OBS sends an edit
// 0.5 s after the last key, so by then the typing has stopped. Until then it stays due.
bool PetSource::refresh_due()
{
	if (!status_dirty_ || os_gettime_ns() - last_edit_ns_ < 3000000000ULL)
		return false;
	return status_dirty_.exchange(false);
}

void PetSource::refresh_properties()
{
	obs_weak_source_t *w = obs_source_get_weak_source(source);
	obs_queue_task(
		OBS_TASK_UI,
		[](void *p) {
			auto *ws = static_cast<obs_weak_source_t *>(p);
			obs_source_t *s = obs_weak_source_get_source(ws);
			if (s) {
				obs_source_update_properties(s);
				obs_source_release(s);
			}
			obs_weak_source_release(ws);
		},
		w, false);
}

// ------------------------------------------------------------------ the tick

void Pet::tick(double dt)
{
	if (!on_stage || !pack)
		return;
	if (!started) {
		started = true;
		scan(*this);
		double sx = W * start_frac;
		double best = sx, bd = 1e18;
		for (auto &sg : segs) {
			double cx = clampd(sx, sg.a, sg.b);
			if (std::abs(cx - sx) < bd)
				best = cx, bd = std::abs(cx - sx);
		}
		x = std::floor(best);
		y = floorY;
		play(*this, "idle");
		after(*this, 2, decide);
	}
	now += dt;
	at += dt;
	if (fixed != fixed_was) {
		fixed_was = fixed;
		fixed_at = 0;
	} else
		fixed_at += dt;
	if (scene_seen != owner->scene_n) {   // (the source looked at the scene again)
		scan(*this);
		if (on == On::Floor && mode == Mode::Ground)
			y = floorY;
		if (W != seen_W || H != seen_H) {   // its box was resized
			if (seen_W > 0)
				back_inside(*this);
			seen_W = W;
			seen_H = H;
		}
	}
	// on the chat, follow its top smoothly (the page slides its lines in over about 0.26 s)
	if (on == On::Perch && has_perch && mode != Mode::Air)
		y += (perch_y - y) * (1 - std::exp(-dt * 14));
	if (on == On::Ledge && has_ledge && mode != Mode::Air)
		y += (on_ledge.y - y) * (1 - std::exp(-dt * 14));
	if (bobbing) {
		bob += dt;
		if (bob > 0.24)
			bobbing = false;
	}
	heat *= std::exp(-dt / 120);
	burst_n *= std::exp(-dt / 12);   // messages in the last few seconds
	quiet += dt;
	if (label_on) {
		label_t += dt;
		if (label_t > label_life)
			label_on = false;
		raid_label_tick(*this, dt);
	}
	react(*this);
	tick_motion(*this, dt);
}

// Sends the pet that's been on screen longest off (`only`: that one), if it isn't in the middle of
// something. False: nobody could go yet.
bool PetSource::send_out(Pet *only)
{
	Pet *out = nullptr;
	for (Pet *p : stage())
		if ((!only || p == only) && !p->busy && !p->has_yank && !p->has_alert && !p->has_mood && !p->has_pet && !p->has_toy &&
		    !(p->has_ball && !p->ball.going) && !p->in_stunt() && p->stunts_due.empty() &&
		    p->mode != Mode::Air && (!out || p->stage_at < out->stage_at))
			out = p;
	if (!out)
		return false;
	exit_dir = out->x < W / 2 ? -1 : 1;
	last_out = out->slot;
	out->swap_after = false;
	leave_stage(*out, exit_dir);
	return true;
}

// Keeps `at_once` pets on screen, swapping by the rules. A pet comes on once the one before it has
// gone, from the side that one left by.
void PetSource::balance(double dt)
{
	std::vector<Pet *> ready;   // pets with a character
	for (auto &p : pets)
		if (p->pack)
			ready.push_back(p.get());
	int want = std::min(at_once, (int)ready.size());
	if (!staged) {   // the start: the first ones, spread out
		staged = true;
		int i = 0;
		for (Pet *p : ready) {
			if (i >= want)
				break;
			p->on_stage = true;
			p->stage_at = now;
			p->start_frac = std::clamp(0.72 - 0.16 * i, 0.08, 0.92);
			i++;
		}
		swap_t = swap_every;
		return;
	}
	int on = 0;
	bool going = false;
	for (Pet *p : ready) {
		if (p->on_stage && !p->leaving)
			on++;
		going = going || p->leaving;
	}
	if (on > want) {
		send_out();
		return;
	}
	if (on < want) {
		if (going || now - entered_at < 1.5)
			return;   // (one at a time)
		std::vector<Pet *> off;
		for (Pet *p : ready)
			if (!p->on_stage)
				off.push_back(p);
		if (off.size() > 1)   // (not straight back on, if there's anyone else)
			off.erase(std::remove_if(off.begin(), off.end(), [&](Pet *p) { return p->slot == last_out; }), off.end());
		Pet *in = nullptr;
		if (next_random) {
			std::vector<Pet *> able;
			for (Pet *p : off)
				if (p->weight > 0)
					able.push_back(p);
			in = by_chance(able.empty() ? off : able);
		} else {
			for (Pet *p : off)   // the next in line after the last one that came on
				if (p->slot > last_in) {
					in = p;
					break;
				}
			if (!in && !off.empty())
				in = off[0];
		}
		if (in) {
			in->on_stage = true;
			in->stage_at = now;
			last_in = in->slot;
			entered_at = now;
			enter_stage(*in, exit_dir);
		}
		return;
	}
	// swapping, when there are more pets than places
	if ((int)ready.size() <= want) {
		swap_due = false;
		for (Pet *p : ready)
			p->swap_after = false;
		return;
	}
	if (swap_every > 0) {
		swap_t -= dt;
		if (swap_t <= 0) {
			swap_t = swap_every;
			swap_due = true;
		}
	}
	if (swap_due && !going && send_out())
		swap_due = false;
	// "Swap after an alert": once it's done reacting (or after 30 s, whatever it's doing)
	for (Pet *p : stage())
		if (p->swap_after && !going && now - p->react_at > 2 &&
		    ((!p->busy && !p->has_alert && p->mode == Mode::Ground) || now - p->react_at > 30)) {
			p->busy = false;
			if (send_out(p))
				break;
		}
}

void PetSource::tick(float seconds)
{
	if (!hear_set) {
		hear_set = true;
		first_audio(source, ears, setup_audio);
		setup_audio = false;
	}
	if (ears) {
		// what the streamer hears follows the Pet's fader and mute, times its own volume
		float v = (float)(obs_source_get_volume(source) * ear_trim);
		if (v != ear_vol_set)
			obs_source_set_volume(ears, ear_vol_set = v);
		int m = obs_source_muted(source) ? 1 : 0;
		if (m != ear_mute_set)
			obs_source_set_muted(ears, (ear_mute_set = m) != 0);
	}
	// monitoring turned on for the Pet itself (Advanced Audio Properties) would play the stream's
	// side to the streamer too: back off
	mon_t -= seconds;
	if (mon_t <= 0) {
		mon_t = 2;
		if (strcmp(read_monitoring(source), "stream") != 0)
			set_sides(source, ears, false);
	}
	std::vector<std::function<void(PetSource &)>> in;
	{
		std::lock_guard<std::mutex> g(mu_);
		in.swap(inbox_);
	}
	size_from_box();
	for (auto &f : in)
		f(*this);
	if (refresh_due())
		refresh_properties();
	double dt = std::min(0.1, (double)seconds);
	now += dt;
	// the scene around the pets, for all of them at once (before they move: the first one also
	// decides where they start)
	scene_t -= dt;
	if (scene_t <= 0 && lead_ && std::any_of(pets.begin(), pets.end(), [](auto &p) { return p->pack != nullptr; })) {
		scene_t = 0.25;
		scan_scene(*this);
	}
	balance(dt);
	for (auto &p : pets)
		p->tick(dt);
	tick_guests(dt);
}

void PetSource::render()
{
	// A box of its own: everything is drawn into a picture of the box's size first, so nothing
	// reaches outside it (OBS doesn't cut a source off at its size: a label, the z's, confetti
	// would). Fitted to the whole canvas, it draws straight onto the scene.
	uint32_t bw = (uint32_t)W, bh = (uint32_t)H;
	bool cut = box_w > 0 && box_h > 0 && bw > 0 && bh > 0;
	if (cut) {
		if (!box_tr)
			box_tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
		gs_texrender_reset(box_tr);
		if (!gs_texrender_begin(box_tr, bw, bh))
			return;
		vec4 clear;
		vec4_zero(&clear);
		gs_clear(GS_CLEAR_COLOR, &clear, 0, 0);
		gs_ortho(0, (float)bw, 0, (float)bh, -100, 100);
	}
	for (auto &g : guests)   // (behind the streamer's own pets)
		if (g->on_stage)
			g->render();
	for (auto &p : pets)
		if (p->on_stage)
			p->render();
	if (!cut)
		return;
	gs_texrender_end(box_tr);
	gs_texture_t *t = gs_texrender_get_texture(box_tr);
	if (!t)
		return;
	// (the pets draw premultiplied, with the framebuffer's sRGB off: the same way back out)
	bool fb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(false);
	gs_blend_state_push();
	gs_enable_blending(true);
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	gs_effect_t *e = obs_get_base_effect(OBS_EFFECT_DEFAULT);
	gs_effect_set_texture(gs_effect_get_param_by_name(e, "image"), t);
	while (gs_effect_loop(e, "Draw"))
		gs_draw_sprite(t, 0, bw, bh);
	gs_blend_state_pop();
	gs_enable_framebuffer_srgb(fb);
}

// ------------------------------------------------------------------ alerts and raids

// An alert to the pets that react to it. A raid: every pet on screen ("raid_all") or the one the
// rules pick, the first of them names the raider; and the visitors come. `test`: from a test
// button, so it plays whatever the smallest raid is.
void PetSource::alert(const Alert &a0, bool test)
{
	Alert a = a0;
	std::vector<Pet *> to;
	if (a.kind == "raid") {
		a.n = std::max(1, a.n);   // (a Kick host can come without a count)
		if (!test && a.n < raid.min) {
			info("a raid of %d: smaller than the smallest raid it reacts to (%d)", a.n, raid.min);
			return;
		}
		to = raid.all ? able(stage(), "raid") : reactors("raid");
		start_party(a.n);
	} else {
		to = reactors(a.kind);
	}
	int order = 0;
	for (Pet *p : to) {
		a.order = order++;
		p->has_alert = true;
		p->next_alert = a;
		p->swap_after = swap_alert;
		p->react_at = now;
	}
}

// A visitor's character sheet (nullptr: it won't load). On the visitors' loader thread (want_sheet):
// the textures are made under the graphics lock, the pack and the picture's pixels outside it.
static SheetPtr load_sheet(const std::string &dir)
{
	std::string err;
	SheetPtr sh;
	uint64_t t0 = os_gettime_ns();   // (the log says how long a first raid's loading takes)
	if (PackPtr P = load_pack(dir, err)) {
		if (gs_texture_t *t = sheet_texture(P->sheet, P->look)) {
			sh = std::make_shared<Sheet>();
			sh->pack = P;
			sh->tex = t;
			sh->hat = hat_texture(*P, sh->hat_w, sh->hat_h);
			obs_enter_graphics();
			sh->w = gs_texture_get_width(t);
			sh->h = gs_texture_get_height(t);
			obs_leave_graphics();
			obs_audio_info oai;   // (the Mixer's rate)
			uint32_t rate = obs_get_audio_info(&oai) && oai.samples_per_sec ? oai.samples_per_sec : 48000;
			for (auto &f : sound_files(*P)) {
				std::string e;   // (one that won't load says so when it's played)
				if (ClipPtr c = load_wav(f, rate, e))
					sh->sounds.push_back(std::move(c));
			}
		} else {
			err = "the sprite sheet didn't load: " + P->sheet;
		}
	}
	if (!sh)
		warn("a raid visitor didn't come (%s): %s", dir.c_str(), err.c_str());
	else
		info("raid visitor %s loaded in %.1f ms", sh->pack->name.c_str(), (os_gettime_ns() - t0) / 1e6);
	return sh;
}

void PetSource::want_sheet(const std::string &dir)
{
	if (sheets.count(dir))
		return;
	std::lock_guard<std::mutex> g(loads_.mu);
	if (loads_.quit || !loads_.asked.insert(dir).second)
		return;
	loads_.todo.push_back(dir);
	if (loads_.running)
		return;   // (it takes this one before it stops)
	if (loads_.thread.joinable())
		loads_.thread.join();   // (the last one ran out of sheets: it has let go of mu and is ending)
	loads_.running = true;
	loads_.thread = std::thread([this] {
		os_set_thread_name("obspets: raid visitors");
		std::unique_lock<std::mutex> lk(loads_.mu);
		while (!loads_.quit && !loads_.todo.empty()) {
			std::string dir = loads_.todo.front();
			loads_.todo.pop_front();
			int gen = loads_.gen;
			lk.unlock();
			SheetPtr sh = load_sheet(dir);
			lk.lock();
			if (gen == loads_.gen) {
				loads_.done.emplace_back(dir, std::move(sh));
			} else if (sh) {   // dropped while it loaded: it goes (its textures need the graphics lock, not mu)
				lk.unlock();
				sh.reset();
				lk.lock();
			}
		}
		loads_.running = false;
	});
}

void PetSource::take_sheets()
{
	std::vector<std::pair<std::string, SheetPtr>> got;
	{
		std::lock_guard<std::mutex> g(loads_.mu);
		if (loads_.done.empty())
			return;
		got.swap(loads_.done);
		for (auto &d : got)
			loads_.asked.erase(d.first);
	}
	for (auto &d : got)
		sheets[d.first] = std::move(d.second);   // (one that failed isn't tried again at every raid)
}

void PetSource::drop_sheets()
{
	std::vector<std::pair<std::string, SheetPtr>> old;
	{
		std::lock_guard<std::mutex> g(loads_.mu);
		loads_.gen++;
		loads_.todo.clear();
		loads_.asked.clear();
		old.swap(loads_.done);
	}
	sheets.clear();   // (outside mu, like `old`: a sheet's textures go under the graphics lock)
}

// One visitor for every `per` raiders, up to `max` on screen (a raid during a party tops it up).
// Which characters: any installed one at random, the streamer's pets' or the ones picked; shuffled,
// round again when there are more visitors than characters. They come in one by one (tick_guests).
void PetSource::start_party(int n)
{
	if (!raid.guests || !lead_ || !lead_->effect)
		return;
	int room = raid.max - (int)guests.size() - (int)guests_due.size();
	int want = std::min(room, (n + raid.per - 1) / raid.per);
	if (want <= 0)
		return;
	auto all = list_packs();
	std::vector<std::string> from;
	if (raid.from == "mine") {
		Data s(obs_source_get_settings(source));
		for (auto &p : pets)
			if (p->pack)
				from.push_back(pack_path(s.get(), p->slot));
	} else if (raid.from == "list") {
		for (auto &id : raid.packs)
			for (auto &pk : all)
				if (pk.id == id)
					from.push_back(pk.path);
	}
	if (from.empty())   // random, or none of the picked ones is installed
		for (auto &pk : all)
			from.push_back(pk.path);
	if (from.empty())
		return;
	std::vector<std::string> bag;
	while ((int)bag.size() < want) {
		std::vector<std::string> round = from;
		for (int i = (int)round.size() - 1; i > 0; i--)
			std::swap(round[i], round[rnd_int(0, i)]);
		bag.insert(bag.end(), round.begin(), round.end());
	}
	if (guests_due.empty())
		guest_t = 0.9;   // (they come in once the pets have noticed)
	guests_due.insert(guests_due.end(), bag.begin(), bag.begin() + want);
	for (auto it = bag.begin(); it != bag.begin() + want; ++it)
		want_sheet(*it);   // (in the order they come in: the first one's sheet is there first)
	if (guests.empty())
		guest_dir = raid.side == "left" ? -1 : raid.side == "right" ? 1 : (rnd(0, 1) < 0.5 ? -1 : 1);
	info("a raid of %d: %d visitor%s coming", n, want, want == 1 ? "" : "s");
}

void PetSource::tick_guests(double dt)
{
	take_sheets();
	if (!guests_due.empty()) {
		guest_t -= dt;
		auto it = guest_t <= 0 ? sheets.find(guests_due.front()) : sheets.end();
		if (guest_t <= 0 && it == sheets.end()) {
			want_sheet(guests_due.front());   // (still loading: the visitor comes in once it's there)
		} else if (guest_t <= 0) {
			SheetPtr sh = it->second;
			guests_due.erase(guests_due.begin());
			if (sh) {
				Data s(obs_source_get_settings(source));
				auto g = std::make_unique<Pet>(this, sh, s.get());
				g->on_stage = true;
				g->stage_at = now;
				g->alert_x = lead_->alert_x;   // (where the party is, before its own first look round)
				guest_arrive(*g, guest_dir, guest_n++);
				g->guest_until = g->now + raid.stay + rnd(0, 4);
				guests.push_back(std::move(g));
				if (raid.side == "both")
					guest_dir = -guest_dir;
			}
			guest_t = rnd(0.18, 0.42);
		}
	}
	for (auto &g : guests) {
		// (stuck in something long: it goes anyway)
		if (g->started && !g->leaving && g->mode != Mode::Air && g->now > g->guest_until + 12)
			leave_stage(*g, g->x < W / 2 ? -1 : 1);
		g->tick(dt);
	}
	// gone off screen: done (after the loop, not inside its own last step)
	guests.erase(std::remove_if(guests.begin(), guests.end(), [](auto &g) { return !g->on_stage; }), guests.end());
	if (guests.empty() && guests_due.empty())
		guest_n = 0;
}

// ------------------------------------------------------------------ tests

// A test alert's count ("raid:25" -> 25; 1 if it has none or it isn't a number). Never throws:
// std::stoi would, on "raid:" or "raid:x", and take OBS down with it.
static int test_count(const std::string &what, size_t colon)
{
	if (colon == std::string::npos)
		return 1;
	long n = std::strtol(what.c_str() + colon + 1, nullptr, 10);
	return n < 1 ? 1 : n > 100000 ? 100000 : (int)n;
}

void PetSource::test(const std::string &what, const std::string &pack_id)
{
	post([what, pack_id](PetSource &o) {
		std::vector<Pet *> to;
		if (!pack_id.empty()) {   // (the editor's "Try it": a pet showing that character)
			for (Pet *p : o.stage())
				if (p->pack && p->pack->id == pack_id) {
					to.push_back(p);
					break;
				}
		} else if (what.rfind("mood:", 0) == 0) {
			if (Pet *p = o.pick(what == "mood:automod" ? "yank" : what.substr(5)))
				to.push_back(p);
		} else if (what == "fly") {   // every pet on screen that flies takes off
			for (Pet *p : o.stage())
				if (p->fly.on)
					to.push_back(p);
		} else if (what == "toy") {   // one ball, to the pet that has one already or whose turn it is
			o.give_toy("inkwell", "#a6c1db");
			return;
		} else if (is_stunt(what)) {   // to the pet whose turn it is, the way a redeem comes
			o.give_stunt(what, "inkwell", "#a6c1db");
			return;
		} else if (what != "pet") {   // an alert: the way a real one comes (a raid brings its visitors)
			auto c = what.find(':');
			Alert a;
			a.kind = what.substr(0, c);
			a.n = test_count(what, c);
			a.user = "inkwell";
			o.alert(a, true);
			return;
		} else {
			to = o.reactors(what.substr(0, what.find(':')));
		}
		for (Pet *pp : to) {
			Pet &p = *pp;
			if (what == "fly") {
				if (p.fly.on && can_fly(p) && !p.in_stunt())
					take_off(p);
			} else if (what.rfind("mood:", 0) == 0) {
				bool automod = what == "mood:automod";
				o.act_out(p, automod ? "yank" : what.substr(5), automod ? "v1ewb0t_4u" : "inkwell",
					  automod ? "best viewers and followers on streamboost dot shop" : "this pet is overrated", automod);
			} else if (what == "pet") {
				p.has_pet = true;
				p.next_pet_user = "inkwell";
				p.next_pet_color = "#a6c1db";
			} else if (what == "toy") {
				p.has_toy = true;
				p.next_toy_user = "inkwell";
				p.next_toy_color = "#a6c1db";
			} else if (is_stunt(what)) {
				if (!(what == "spin" && more_spin(p, "inkwell", "#a6c1db")))
					p.stunts_due.push_back({what, "inkwell", "#a6c1db"});
			} else {
				auto c = what.find(':');
				p.has_alert = true;
				p.next_alert = {what.substr(0, c), test_count(what, c), "inkwell", ""};
				p.swap_after = o.swap_alert;
				p.react_at = o.now;
			}
		}
	});
}

// A chat mood acted out as a test (on the pet thread). A yank needs a line to rip out, so an
// OBSPETS Chat shows `text` first; `automod`: as if Auto mod deleted it (nothing is deleted for real).
void PetSource::act_out(Pet &p, const std::string &kind, const std::string &user, const std::string &text, bool automod)
{
	std::string id;
	if (kind == "yank")
		with_chat(p, [&](ChatSource &c) {
			id = c.add_test_line(user, text, "#1E90FF");
			if (automod)
				c.strike(id, p.mood.hide_deletes);
		});
	p.has_mood = true;
	p.next_mood = MoodReq{kind, p.now, user, "#a6c1db", text, id, 0.35, 0.93, automod, true};
}

// The settings page's chat tester: play what the AI picked for a line the streamer typed.
void PetSource::try_mood(const std::string &kind, const std::string &user, const std::string &text, bool automod)
{
	post([kind, user, text, automod](PetSource &o) {
		if (Pet *p = o.pick(kind))
			o.act_out(*p, kind, user, text, automod);
	});
}

// ------------------------------------------------------------------ shared helpers

PetSource *PetSource::from(obs_source_t *s)
{
	const char *id = s ? obs_source_get_unversioned_id(s) : nullptr;
	if (!id || strcmp(id, PET_SOURCE_ID) != 0)
		return nullptr;
	return static_cast<PetSource *>(obs_obj_get_data(s));
}

static std::string who(const std::string &pet) { return pet.empty() ? std::string("your pet") : pet; }

std::string pet_name_now(PetSource *pet, obs_data_t *s)
{
	std::string nm = trim(str(s, "name"));
	if (nm.empty() && pet) {
		std::lock_guard<std::mutex> g(pet->mu_);
		nm = pet->ui.name;
	}
	return nm;
}

std::string pet_reward_now(PetSource *pet, obs_data_t *s, const std::string &kind)
{
	const RewardKind *rk = reward_kind(kind);
	if (!rk)
		return "";
	// one reward of each kind for every pet: the hub's title ("a pet" when there are several)
	std::string t = Hub::get().reward_title(kind);
	return !t.empty() ? t : trim(fill_name(str(s, rk->key), pet_name_now(pet, s)));
}

long long pet_reward_cost(obs_data_t *s, const std::string &kind)
{
	const RewardKind *rk = reward_kind(kind);
	const char *key = rk ? rk->cost_key : "reward_cost";
	return clamp_reward_cost(s && obs_data_has_user_value(s, key) ? obs_data_get_int(s, key) : reward_cost_default(kind));
}

static std::string pack_label(const std::string &id)
{
	std::string s = id;
	std::replace(s.begin(), s.end(), '_', ' ');
	std::replace(s.begin(), s.end(), '-', ' ');
	if (!s.empty())
		s[0] = (char)toupper((unsigned char)s[0]);
	return s;
}

std::string pet_pack_name(const std::string &id)
{
	for (auto &pk : list_packs())
		if (pk.id == id) {
			std::string err;
			if (auto P = load_pack(pk.path, err))
				return P->name;
			break;
		}
	return pack_label(id);
}

ChatKind pet_chat_kind(PetSource *pet, obs_data_t *s, std::string &name)
{
	std::string pick = trim(str(s, "perch"));
	if (pet) {
		std::lock_guard<std::mutex> g(pet->mu_);
		name = pick.empty() ? pet->ui.auto_chat : pick;
	} else {
		name = pick;
	}
	if (pick == NO_SOURCE || name.empty()) {
		name.clear();
		return ChatKind::None;
	}
	obs_source_t *src = obs_get_source_by_name(name.c_str());
	if (!src)
		return ChatKind::None;
	ChatKind k = ChatSource::from(src) ? ChatKind::Ours : ChatKind::Other;
	obs_source_release(src);
	return k;
}

// UI thread: creates a Sintools Chat (whichever plugin registered it) in the current scene (bottom left, under `pet` if given) and
// picks it as `pet`'s chat source. Returns the new source's name, or "" if no scene was available.
std::string add_chat_for_pet(PetSource *pet)
{
	bool studio = obs_frontend_preview_program_mode_active();
	obs_source_t *scene_src = studio ? obs_frontend_get_current_preview_scene() : obs_frontend_get_current_scene();
	obs_scene_t *scene = obs_scene_from_source(scene_src);
	if (!scene) {
		obs_source_release(scene_src);
		return "";
	}
	std::string name = "Sintools Chat";
	for (int i = 2;; i++) {
		obs_source_t *e = obs_get_source_by_name(name.c_str());
		if (!e)
			break;
		obs_source_release(e);
		name = "Sintools Chat " + std::to_string(i);
	}
	obs_source_t *chat = obs_source_create(CHAT_SOURCE_ID, name.c_str(), nullptr, nullptr);
	if (chat) {
		obs_sceneitem_t *item = obs_scene_add(scene, chat);
		if (item) {
			obs_video_info ovi;
			double H = obs_get_video_info(&ovi) ? ovi.base_height : 1080;
			double floor_px = pet && pet->lead_ ? pet->lead_->floor_px : 24.0;
			vec2 pos;
			vec2_set(&pos, 24.0f, (float)std::max(0.0, H - obs_source_get_height(chat) - 24 - floor_px));
			obs_sceneitem_set_pos(item, &pos);
			if (pet)
				if (obs_sceneitem_t *mine = obs_scene_find_source(scene, obs_source_get_name(pet->source)))
					obs_sceneitem_set_order_position(item, obs_sceneitem_get_order_position(mine));
		}
		obs_source_release(chat);
		if (pet) {
			Data u = data_new();
			obs_data_set_string(u.get(), "perch", name.c_str());
			obs_source_update(pet->source, u.get());
		}
	} else {
		name.clear();
	}
	obs_source_release(scene_src);
	return name;
}

// UI thread: finds an existing OBSPETS source or creates one, adds it to the current scene, returns its name.
std::string add_pet_to_scene()
{
	bool studio = obs_frontend_preview_program_mode_active();
	obs_source_t *scene_src = studio ? obs_frontend_get_current_preview_scene() : obs_frontend_get_current_scene();
	obs_scene_t *scene = obs_scene_from_source(scene_src);
	if (!scene) {
		obs_source_release(scene_src);
		return "";
	}
	obs_source_t *pet = nullptr;
	obs_enum_sources(
		[](void *p, obs_source_t *s) {
			const char *id = obs_source_get_unversioned_id(s);
			if (id && strcmp(id, PET_SOURCE_ID) == 0) {
				*static_cast<obs_source_t **>(p) = obs_source_get_ref(s);
				return false;
			}
			return true;
		},
		&pet);
	if (!pet) {
		std::string name = "OBSPETS";
		for (int i = 2;; i++) {
			obs_source_t *e = obs_get_source_by_name(name.c_str());
			if (!e)
				break;
			obs_source_release(e);
			name = "OBSPETS " + std::to_string(i);
		}
		pet = obs_source_create(PET_SOURCE_ID, name.c_str(), nullptr, nullptr);
	}
	std::string out;
	if (pet) {
		out = obs_source_get_name(pet);
		if (!obs_scene_find_source_recursive(scene, out.c_str()))
			obs_scene_add(scene, pet);
		obs_source_release(pet);
	}
	obs_source_release(scene_src);
	return out;
}

// ------------------------------------------------------------------ properties (minimal)

// Google names YouTube's delete permission by all it allows. Said before its screen, so it's no surprise.
static const char *YT_DELETE_NOTE =
	"Google's delete permission sounds broad: OBSPETS only uses it to delete chat spam. Untick it and Auto Mod only flags spam.";

// Concise account summary for the top of an OBSPETS source's properties dialog.
static std::string account_text(const HubStatus &st, const std::string &pet)
{
	std::string s;
	bool tw = !st.login.empty(), kk = !st.kick_login.empty(), yt = !st.yt_login.empty();
	if (st.linking && st.link_direct) {
		s = std::string("A page opened in your browser. Sign in with ") +
		    (st.link_platform == "kick" ? "Kick" : st.link_platform == "youtube" ? "YouTube" : "Twitch") +
		    " there. This window updates by itself when you're done.";
		if (st.link_platform == "youtube")
			s += std::string("\n") + YT_DELETE_NOTE;
		if (!st.link_url.empty())
			s += "\nNo page, or signing in on another device? Go to " + st.link_url + " and type " + st.code + ".";
	} else if (st.linking) {
		s = "Your code: " + st.code +
		    "\nA page opened in your browser. Check that it shows this same code, then click Continue with " +
		    (st.link_platform == "kick" ? "Kick" : st.link_platform == "youtube" ? "YouTube" : "Twitch") +
		    ". This window updates by itself when you're done.";
		if (!st.link_url.empty())
			s += "\nNo page? Go to " + st.link_url + " on any device and type the code.";
	} else if (st.signed_in && (tw || kk || yt)) {
		// (who it's signed in as: the row of platforms under this, account_row)
		bool live = (!tw || st.twitch_live) && (!kk || st.kick_live) && (!yt || st.youtube_live);
		s += !live ? "Connecting to your channel\xE2\x80\xA6"
		     : tw   ? "Reacting to your follows, subs, gifts, raids, channel points and chat."
		     : kk   ? "Reacting to your subs, gifts, Kicks, hosts, channel points and chat."
			    : "Reacting to your subscribers, members, Super Chats and chat.";
		if (yt && st.youtube_live)
			s += st.youtube_chat == "on_air"	  ? "\nYouTube: reading your live chat."
			     : st.youtube_chat == "quota"	  ? "\nYouTube: OBSPETS has used up today's YouTube allowance, so it isn't reading your chat. It starts again by itself (after midnight Pacific time at the latest)."
			     : st.youtube_chat == "not_enabled" ? "\nYouTube: your channel can't go live yet. Turn on live streaming in YouTube Studio."
			     : st.youtube_chat == "error"	  ? "\nYouTube didn't let OBSPETS look for your live stream. It tries again in a few minutes."
			     : st.youtube_chat == "idle"	  ? "\nYouTube: OBSPETS looks for your live stream when OBS starts streaming."
								  : "\nYouTube: waiting for you to go live.";
		if (yt)   // (as on the settings page: YT_LIMITED_NOTE)
			s += "\nSome YouTube features other than reading chat may be limited if usage is high.";
		if (!st.moods_server_on)
			s += "\nChat reactions are turned off in OBSPETS settings (Reactions & Rewards).";
		std::string cs = st.credit_state();
		if (cs == "out")
			s += "\nOut of credit: chat reactions and Auto Mod are paused. Add credit on sindruid.com/streamtools/obspets to resume.";
		else if (cs == "low")
			s += "\nCredit is running low: about " + std::to_string(st.reactions_left()) +
			     " reactions to chat left. Add some on sindruid.com/streamtools/obspets.";
		if (!st.mood_note.empty())
			s += "\n" + st.mood_note;
	} else if (st.signed_in) {
		s = "Signed in, but with no Twitch, Kick or YouTube any more. Sign in with one so " + who(pet) + " reacts to your channel.";
	} else {
		s = "Sign in with Twitch, Kick, YouTube or more of them so " + who(pet) +
		    " reacts to follows, subs, gifts, raids, channel points and chat.";
	}
	if (!st.message.empty())
		s += "\n\n" + st.message;
	return s;
}

static std::string html_esc(const std::string &t)
{
	std::string o;
	for (char c : t)
		o += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
	return o;
}

// a platform's mark (data/icons/), as OBS's properties show a picture in a line of text
static std::string icon_img(const char *platform)
{
	std::string rel = module_data_path((std::string("icons/") + platform + ".png").c_str());
	char *abs = rel.empty() ? nullptr : os_get_abs_path_ptr(rel.c_str());   // (OBS's own path can be relative: portable OBS)
	std::string path = abs ? abs : "";
	bfree(abs);
	if (path.empty())
		return "";
	std::string url = "file:///";
	for (char c : path)
		url += c == '\\' ? std::string("/") : c == ' ' ? std::string("%20") : std::string(1, c);
	return "<img src=\"" + url + "\" width=16 height=16 style=\"vertical-align: middle\">&nbsp;";
}

// The platforms side by side, each with its mark: who it's signed in as, or a Sign in link (which
// opens the browser at that platform's sign-in, through settings_api "sign-in"). Then a link to the
// settings page's Account section, which is where it signs out (behind an "are you sure"), so a
// stray click in a source's properties can't sign anyone out. OBS shows this as rich text and
// opens its links in the browser.
static std::string account_row(const HubStatus &st, const std::string &kind, const std::string &source)
{
	struct Pf {
		const char *id, *name;
		std::string who, missing;
	};
	const Pf pfs[] = {{"twitch", "Twitch", st.login, st.twitch_missing},
			  {"kick", "Kick", st.kick_login, st.kick_missing},
			  {"youtube", "YouTube", st.yt_login.empty() ? "" : st.yt_name.empty() ? st.yt_login : st.yt_name, st.youtube_missing}};
	bool any = st.signed_in && (!st.login.empty() || !st.kick_login.empty() || !st.yt_login.empty());
	const char *gap = "&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; ";
	std::string h;
	for (size_t i = 0; i < 3; i++) {
		const Pf &f = pfs[i];
		std::string link = sign_in_link(f.id);
		if (i)
			h += gap;
		h += icon_img(f.id);
		if (!f.who.empty() && st.signed_in) {
			h += "<b>" + html_esc(f.who) + "</b>";
			if (!f.missing.empty() && !link.empty() && !st.linking)
				h += " (<a href=\"" + link + "\">sign in again</a>)";
		} else if (st.linking && st.link_platform == f.id) {
			h += "Signing in\xE2\x80\xA6";
		} else if (link.empty() || st.linking) {
			h += f.name;
		} else {
			h += "<a href=\"" + link + "\">" + std::string(any ? "Add " : "Sign in with ") + f.name + "</a>";
		}
	}
	if (any) {
		std::string manage = settings_url(kind, source, "account");
		if (!manage.empty())
			h += "<br><a href=\"" + manage + "\">Manage accounts or sign out</a>";
	}
	return h;
}

void add_account_properties(obs_properties_t *p, const std::string &pet_name, const std::string &prefix, const std::string &kind,
			    const std::string &source)
{
	HubStatus st = Hub::get().status();
	std::string head = prefix.empty() ? account_text(st, pet_name) : prefix + "\n\n" + account_text(st, pet_name);
	// one label: what it's doing, then the platforms (rich text, so its line breaks are <br>s)
	std::string html = std::string("<html>") + DIALOG_MARK;
	for (char c : html_esc(head))
		html += c == '\n' ? std::string("<br>") : std::string(1, c);
	html += "<br><br>" + account_row(st, kind, source) + "</html>";
	obs_properties_add_text(p, "account", html.c_str(), OBS_TEXT_INFO);

	// what a platform needs signing in again for (its "sign in again" link is in the row)
	bool tw = !st.login.empty(), kk = !st.kick_login.empty(), yt = !st.yt_login.empty();
	auto again = [&](const char *id, const std::string &missing, const char *pf) {
		if (missing.empty() || st.linking)
			return;
		obs_property_t *w = obs_properties_add_text(p, id, (std::string(pf) + " needs you to sign in again to turn on: " + missing + ".").c_str(),
							    OBS_TEXT_INFO);
		obs_property_text_set_info_type(w, OBS_TEXT_INFO_WARNING);
	};
	if (tw)
		again("again_twitch_info", st.twitch_missing, "Twitch");
	if (kk)
		again("again_kick_info", st.kick_missing, "Kick");
	if (yt)
		again("again_youtube_info", st.youtube_missing, "YouTube");

	if (st.linking) {
		obs_properties_add_button(p, "sign_in_page", "Open the sign-in page again", [](obs_properties_t *, obs_property_t *, void *) {
			Hub::get().open_sign_in_page();
			return false;
		});
		obs_properties_add_button(p, "sign_in_cancel", "Cancel sign-in", [](obs_properties_t *, obs_property_t *, void *) {
			Hub::get().cancel_sign_in();
			return false;
		});
	}
	// (no sign-in buttons: the row's links. For tests over obs-websocket, which can only press
	// buttons, OBSPET_TEST_BUTTONS=1 adds them back)
	if (!st.linking && getenv("OBSPET_TEST_BUTTONS"))
		obs_properties_add_button(p, "sign_in", "Sign in with Twitch", [](obs_properties_t *, obs_property_t *, void *) {
			Hub::get().sign_in("twitch");
			return false;
		});
}

obs_properties_t *PetSource::properties()
{
	obs_properties_t *p = obs_properties_create();
	Data s(obs_source_get_settings(source));
	std::string nm = pet_name_now(this, s.get());
	PackPtr P;
	std::string pack_err;
	{
		std::lock_guard<std::mutex> g(mu_);
		P = ui.pack;
		pack_err = ui.pack_err;
	}

	std::string prefix;
	if (!P)
		prefix = "Character didn't load: " + (pack_err.empty() ? std::string("open Settings to pick one.") : pack_err);
	add_account_properties(p, nm, prefix, "pet", obs_source_get_name(source) ? obs_source_get_name(source) : "");

	obs_property_t *open_set = obs_properties_add_button(p, "open_settings", "Open Settings", [](obs_properties_t *, obs_property_t *, void *d) {
		auto *pet = static_cast<PetSource *>(d);
		const char *name = obs_source_get_name(pet->source);
		open_settings("pet", name ? name : "");
		return false;
	});
	obs_property_set_long_description(open_set, "Opens OBSPETS Settings in your browser. All changes save automatically.");

	obs_property_t *ed = obs_properties_add_button(p, "open_editor", "Edit Characters", [](obs_properties_t *, obs_property_t *, void *d) {
		auto *pet = static_cast<PetSource *>(d);
		std::string id;
		{
			std::lock_guard<std::mutex> g(pet->mu_);
			id = pet->ui.pack ? pet->ui.pack->id : "";
		}
		open_editor(id);
		return false;
	});
	obs_property_set_long_description(ed, "Opens OBSPETS Settings on Characters, with this pet's character: change it, or make your own.");

	return p;
}

// ------------------------------------------------------------------ registration

void register_pet_source()
{
	obs_source_info si = {};
	si.id = PET_SOURCE_ID;
	si.type = OBS_SOURCE_TYPE_INPUT;
	si.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_AUDIO | OBS_SOURCE_CUSTOM_DRAW;
	si.icon_type = OBS_ICON_TYPE_CUSTOM;
	si.get_name = [](void *) { return "OBSPETS"; };   // (also what a new one is called in Sources)
	si.create = [](obs_data_t *s, obs_source_t *src) -> void * { return new PetSource(s, src); };
	si.destroy = [](void *d) { delete static_cast<PetSource *>(d); };
	si.get_defaults = [](obs_data_t *s) { PetSource::defaults(s); };
	si.get_properties = [](void *d) -> obs_properties_t * {
		if (d)
			return static_cast<PetSource *>(d)->properties();
		return obs_properties_create();
	};
	si.update = [](void *d, obs_data_t *s) {
		auto *pet = static_cast<PetSource *>(d);
		pet->last_edit_ns_ = os_gettime_ns();
		pet->update(s);
	};
	si.video_tick = [](void *d, float t) { static_cast<PetSource *>(d)->tick(t); };
	si.video_render = [](void *d, gs_effect_t *) { static_cast<PetSource *>(d)->render(); };
	si.get_width = [](void *d) { return static_cast<PetSource *>(d)->width(); };
	si.get_height = [](void *d) { return static_cast<PetSource *>(d)->height(); };
	obs_register_source(&si);
}

} // namespace obspet
