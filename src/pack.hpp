// Character packs: a folder with a pack.lua (sprite sheet layout, animations, sounds, colors,
// body measurements, and how the mood model should see the pet) next to its sheet and sounds.
// See data/packs/README.md.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace obspet {

struct Glyph {
	int w = 0, h = 0;
	std::vector<std::array<int, 3>> runs;   // x, y, length
};
struct Cell {
	int col = 0, row = 0;
};
struct Anim {
	std::vector<Cell> cells;
	double fps = 8;
	int whoosh = 0, hit = 0;   // (paw) the frames the swipe sound plays on and sparks fly
	bool loop = true;          // (a pose) false: plays once, then holds its last frame
	int n() const { return (int)cells.size(); }
	// the cell t seconds in
	const Cell &at(double t) const
	{
		int i = (int)std::floor(std::max(0.0, t) * fps), k = std::max(1, n());
		return cells[(size_t)(loop ? i % k : std::min(i, k - 1))];
	}
	double secs() const { return n() / std::max(0.1, fps); }
};
struct Rgb {
	float r = 1, g = 1, b = 1;
};
// How the sprite sheet's colors are changed before it is shown, in this order (each pixel's alpha
// stays): exact colors swapped (recolor), then hue, saturation, contrast, lightness, and a tint
// multiplied in (which is what colors a white or grey pet). The editor previews the same steps.
struct Look {
	std::map<uint32_t, uint32_t> recolor;   // 0xRRGGBB -> 0xRRGGBB
	double hue = 0;          // degrees, -180..180, as CSS hue-rotate()
	double saturation = 1;   // 0 grey .. 2
	double contrast = 1;     // 0 flat grey .. 2
	double lightness = 0;    // -1 black .. 1 white
	Rgb tint;                // multiplied in by tint_amount
	double tint_amount = 0;  // 0..1
	bool any() const
	{
		return !recolor.empty() || hue != 0 || saturation != 1 || contrast != 1 || lightness != 0 || tint_amount > 0;
	}
};
// A hat: one picture drawn over the pet, on its head in every frame. The character editor finds the
// head in each frame (or the streamer places it) and writes where the hat sits per cell of the sheet,
// so a stand-in or a pose drawn from an animation's frame wears it the same way.
struct HatAt {
	double x = 0, y = 0;   // where the hat's anchor goes, in the cell's pixels from its top-left
	double tilt = 0;       // degrees, clockwise (for a pet facing the way it's drawn)
};
struct Hat {
	std::string image;           // the picture's full path ("": no hat)
	double size = 1;             // one hat pixel, in sprite pixels (under 1: a fine hat, drawn smooth)
	double ax = 0, ay = 0;       // the picture's point that sits on the head, in its own pixels
	std::map<std::pair<int, int>, HatAt> at;   // by cell (col, row); a cell that isn't here shows no hat
	const HatAt *find(const Cell &c) const
	{
		auto it = at.find({c.col, c.row});
		return it == at.end() ? nullptr : &it->second;
	}
};
// A hat drawn about as coarse as the pet (size 1 or more) is pixel art: hard pixels, a whole number of
// screen pixels each. A finer one is scaled smoothly (the editor's preview does the same: hat-fit.js).
inline bool hat_pixel_art(double size)
{
	return size >= 1;
}
// how many screen pixels one hat pixel takes
inline double hat_px(double px, double size)
{
	double v = px * size;
	return hat_pixel_art(size) ? std::max(1.0, (double)(long long)(v + 0.5)) : v;
}

// How a character flies (pack.lua's `fly`). A pet's settings can turn it on for any character, and
// change any of this for that pet (Pet::fly, pet-source.cpp). A character without `fly` doesn't fly
// unless its pet is set to.
struct Fly {
	bool on = false;                // pack.lua has `fly` (and doesn't say on = false)
	std::string wings = "dragon";   // dragon, bat, feather, fairy, none (wings.hpp)
	std::string color, edge;        // "#rrggbb" ("": the wings' own colors; edge: a darker color)
	double size = 1;                // the wings' span, times what suits its body (0.4 .. 2.5)
	double often = 0.35;            // 0 never takes off by itself .. 1 flies as much as it walks
	double high = 0.5;              // 0 just over the floor .. 1 up to the top of its box
	double secs = 8;                // how long a flight lasts, about (s)
	bool jumps = true;              // flies wherever it would jump (hops, onto the chat, on and off screen)
	double flap = 1;                // how fast it flaps, times the wings' own speed
	bool has_at = false;            // `at` given: where the wings join its back
	double at_x = 0, at_y = 0;      // ... in sprite px, forward of its middle and up from its feet
	bool pair = false;              // one wing out to each side, both behind its body (a character that faces you)
	// wings = "own": its own drawing. image: the frames side by side (full path), one wing each,
	// drawn for a pet facing right; frames: how many; glide: the one held while gliding (-1: none);
	// joint: the pixel of a frame that sits on its back; behind: a darker copy behind it too
	std::string image;
	int frames = 1, glide = -1;
	double joint_x = 0, joint_y = 0;
	bool behind = true;
};

// How it gets about on its feet (pack.lua's `move`): each 1 as most pets, 0 never (jump: its height)
struct Move {
	double jump = 1;     // how high it jumps, times the usual (0.3 .. 2.5)
	double hops = 1;     // how often it hops on the spot (0 .. 3)
	double climbs = 1;   // how often it jumps up onto ledges and the chat (0 .. 3)
	double runs = 1;     // how often it runs rather than walks (0 .. 3)
	bool any() const { return jump != 1 || hops != 1 || climbs != 1 || runs != 1; }
};

struct SoundRole {
	std::vector<std::string> files;
	bool fallback = false;   // the plugin's default sound for this role (data/sounds/<role>/), not the pack's own
};

struct Pack {
	std::string id, dir, name, sheet;
	std::string describe, pronouns, personality;   // for chat moods
	int cw = 32, ch = 32;
	bool faces_left = false;
	double feet = 0, unit = 1;
	Look look;        // the sprite's colors, changed (hue, tint, recolor...)
	double half = 9, top = 15, top_asleep = 10, head = 3, paw_x = 9, paw_y = 8, shadow = 6;
	double walk = 24, run = 70;
	Hat hat;
	Fly fly;
	Move move;
	// where marks and the raid label go: over the head, or over the hat when it wears one (sprite px)
	double over = 15, over_asleep = 10;
	std::map<std::string, Anim> anims;   // every name in ANIMS (missing ones copy their stand-in)
	std::map<std::string, Anim> poses;   // every name in POSES (one frame, or a few played once)
	std::map<std::string, Rgb> colors;
	std::map<std::string, Glyph> glyphs;
	std::map<std::string, SoundRole> sounds;
	int nsounds = 0;
	std::string sound_set = "default";   // the built-in sounds for roles it doesn't set ("none": silence)
	std::set<std::string> own_anims, own_poses;   // the ones pack.lua gives (the rest are stand-ins)
	std::map<std::string, std::string> stand_ins;   // anims pack.lua fills with another one (`angry = "scared"`)
	std::string borrowed;                 // "look->idle, ..."
	std::vector<std::string> warnings;

	const Anim &anim(const std::string &k) const;
	const Rgb &color(const std::string &k) const;
	const Glyph &glyph(const std::string &k) const;
	// it has this animation: drawn for it, or another one named in its place
	bool has(const std::string &k) const { return own_anims.count(k) || stand_ins.count(k); }
	// the animations a reaction needs that it doesn't have ("" when it can do it)
	std::string lacks(const std::string &reaction) const;
	// the frame its 3D self (the spin reward) is made from: the "spin" pose's first frame, or the
	// first idle frame
	const Cell &spin_cell() const
	{
		auto it = poses.find("spin");
		return it != poses.end() && it->second.n() ? it->second.cells[0] : anim("idle").cells[0];
	}
};
using PackPtr = std::shared_ptr<const Pack>;

constexpr int NANIMS = 13;
extern const char *const ANIMS[NANIMS];
// What each reaction needs to make sense on screen. A reaction whose animation a pack doesn't have
// (or name a stand-in for) is off for that pack: it would look wrong with a borrowed one.
struct ReactNeed {
	const char *reaction, *anims;   // anims: comma-separated
};
extern const ReactNeed REACT_NEEDS[];
extern const int NREACT_NEEDS;
const char *anim_label(const std::string &k);   // "Angry", as the editor shows it
constexpr int NPOSES = 6;
extern const char *const POSES[NPOSES];
bool is_voice(const std::string &role);
bool is_sound_role(const std::string &role);
// The plugin's own sound sets, data/sounds/<set>/<role>/*.wav ("default": soft, wordless calls
// that suit any pet; "cat": meows, a purr, a hiss). A pack picks one with `sound_set`; any role it
// doesn't set plays the set's sound, or the "default" set's when the set has none for that role.
using SoundSet = std::map<std::string, SoundRole>;
const std::map<std::string, SoundSet> &sound_sets();
const SoundRole *builtin_sound(const std::string &set, const std::string &role);   // nullptr: none

// -> the pack, or nullptr with `err` saying why
std::shared_ptr<Pack> load_pack(const std::string &dir, std::string &err);

// every pack folder: the bundled ones (data/packs) and the user's own (plugin_config/obspet/packs)
struct PackEntry {
	std::string id, path;
	bool user = false;
	bool folder = false;   // (the editor's list only) a Pet shows it from a folder of its own (pack_dir)
};
std::vector<PackEntry> list_packs();
std::string user_packs_dir();
std::string hex_of(const Rgb &c);   // -> "#rrggbb"
// {"on":..,"wings":..,...,"body":..}: how it flies (pack.lua's `fly`, with the defaults), for the
// settings page and the editor. body: its wings' span at size 1, in sprite px (Pet::fly's span)
std::string fly_json(const Pack &P);
// {"jump":..,"hops":..,"climbs":..,"runs":..}: pack.lua's `move`
std::string move_json(const Pack &P);

} // namespace obspet
