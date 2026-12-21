#include "reward-plan.hpp"

#include <algorithm>
#include <cctype>

namespace rewards {
namespace {

std::string low(std::string s)
{
	for (char &c : s)
		c = (char)std::tolower((unsigned char)c);
	return s;
}

std::string trimmed(const std::string &s)
{
	size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
	return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool has(const std::vector<std::string> &v, const std::string &id)
{
	return std::find(v.begin(), v.end(), id) != v.end();
}

} // namespace

bool same(const std::string &a, const std::string &b)
{
	return low(trimmed(a)) == low(trimmed(b));
}

std::string fill(const std::string &tmpl, const std::string &name)
{
	std::string s = tmpl;
	for (size_t at; (at = s.find("{name}")) != std::string::npos;)
		s.replace(at, 6, name);
	s = trimmed(s);
	if (!s.empty() && trimmed(tmpl).rfind("{name}", 0) == 0)
		s[0] = (char)std::toupper((unsigned char)s[0]);
	return s;
}

bool fits(const std::string &title, const std::string &tmpl)
{
	std::string t = low(trimmed(title)), p = low(trimmed(tmpl));
	size_t at = p.find("{name}");
	if (at == std::string::npos)
		return t == p;
	std::string pre = p.substr(0, at), post = p.substr(at + 6);
	return t.size() > pre.size() + post.size() && t.compare(0, pre.size(), pre) == 0 &&
	       t.compare(t.size() - post.size(), post.size(), post) == 0;
}

Plan plan(const Want &w, const std::vector<Have> &have)
{
	Plan p;
	auto found = [&](const Have &h, Act keep_or_rename) {
		p.id = h.id;
		p.from = h.title;
		p.act = same(h.title, w.title) ? Act::Keep : keep_or_rename;
		return p;
	};
	// 1. the one this OBS made or found before, wherever its title is now
	if (!w.stored_id.empty())
		for (const Have &h : have)
			if (h.id == w.stored_id)
				return found(h, Act::Rename);
	// 2. one with the title wanted already (Twitch has no two with one title)
	for (const Have &h : have)
		if (!has(w.taken, h.id) && same(h.title, w.title))
			return found(h, Act::Keep);
	// 3. the one reward that can only be the kind's
	std::vector<const Have *> maybe, known_ones;
	for (const Have &h : have) {
		if (has(w.taken, h.id))
			continue;
		bool known = std::any_of(w.known.begin(), w.known.end(), [&](const std::string &t) { return same(t, h.title); });
		bool mine = w.can_tell_ours ? h.ours : same(h.color, w.color);
		if (mine && (known || fits(h.title, w.tmpl)))
			maybe.push_back(&h);
		if (mine && known)
			known_ones.push_back(&h);
	}
	if (maybe.size() > 1 && known_ones.size() == 1) // (a title this OBS gave it beats one that only fits)
		return found(*known_ones[0], Act::Rename);
	if (maybe.size() == 1)
		return found(*maybe[0], Act::Rename);
	if (maybe.size() > 1) {
		p.act = Act::Conflict;
		for (const Have *h : maybe) {
			p.candidates.push_back(h->title);
			p.ids.push_back(h->id);
		}
		return p;
	}
	p.act = Act::Create;
	return p;
}

} // namespace rewards
