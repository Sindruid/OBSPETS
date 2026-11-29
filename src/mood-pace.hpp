// How loud a chat reaction is. Every check is an Auto mod check that also says the reaction that
// fits and how much it's worth (the backend's "score": 1 small, 2 clear, 3 big; 0 none). A pet
// acts every one out, but a busy chat can keep it reacting every few seconds, and that many sounds
// get tiring. So the Pet's "Sounds from chat reactions at most every" decides which ones are heard: a big moment
// always, a clear one once that long has passed since the last chat reaction that was heard, a
// small one after twice that. Alerts, channel points and Auto mod's rips aren't held back.
// No OBS here, so it can be checked on its own.
#pragma once

#include <string>

namespace obspet {

// score: what the AI made of it (3 or more: always heard); since: seconds since a chat reaction of
// this source was last heard; every: its setting (0: every chat reaction is heard).
inline bool mood_heard(int score, double since, double every)
{
	if (every <= 0 || score >= 3)
		return true;
	return since >= (score >= 2 ? every : 2 * every);
}

// The score in a backend's answer (-1: it didn't send one, as older sites don't): those count as clear.
inline int mood_score(const std::string &kind, long long sent)
{
	if (kind.empty() || kind == "none")
		return 0;
	if (sent < 0)
		return 2;
	return sent < 1 ? 1 : sent > 3 ? 3 : (int)sent;
}

} // namespace obspet
