// When a pet acts out what a chat check found. Every check is an Auto mod check that also says the
// reaction that fits and how much it's worth (the backend's "score": 1 small, 2 clear, 3 big; 0
// none). The pet's "React at most every" setting decides: nothing until that long after the last
// reaction, then anything clear or bigger, and a small one only after twice that.
// No OBS here, so it can be checked on its own.
#pragma once

#include <string>

namespace obspet {

constexpr int MOOD_NEVER = 4;   // (no score is this high)

// since: seconds since the pet last acted a reaction out; every: its setting.
// -> the least score that is acted out now (MOOD_NEVER: none, so a check need only look for deletes)
inline int mood_bar(double since, double every)
{
	if (since < every)
		return MOOD_NEVER;
	return since < 2 * every ? 2 : 1;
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
