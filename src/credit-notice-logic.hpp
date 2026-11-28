// When the credit notice shows (see credit-notice.hpp), as a plain function of what's known, so
// tools/notice-preview.cpp can run it through the cases without OBS.
#pragma once

#include <string>

namespace obspet::credit_notice {

// what's been shown, for the account it's about (kept in credit-notice.json)
struct Seen {
	std::string account;
	bool low = false, out = false;
};

struct Now {
	bool known = false;          // signed in, and the credit state is known
	std::string account;         // whose it is
	std::string state;           // "ok", "low" or "out"
	bool settings_open = false;  // OBSPETS Settings is open...
	std::string settings_saw;    // ...and the state it was last given
	bool uses_credit = true;     // a pet, with React to chat or Auto mod on
	bool showing = false, showing_out = false;   // a card is up (an "out" one)
};

struct Step {
	bool close = false;   // close the card that's up (before showing another)
	int show = 0;         // 1: the "running low" card, 2: the "out" one
	bool save = false;    // `seen` changed
};

// Marks a card as seen: out covers low (no "running low" card after an "out" one).
inline bool mark(Seen &s, bool out)
{
	bool changed = !s.low || (out && !s.out);
	s.low = true;
	s.out = s.out || out;
	return changed;
}

inline Step step(const Now &n, Seen &s)
{
	Step r;
	if (!n.known) {
		r.close = n.showing;   // (signed out; what's been shown stays as it is)
		return r;
	}
	if (n.account != s.account) {
		s = {n.account, false, false};
		r.save = true;
	}
	if (n.state == "ok") {
		r.close = n.showing;
		if (s.low || s.out) {
			s.low = s.out = false;
			r.save = true;
		}
		return r;
	}
	bool out = n.state == "out";
	bool up = n.showing;
	if (up && n.showing_out != out) {
		r.close = true;   // out -> low (some came back), or low -> out (that card follows)
		up = false;
	}
	if (n.settings_open) {
		// the settings page has a banner with the same link: no card while it's open, and once
		// it's shown this state, that counts as seeing it
		r.close = r.close || up;
		if (n.settings_saw == n.state && mark(s, out))
			r.save = true;
		return r;
	}
	if (up || (out ? s.out : s.low) || !n.uses_credit)
		return r;
	r.show = out ? 2 : 1;
	return r;
}

} // namespace obspet::credit_notice
