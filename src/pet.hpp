// The OBSPETS source (PetSource) and the pets in it (Pet). One source holds up to MAX_PETS pets
// that live along the bottom of a scene; some or all are on screen, and they can take turns. The
// source hears alerts, channel-point redemptions and chat moods from the hub (Twitch, Kick and
// sindruid.com) and hands each to the pet its rules pick.
//
// Threads: video_tick, video_render and update run on OBS's graphics thread (OBS defers a video
// source's updates to its tick). Hub events and property buttons come from other threads and go
// through the source's `inbox_` (under `mu_`), which its tick empties.
#pragma once

#include "audio.hpp"
#include "hub.hpp"
#include "model3d.hpp"
#include "pack.hpp"
#include "util.hpp"
#include "wings.hpp"

#include <graphics/graphics.h>

#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace obspet {

struct Pet;
struct PetSource;
inline const int MAX_PETS = 6;
using Next = std::function<void(Pet &)>;
using Step = std::function<void(Pet &, Next)>;

struct Box {
	double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
struct Seg {
	double a = 0, b = 0;
};

struct Part {
	enum class K { Z, Heart, Mark, Spark, Confetti } k = K::Heart;
	double t = 0, life = 1;
	double x = 0, y = 0, vx = 0, vy = 0, ph = 0;
	int f = 1;
	// the glyph's name in the pack (nullptr: the kind's own). A name, not a pointer into the pack: the
	// pack can be reloaded (the editor saves) while this is still on screen.
	const char *g = nullptr;
	std::string c;              // color role
	bool big = false, throb = false, side = false;
	Rgb rgb;                    // Confetti: its own color (it flies and tumbles: x, y, vx, vy move; ph is its spin)
	double u = 0;               // Confetti: its size and how fast it moves, in screen px (sized to the screen, not the pet)
};

struct YankMsg {
	std::string user, color, text, img, msg_id;
	double fx = 0.5, fy = 0.9;   // where it is in the chat, as fractions (an OBSPETS Chat says exactly)
	bool strike = false;  // Auto mod deleted it: it flies crossed out
	long long req = 0;    // what it asked an OBSPETS Chat about this message (0: nothing)
};
struct Yank {
	double x = 0, y = 0, a = 0, hw = 120, hh = 16, t0 = 0, vx = 0, vy = 0, va = 0, lo = 0, hi = 0;
	double k = 1;   // the picture's scale: an OBSPETS Chat's px to the canvas (the chat may be scaled)
	bool ground = false, rest = false;
	bool strike = false;   // crossed out (Auto mod deleted it), drawn over the text unless the picture has it
	std::string msg_id;   // the chat message it is (a mod deleting it pops it at once)
};

// The ball (the "toy" reward): it drops in, bounces, rolls and stops, on the stretch of floor it
// landed on. x is its centre, y its bottom; a is how far it has rolled (radians).
struct Ball {
	double x = 0, y = 0, vx = 0, vy = 0, a = 0;
	double lo = 0, hi = 0;    // the floor it can roll on (its centre's limits)
	bool ground = false;      // rolling, not in the air
	int dir = 1;              // which way the pet means to send it next
	double fade = 1;          // 1: there; going: fades to 0, then it's gone
	bool going = false;       // played with long enough: on its way out
	double bounce_t = 0;      // when it last made a sound bouncing (not a rattle of them)
};

// A channel-point stunt (the "spin" reward): waits until the pet is on its feet and any alert it's
// acting out is done, then cuts in on whatever else it does.
inline const char *const STUNTS[] = {"spin"};
inline bool is_stunt(const std::string &k) { return k == "spin"; }
struct StuntReq {
	std::string kind, user, color;
};
// A stunt under way (pet.cpp, "stunts"). Alerts and chat reactions wait for it; it ends with the pet
// on its feet on the floor (or where it stood).
struct Stunt {
	std::string kind;          // "": none
	int phase = 0;             // where it is in its kind's steps
	double t = 0;              // seconds since it started
	double pt = 0;             // ... since this phase started
	// the 3D estimate (model3d.hpp): drawn instead of the sprite while `solid`
	bool solid = false;
	double angle = 0, spin_v = 0;   // its turn (radians) and how fast it turns (radians/s)
	double scan = -1;               // the scan line, as a fraction of the frame from its top (-1: none)
	// the spin
	double spin_end = 0;            // when the chant ends (another redeem pushes it on)
	bool flat = false;              // frozen in a long pause: drawn as its flat sprite, legs and all, though `solid`
	double thaw = 0;                // when it last came out of that (pt), to sink onto its belly again
	int cycle = 0;                  // the chant cycles started so far
	double disco = 0;               // the disco light over it while it spins in 3D (0: off, 1: full)
	int syl = -1, beat = 0;         // the chant's syllable it's on, and how many it has sung (the light's color)
	double target = 0;              // the angle it slows to at the end
	double scale = 1;               // how big it's drawn (it grows to show off)
	double drop = 0;                // its legs left off: how far it has sunk onto where they were (0 to 1)
	double lift = 0;                // drawn this far up from where it stands (a hop)
	std::string user, color;
};

struct Alert {
	std::string kind;
	int n = 1;
	std::string user, color;   // who (a raid: the raider)
	int order = 0;             // a raid: which of the pets that react (0 names the raider and throws the confetti)
};

// What a raid does (the source's "raid_*" settings, the Settings page's Raids). Every pet that
// reacts plays the style for the raid's size; visitors ("guests") come to the party.
struct RaidRules {
	int min = 1;                  // smaller raids are ignored
	int big = 10, huge = 50;      // where the bigger reactions start
	std::string style = "party";  // party, zoomies, guard, chill
	bool all = true;              // every pet on screen reacts (else the "who reacts" rule picks)
	bool label = true;            // names the raider
	std::string text = "{raider} is raiding with {viewers}!";
	bool confetti = true;
	bool guests = true;           // visitors come to the party
	int per = 5, max = 8;         // one visitor per `per` raiders, `max` at most on screen
	double stay = 25;             // seconds
	std::string from = "random";  // which characters: random, mine (my pets'), list (`packs`)
	std::vector<std::string> packs;
	std::string side = "both";    // where they come in: both, left, right
	bool guest_sounds = false;    // visitors call out and land with a thud (off: they're silent)
	int tier(int n) const { return n >= huge ? 2 : n >= big ? 1 : 0; }
};
inline const int MAX_GUESTS = 16;

// A character sheet loaded for visitors, kept for the next raid (and shared by visitors that look alike).
struct Sheet {
	PackPtr pack;
	gs_texture_t *tex = nullptr, *hat = nullptr;
	uint32_t w = 0, h = 0, hat_w = 0, hat_h = 0;
	std::vector<ClipPtr> sounds;   // keeps the character's sounds decoded (each visitor plays clips of its own)
	~Sheet();
};
using SheetPtr = std::shared_ptr<Sheet>;
struct MoodReq {
	std::string kind;
	double at = 0;
	std::string user, color, text, msg_id;
	double fx = 0.5, fy = 0.9;
	bool strike = false;   // Auto mod deleted it (already): a "yank" flings it crossed out
	bool test = false;   // from "Try it": always plays, even through a nap (and is heard)
	int score = 3;       // what the AI made of it (mood-pace.hpp): a small or clear one may be quiet
};

// A chat or alert source picked as "none" in the properties (empty means: find it by its name).
inline const char *NO_SOURCE = "(none)";

// What kind of chat it has, which decides what it can do with it:
// Ours: an OBSPETS Chat. It says where its messages are and hands over the line the pet yanks.
// Other: any other chat overlay. The pet walks around it; sitting on it (perch_box, by reading
//        its pixels) and yanking from it (other_yank) are off unless ticked.
enum class ChatKind { None, Ours, Other };

// Who hears a sound: the streamer (OBS's audio monitoring), the stream, both or nobody. "hear" is
// the source's default; "sfx_<id>" sets it for one reaction (SFX_IDS in pet-source.cpp).
enum class Hear { Both, Stream, Me, Off };

enum class Mode { Ground, Move, Air };

// How a pet flies: its character's `fly` (pack.lua), with how much it flies changed by its own
// settings ("fly", "fly_often", ... for pet 1; "fly2", ... for pet 2). Worked out in read_fly.
struct FlyRules {
	bool on = false;
	wings::Look look;              // its wings (span in sprite px)
	double often = 0.35;           // 0..1: how much it takes off by itself
	double high = 0.5;             // 0..1: how high it goes, of the room over the floor
	double secs = 8;               // how long a flight lasts, about
	double flap = 1;               // how fast it flaps, times the wings' own speed
	bool jumps = true;             // its jumps are flown
	double at_x = 0, at_y = 0;     // where the wings join its back: sprite px forward of its middle, up from its feet
	bool pair = false;             // a wing out to each side (the second one mirrored), both behind it
};
// How it gets about on its feet: its character's `move` and speeds, or this pet's own (read_move)
struct MoveRules {
	double walk = 1, run = 1;      // its walking and running speeds, times its character's
	double jump = 1;               // how high it jumps, times the usual
	double hops = 1, climbs = 1, runs = 1;   // how often it hops, jumps up onto things, and runs (1: as most pets)
};
// A flight under way, and its wings. Flying about ("cruise") is Mode::Air, like a jump, so alerts and
// chat reactions wait for it, and it comes down early when one is waiting (tick_cruise).
struct Flight {
	bool cruise = false;      // flying about: to a spot in the air, a hover, the next spot, then down
	bool winged = false;      // in the air on its wings: a cruise, or a jump it flies
	double t = 0, until = 0;  // seconds in this flight; when it heads down
	double tx = 0, ty = 0;    // the spot it's flying to
	double vx = 0, vy = 0;    // its speed (screen px/s)
	double hold = 0;          // hovering where it is until t reaches this
	double flap = 0;          // the flap, 0..1 round and round (0: wings up)
	double open = 0;          // how far out its wings are (0: folded away, not drawn)
	double glide = 0;         // wings held out, gliding, until t reaches this
	double bob = 0;           // how far its body rises with the flap (screen px)
	bool gliding = false;     // (as last worked out: the frame to draw)
};
// Perch: on top of the chat. Ledge: on top of a kept-off source it may sit on ("sit_on").
enum class On { Floor, Perch, Ledge };

// One pet. Its settings are the source's, with its own character, name, size and chance (`slot`
// 0 is the first pet: the keys "pack", "name", ...; slot 1 reads "pack2", "name2", ...).
struct Pet {
	Pet(PetSource *owner, int slot, obs_data_t *settings);
	Pet(PetSource *owner, SheetPtr sheet, obs_data_t *settings);   // a visitor at a raid (a guest)
	~Pet();
	Pet(const Pet &) = delete;
	Pet &operator=(const Pet &) = delete;

	void update(obs_data_t *s);
	void update_guest(obs_data_t *s);   // a guest's (update calls it)
	void tick(double dt);
	void render();
	std::string k(const char *base) const;   // this pet's settings key

	PetSource *owner;
	int slot;   // -1: a guest
	// A visitor at a raid: not one of the source's pets (no settings of its own, never picked to
	// react, silent unless "raid_guest_sounds"), with the lead pet's effect and a shared sheet.
	bool guest = false;
	SheetPtr sheet;          // a guest's sheet (it owns the texture, not the guest)
	double guest_until = 0;  // when it heads off again (its own clock)
	obs_source_t *source = nullptr;   // the OBSPETS source it's in
	PackPtr pack;
	std::string pack_err, pack_key;

	// graphics
	gs_effect_t *effect = nullptr;
	gs_eparam_t *p_image = nullptr, *p_frame = nullptr, *p_texsize = nullptr, *p_flip = nullptr, *p_color = nullptr,
		    *p_alpha = nullptr;
	gs_texture_t *tex = nullptr, *yimg = nullptr;
	gs_texture_t *hat_tex = nullptr;   // its character's hat (pack->hat), if it has one
	gs_texrender_t *tr = nullptr, *ytr = nullptr;
	uint32_t tw = 0, th = 0, yw = 0, yh = 0, hat_w = 0, hat_h = 0;
	bool hat_on = true;   // wears its character's hat ("hat", "hat2", ...)
	std::string hat_pack, hat_pic;          // the character and the hat picture it last wore ("": none; hat_sig)
	std::atomic<bool> hat_pop_due{false};   // its hat came on, came off or changed: a pop (tick_motion)
	obs_source_t *lname = nullptr, *lrest = nullptr, *yname = nullptr, *ytext = nullptr;
	std::string font_key;

	// settings
	double W = 1920, H = 1080, px = 5, S = 5, floor_px = 24;
	std::string perch_name, alert_name;
	std::vector<std::string> avoid_names;
	std::set<std::string> sit_names;   // the kept-off sources it may also sit on top of
	double visit = 0.5, naps = 1, energy = 1;
	bool reactions = true, twitch_alerts = true, perch_box = false, other_yank = false;
	bool automod = true;         // Auto mod runs for this source (the account's categories)
	bool automod_show = true;    // ... and a pet rips what it deletes out of the chat on stream
	std::string reward;   // the channel-point reward that pets it ({name} filled in)
	std::string toy_reward;   // ... and the one that gives it a ball
	std::map<std::string, std::string> stunt_reward;   // ... and the stunts' (STUNTS), by kind
	double toy_secs = 60;     // how long it plays with a ball it's given ("toy_secs")
	bool hide_legs = true;    // its 3D estimate (the spin) leaves its legs off ("hide_legs")
	std::string name, label_after;
	uint32_t label_color = 0xFFDEE4EC;
	Hear hear = Hear::Both;                  // who hears a sound with no "sfx_<id>" of its own
	std::map<std::string, Hear> sfx;         // who hears each reaction's sounds (REACTS ids, "automod", "idle")
	Mixer *mixer = nullptr;                  // the stream's side: the source's audio
	Mixer *ears = nullptr;                   // the streamer's side (nullptr: none)
	std::map<std::string, ClipPtr> clips;    // decoded sounds by path (nullptr: won't play)
	std::shared_ptr<WavKeep> sound_keep;     // its character's sounds, decoded ahead (preload_wavs)
	MoodProfile mood;
	std::vector<std::string> ignore_own;     // its own "never react to" list (the chat's hidden chatters join it)
	std::string chat_hide;                   // its OBSPETS Chat's hidden chatters, as last merged

	// the scene, in the pet's own coordinates: its source is canvas-sized, and if its box was moved
	// or resized, everything around it is mapped into it (scan)
	double floorY = 1056, half = 45, alert_x = 960;
	long long scene_seen = -1;   // the source's scene lookup this pet last worked from (PetSource::scene_n)
	double seen_W = 0, seen_H = 0;   // the size it last worked from (a resized box moves it back inside)
	bool moved = false;   // its box isn't the whole canvas (the properties offer to fix that)
	std::vector<Seg> segs;
	bool has_chat = false, has_perch = false, can_yank = false;
	ChatKind chat_kind = ChatKind::None;
	std::string chat_name;   // the chat source in use right now
	Box chat;
	long long rep_seq = 0, seen_rep = 0;   // messages counted by an OBSPETS Chat, or seen arriving in another chat
	// another chat's pixels (when it may sit on it): the scan asks, the render reads them
	bool want_px = false;
	std::string px_src;
	double px_top = -1;   // the highest drawn row, as a fraction of the source's height up from its bottom (-1: none yet)
	double px_at = -1e9, px_prev = -1;
	gs_texrender_t *px_tr = nullptr;
	gs_stagesurf_t *px_stage = nullptr;
	uint32_t px_w = 0, px_h = 0;
	bool px_staged = false;
	double perch_y = 0, perch_x0 = 0, perch_x1 = 0;
	// the tops of the kept-off sources it may sit on, and the one it is on (or jumping to)
	struct Ledge {
		std::string name;
		Box box;              // the source
		double y, x0, x1;     // where it stands on it
	};
	std::vector<Ledge> ledges;
	std::string ledge;        // the one it is on
	bool has_ledge = false;   // ... and it is still there
	Ledge on_ledge;
	std::string state_sent;

	// on screen or not (the source's swap rules)
	double weight = 5;            // its chance, when the rules pick at random (0: never)
	std::set<std::string> wont;   // reactions it's set not to do (REACTS ids)
	bool can(const std::string &kind) const { return !wont.count(kind); }
	bool on_stage = false;        // on screen, or coming on
	bool leaving = false;         // jumping off screen
	bool swap_after = false;      // reacted to an alert: swapped out once it's done ("Swap after an alert")
	double stage_at = 0, react_at = 0;   // the source's clock when it came on, and when it got the alert
	double start_frac = 0.72;     // where it first stands, as a fraction of its box's width

	// the pet
	bool started = false;
	double now = 0, x = 0, y = 0, at = 0, sq = 0, z_t = 0, jx = 0;
	int face = 1;
	Mode mode = Mode::Ground;
	On on = On::Floor;
	std::string anim = "idle";
	std::string fixed;   // a held pose ("" = the animation)
	std::string fixed_was;   // the pose fixed_at counts for
	double fixed_at = 0;     // how long it has shown (a pose with frames plays through them)
	struct OnFrame {
		int col;
		Next fn;
	};
	std::vector<OnFrame> on_frame;
	int of_col = -1;
	bool has_timer = false;
	double timer = 0;
	Next cb, done;
	double tx = 0, speed = 0;
	// a jump
	On dest = On::Floor;
	double ax0 = 0, ay0 = 0, ax1 = 0, ay1 = 0, air = 0, peak = 0, T = 1, prep = 0;
	std::string land_sfx;
	bool wiggling = false;
	double wiggle = 0;
	bool bobbing = false;
	double bob = 0;
	bool busy = false;
	int last_act = -1;
	double stay_down = 0, nap_at = 0;
	double heat = 0, quiet = 0, burst_n = 0;
	std::string act;     // the reaction its sounds belong to right now (REACTS id or "automod"; "": its own doings)
	std::string chat_act;   // the chat reaction under way (act when it started; "": none)
	bool chat_quiet = false;   // ... it makes no sound: chat reactions were heard too often (mood-pace.hpp)
	std::map<std::string, int> last_file;
	std::vector<Part> parts;
	// the label
	bool label_on = false, label_solo = false;
	double label_t = 0, label_life = 4.5;
	int label_side = 1;
	double label_k = 1;          // its text, this many times the label font's size (a raid's is bigger)
	bool label_above = false;    // a raid's: a banner over the party (label_x, label_y), not beside the pet
	double label_x = 0, label_y = 0;   // ... its centre, and its bottom: over every head under it, rising as visitors come
	double label_w = 0, label_h = 0;   // its size as last drawn
	double party_until = 0;      // a raid: wide awake and lively until then (no naps while the raiders are new)
	// yank
	bool has_yank_msg = false, has_yank = false, pounce_yank = false;
	YankMsg yank_msg;
	Yank yank;

	// a ball a viewer gave it: it plays with it, between everything else it does, until toy_until
	bool has_ball = false, pounce_ball = false;
	double ball_aim_tx = -1e9;   // where it's walking to line up a swat: that walk doesn't push the ball (tick_ball)
	Ball ball;
	double toy_until = 0;

	// a channel-point stunt (the spin): the ones waiting, and the one under way
	std::deque<StuntReq> stunts_due;
	Stunt stunt;
	bool in_stunt() const { return !stunt.kind.empty(); }
	// the 3D estimate: the sheet and hat as drawn (their look applied), on the CPU, the model of the
	// frame the stunt started on (built when needed, dropped when the character reloads), and the
	// picture it's drawn into each frame
	std::shared_ptr<const m3d::Image> sheet_cpu, hat_cpu;
	std::shared_ptr<m3d::Model> model;
	m3d::Image model_frame;           // that frame, hat and all
	int model_ml = 0, model_mt = 0;   // how far the frame reaches past the cell's left and top (a hat)
	double model_k = 1;               // one voxel is k x k of its pixels (a big frame: k > 1; a small one is modelled finer, k < 1)
	m3d::Image model_out;
	int model_shift = 0;
	gs_texture_t *model_tex = nullptr;
	struct {   // what model_tex shows: drawn again only when that changes (OBS can draw a source more than once a frame)
		const m3d::Model *of = nullptr;
		double angle = 0;
		int row = -1, w = 0;
		int light = 0;   // the disco light it was lit with (0: none)
	} model_drawn;
	uint32_t model_tw = 0, model_th = 0;

	// flying (pet.cpp, "flying"): how it flies, the flight under way, and its wings' frames
	FlyRules fly;
	Flight fl;
	MoveRules mv;
	gs_texture_t *wing_tex = nullptr;
	wings::Strip wing_meta;            // the frames' size and root (its pixels are dropped once it's a texture)
	wings::Look wing_drawn;            // what wing_tex shows
	bool wing_made = false;

	// pending
	bool has_alert = false, has_pet = false, has_mood = false, has_toy = false;
	Alert next_alert;
	std::string next_pet_user, next_pet_color;
	std::string next_toy_user, next_toy_color;
	MoodReq next_mood;

	// copies other threads read (under mu_)
	std::mutex mu_;
	struct Ui {
		PackPtr pack;
		std::string pack_err;
	} ui;

private:
	void use_pack(const std::string &dir);
};

// The OBSPETS source: its pets, who of them is on screen, and who reacts.
// What's around the pets in their scene: looked up once for all of a source's pets (scan_scene),
// in the pets' own coordinates. Each pet works out its floor and perch from it (scan).
struct SceneView {
	bool moved = false;   // the source's box isn't the whole canvas
	bool have_chat = false, have_alert = false;
	Box chat, alert;
	std::vector<Box> avoid;   // the kept-off sources that are on screen (not the chat)
	std::vector<std::pair<std::string, Box>> sit;   // the ones of them it may sit on
	ChatKind kind = ChatKind::None;
	std::string chat_name;    // the chat source in use
	uint32_t chat_h = 0;      // its height (another chat's pixels are read by each pet)
	long long top = 0, page_h = 0, seq = 0;   // an OBSPETS Chat's layout
	bool have_seq = false;
	std::string hide;         // an OBSPETS Chat's hidden chatters
	std::string auto_chat, auto_alert;   // found by name or URL when the settings name none
};

struct PetSource : PetClient {
	PetSource(obs_data_t *settings, obs_source_t *source);
	~PetSource() override;

	// PetClient (any thread)
	void hub_event(const HubEvent &e) override;
	void hub_status_changed() override;
	bool on_screen() const override;
	RewardInfo reward_info() const override;
	mutable std::mutex reward_mu_;
	RewardInfo reward_info_;   // (reward_mu_) set by update()

	// OBS
	void update(obs_data_t *s);
	void tick(float seconds);
	void render();
	obs_properties_t *properties();
	static void defaults(obs_data_t *s);
	uint32_t width() const { return (uint32_t)W; }
	uint32_t height() const { return (uint32_t)H; }

	// any thread
	static PetSource *from(obs_source_t *s);   // nullptr unless it's an OBSPETS source
	void test(const std::string &what, const std::string &pack_id = "");   // pack_id: a pet showing that character
	void try_mood(const std::string &kind, const std::string &user, const std::string &text, bool automod);   // the chat tester
	void act_out(Pet &p, const std::string &kind, const std::string &user, const std::string &text, bool automod);
	void reload_pack(const std::string &id = "");   // "": every pet's
	std::string pack_status();                      // the first pet's character
	std::vector<PackPtr> packs_shown();
	void post(std::function<void(PetSource &)> f);
	void refresh_properties();

	// graphics thread
	void profile_changed();          // the hub's mood profile: the pet that reacts to chat next
	std::vector<Pet *> stage();      // on screen and settled (not coming or going)
	Pet *pick(const std::string &kind = "");             // one of them that does `kind`, by the rules
	std::vector<Pet *> reactors(const std::string &kind);   // who reacts to an alert or channel points
	void give_toy(const std::string &user, const std::string &color);   // a ball, to the pet whose it is
	void give_stunt(const std::string &kind, const std::string &user, const std::string &color);   // "spin"
	void alert(const Alert &a, bool test);                  // an alert (from the hub, or a test) to the pets that react

	obs_source_t *source = nullptr;
	double W = 1920, H = 1080, now = 0;   // its size: the box's (below), else the canvas's
	// The size of its box in OBS, in canvas pixels (0: the whole canvas). Resizing or cropping the
	// box makes this its own size (the pets keep their size and walk inside it): scan_scene,
	// fit_box. Kept in its settings ("box_w", "box_h"); written on the UI thread.
	std::atomic<int> box_w{0}, box_h{0};
	std::string box_seen;        // the box's scale and crop at the last lookup, while it waits to be fitted
	std::atomic<bool> box_fitting{false};   // a fit is on its way to the UI thread
	gs_texrender_t *box_tr = nullptr;       // a box of its own: what it draws, cut to the box (render)
	static constexpr int BOX_MIN = 16, BOX_MAX = 16384;
	// W and H: the box's size if it has one, else the canvas's (graphics thread)
	void size_from_box()
	{
		obs_video_info ovi;
		bool cv = obs_get_video_info(&ovi);
		int bw = box_w, bh = box_h;
		W = bw > 0 && bh > 0 ? bw : cv ? ovi.base_width : W;
		H = bw > 0 && bh > 0 ? bh : cv ? ovi.base_height : H;
	}
	std::unique_ptr<Mixer> mixer;
	obs_source_t *ears = nullptr;   // what the streamer hears (audio.hpp)
	std::unique_ptr<Mixer> ear_mixer;
	double ear_trim = 1;            // "ear_vol": the streamer's volume, on top of the fader
	float ear_vol_set = -1;
	int ear_mute_set = -1;
	double mon_t = 0;               // when it last checked that the source itself isn't monitored
	std::vector<std::unique_ptr<Pet>> pets;   // by slot (changed on the graphics thread, under pets_mu_)
	std::mutex pets_mu_;
	Pet *lead_ = nullptr;   // slot 0, there as long as the source is

	// the scene around the pets, looked up 4 times a second for all of them (scan_scene)
	SceneView scene;
	long long scene_n = 0;   // how many lookups so far (a pet rescans when this changes)
	double scene_t = 0, auto_t = 0;

	// the rules
	enum class Who { Turns, Random, All } who = Who::Turns;
	int at_once = MAX_PETS;
	double swap_every = 0;      // seconds (0: never)
	bool swap_alert = false;
	bool next_random = false;   // who comes on next: at random by chance (else the next in line)
	int turn = -1;              // the slot that reacted last ("Take turns")
	int next_chat = -1;         // the slot the next chat reaction goes to (its profile is the hub's)
	int last_in = -1, last_out = -1, exit_dir = 1;
	double swap_t = 0, entered_at = -1e9;
	bool staged = false, swap_due = false;

	Hear hear = Hear::Both;
	bool hear_set = false, setup_audio = false;
	// a small or clear chat reaction is heard this long (s; twice for small) after the last one
	// that was: "chat_sound_every" (0: every one; mood-pace.hpp). Alerts and channel points always are.
	double chat_sound_every = 20, chat_heard_at = -1e9;

	// raids (graphics thread)
	RaidRules raid;
	std::vector<std::unique_ptr<Pet>> guests;   // the visitors on screen
	std::vector<std::string> guests_due;        // pack folders of visitors still to come in, in order
	double guest_t = 0;                         // until the next one comes in
	int guest_n = 0, guest_dir = 1;             // how many came in this raid, and from which side the next
	std::map<std::string, SheetPtr> sheets;     // visitors' sheets by pack folder (nullptr: it won't load)
	// A sheet takes a few ms to load (up to ~25), so they load on a thread of their own from the
	// moment a raid is announced, and a visitor comes in once its sheet is there: the graphics
	// thread never waits for one. The thread stops when it runs out of sheets to load.
	struct SheetLoads {
		std::mutex mu;
		std::deque<std::string> todo;                         // pack folders still to load, in order
		std::set<std::string> asked;                          // in todo, being loaded, or in done
		std::vector<std::pair<std::string, SheetPtr>> done;   // loaded, for tick_guests to take
		int gen = 0;                                          // up one when the sheets are dropped
		bool running = false, quit = false;
		std::thread thread;
	} loads_;
	void want_sheet(const std::string &dir);   // loads it on that thread, unless it's there or on its way
	void take_sheets();                        // the loaded ones into `sheets`
	void drop_sheets();                        // every sheet, and the ones on their way (a character changed)
	void start_party(int n);
	void tick_guests(double dt);
	// the highest head (screen y) of every pet and visitor standing between x0 and x1 (floor level: none)
	double crowd_top(double x0, double x1) const;

	std::mutex mu_;
	std::vector<std::function<void(PetSource &)>> inbox_;
	std::atomic<bool> status_dirty_{false};
	// when the properties were last edited (OBS's update callback): a due refresh waits until
	// the typing has stopped, because rebuilding the properties takes the cursor out of the box
	std::atomic<uint64_t> last_edit_ns_{0};
	bool refresh_due();
	// copies the UI thread reads (under mu_)
	struct Ui {
		PackPtr pack;                        // the first pet's
		std::string pack_err, name;
		std::string auto_chat, auto_alert;   // what "find it by itself" found
		bool moved = false;                  // its box was moved or resized
	} ui;

private:
	Pet *at_slot(int slot);
	void balance(double dt);
	bool send_out(Pet *only = nullptr);
};

// the source (pet-source.cpp)
extern const char *PET_SOURCE_ID;
void register_pet_source();
void with_pets(const std::function<void(PetSource &)> &f);   // any thread: holds the list's lock, so only the "any thread" methods and ui (under mu_) are safe
// kind and source: the source the properties are for, which its "Manage accounts" link opens the settings page on
void add_account_properties(obs_properties_t *p, const std::string &pet_name = "", const std::string &prefix = "", const std::string &kind = "",
			    const std::string &source = "");
std::string pet_name_now(PetSource *pet, obs_data_t *s);
std::string pet_reward_now(PetSource *pet, obs_data_t *s, const std::string &kind = "pet");   // a kind in REWARD_KINDS ("" for one that isn't)
long long pet_reward_cost(obs_data_t *s, const std::string &kind = "pet");   // its price in channel points
std::string pet_pack_name(const std::string &id);
ChatKind pet_chat_kind(PetSource *pet, obs_data_t *s, std::string &name);
std::string add_chat_for_pet(PetSource *pet);   // UI thread: creates OBSPETS Chat in current scene (links to pet if non-null)
std::string add_pet_to_scene();                 // UI thread: finds or creates OBSPETS in current scene

// behavior (pet.cpp)
void scan_scene(PetSource &ps);   // the scene lookup all of a source's pets share
double head_room(const Pet &d, bool asleep = false);   // how far over its feet its head (and the hat it wears) reach, in its pixels
void scan(Pet &d);                 // a pet's own floor and perch, from that
void back_inside(Pet &d);          // its box was resized: back onto the floor inside it
void decide(Pet &d);
void react(Pet &d);
void merge_ignore(Pet &d);                 // mood.ignore: its own list and its chat's hidden chatters
bool fit_to_screen(obs_source_t *self);   // UI thread: its box in the program scene back to the whole canvas
void fit_box(obs_source_t *self);         // UI thread: a resized or cropped box becomes the source's own size
bool obs_prevents_monitoring_echo();             // OBS 32+ (pet-source.cpp)
void leave_stage(Pet &d, int dir);   // runs and jumps off the canvas (dir: -1 left, 1 right), then is off screen
void enter_stage(Pet &d, int dir);   // jumps in from that side
void play(Pet &d, const std::string &a);
void after(Pet &d, double secs, Next fn);
// -> it played. `kind`: the reaction it belongs to (nullptr: the pet's current one, d.act)
bool sound(Pet &d, const std::string &key, const char *kind = nullptr);
void act_visit(Pet &d);
void interrupt(Pet &d);
void set_label(Pet &d, const std::string &user, const std::string &color, const std::string *rest = nullptr, double life = 4.5);
void label_size(Pet &d, double k);
void tick_motion(Pet &d, double dt);
bool run_mood(Pet &d, const std::string &kind);
bool run_alert(Pet &d, const Alert &a);
void guest_arrive(Pet &d, int dir, int i);   // a visitor jumps in from that side (i: how many came before it)
void raid_label_tick(Pet &d, double dt);     // a raid's label stays over the heads under it
void petted(Pet &d, const std::string &user, const std::string &color);
void give_ball(Pet &d, const std::string &user, const std::string &color);   // a viewer gave it a ball
// the stunts (the spin): start the next one due when it can, and run the one under way
void take_off(Pet &d);             // flies about for a while, then lands (a pet that flies)
bool can_fly(const Pet &d);         // flies, and has room over the floor to
void make_wings(Pet &d);            // graphics thread: wing_tex for fly.look, if that changed
// a character's own wings (pack.lua's fly.image), ready to draw (empty: it has none, or it won't load)
wings::Strip own_wing_strip(const Pack &P);
bool start_stunt(Pet &d);   // from react: true when one runs (it then does nothing else)
void tick_stunt(Pet &d, double dt);
void end_stunt(Pet &d);     // drops one under way (leaving the screen), with nothing left over
bool more_spin(Pet &d, const std::string &user, const std::string &color);   // another spin redeem: more spinning (false: it isn't spinning)
double ball_r(const Pet &d);                                                 // the ball's radius, on screen
class ChatSource;
bool with_chat(Pet &d, const std::function<void(ChatSource &)> &f);   // the OBSPETS Chat it uses, if it is one
extern const char *const MOOD_NAMES[];
extern const int MOOD_COUNT;

// drawing (pet-render.cpp)
extern const char *EFFECT;
void set_text(obs_source_t *src, const std::string &text, uint32_t color);
void set_text(obs_source_t *src, const std::string &text, const std::string &hex);
obs_source_t *text_source(const char *name, obs_data_t *font);
const char *text_id();
void load_yank_img(Pet &d, const std::string &b64);
void read_chat_pixels(Pet &d);   // graphics thread, in render
bool build_model(Pet &d, const Cell &cell);   // the 3D estimate of that frame (with its hat), from the sheet's pixels
Cell cell_now(const Pet &d);                  // the frame it shows right now
void free_gfx(Pet &d);

} // namespace obspet
