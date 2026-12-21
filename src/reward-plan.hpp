// The channel-point rewards: which reward on the platform is a kind's (REWARD_KINDS), and what to do
// so it has the title it should, without ever making a second one. Plain functions (no OBS, no
// network): hub.cpp lists the platform's rewards, asks plan_reward, and does what it says.
//
// A kind's reward is the one whose id this OBS stored when it made or found it. Without one (an
// install from before ids were kept, or the reward was deleted), it's the reward with the title
// wanted, else the one reward that can only be the kind's: made by OBSPETS (Twitch says which) or in
// the kind's color (Kick), with a title this OBS used before or the kind's title with any name in it
// ("Pet Yuki" for "Pet {name}"). Two such rewards: nothing is guessed (Conflict).
#pragma once

#include <string>
#include <vector>

namespace rewards {

struct Have {                 // a reward on the platform
	std::string id, title, color;
	bool ours = false;    // made by OBSPETS (Twitch's only_manageable_rewards); Kick can't say
};

enum class Act {
	Keep,    // it's there with the title wanted
	Rename,  // it's there (`id`), with another title (`from`): give it the one wanted
	Create,  // there's none: make it (only when the streamer asks)
	Conflict // more than one could be it (`candidates`): the streamer picks, by deleting the others
};

struct Plan {
	Act act = Act::Create;
	std::string id, from;                 // the reward, and its title now
	std::vector<std::string> candidates;  // Conflict: their titles
	std::vector<std::string> ids;         // Conflict: their ids (redeems of any still reach the pets)
};

struct Want {
	std::string title;                 // the title it should have now
	std::string tmpl;                  // the kind's title with "{name}" ("Pet {name}")
	std::string color;                 // the kind's color ("#C42A1F")
	std::string stored_id;             // the id this OBS keeps for it on this channel ("" = none)
	std::vector<std::string> known;    // titles this OBS gave it before
	std::vector<std::string> taken;    // ids that are other kinds' (never this one's)
	bool can_tell_ours = true;         // the platform says which rewards OBSPETS made (Twitch)
};

Plan plan(const Want &w, const std::vector<Have> &have);

// "Pet {name}" with a name in: "Pet Yuki". At the start, "a pet" becomes "A pet" ("A pet goes OIIA").
std::string fill(const std::string &tmpl, const std::string &name);
// Whether `title` is `tmpl` with some name in it (any case): "Pet Yuki" fits "Pet {name}". A
// template without "{name}" fits only itself.
bool fits(const std::string &title, const std::string &tmpl);
// the same title, as Twitch compares them (case and spaces round it don't count)
bool same(const std::string &a, const std::string &b);

} // namespace rewards
