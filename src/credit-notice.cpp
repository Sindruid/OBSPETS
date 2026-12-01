// The credit notice (see credit-notice.hpp).
#include "credit-notice.hpp"
#include "credit-notice-logic.hpp"
#include "hub.hpp"
#include "notice-card.hpp"
#include "util.hpp"

#include <obs-frontend-api.h>
#include <util/platform.h>

#include <cstdlib>
#include <cstring>
#include <string>

namespace obspet {

namespace {

const char *FILE_NAME = "credit-notice.json";
const char *PAGE = "https://sindruid.com/streamtools/obspets#credit";
const UINT_PTR TICK = 1;
const UINT TICK_MS = 2000;
const double GRACE_S = 8;   // after OBS finished loading: let it settle, and the config arrive

HWND msg_wnd = nullptr;   // a message-only window, for the timer (on OBS's UI thread)
double started = 0;
std::string test;         // OBSPET_NOTICE_TEST
bool test_up = false, test_out = false;
double test_next = 0;

credit_notice::Seen seen;
bool loaded = false;

void load()
{
	if (loaded)
		return;
	loaded = true;
	Data d(obs_data_create_from_json_file(config_path(FILE_NAME).c_str()));
	if (!d)
		return;
	seen.account = str(d.get(), "account");
	seen.low = obs_data_get_bool(d.get(), "low_shown");
	seen.out = obs_data_get_bool(d.get(), "out_shown");
}

void save()
{
	Data d = data_new();
	obs_data_set_string(d.get(), "account", seen.account.c_str());
	obs_data_set_bool(d.get(), "low_shown", seen.low);
	obs_data_set_bool(d.get(), "out_shown", seen.out);
	os_mkdirs(config_path("").c_str());
	obs_data_save_json_safe(d.get(), config_path(FILE_NAME).c_str(), "tmp", "bak");
}

card::Content content(bool out, long long left)
{
	card::Content c;
	c.eyebrow = L"OBSPETS";
	c.action = L"Add credit";
	if (out) {
		c.tone = card::Tone::Danger;
		c.title = L"Out of credit";
		c.body = L"Your pets have stopped reacting to chat, and Auto mod is paused. Alerts and everything else still work.";
	} else {
		c.tone = card::Tone::Warn;
		c.title = L"Credit is running low";
		c.body = left > 1 ? L"About " + std::to_wstring(left) + L" chat checks left. After that, reactions to chat and Auto mod pause."
				  : L"After it runs out, reactions to chat and Auto mod pause.";
	}
	return c;
}

HWND obs_window()
{
	return (HWND)obs_frontend_get_main_window_handle();
}

bool obs_window_up(HWND w)
{
	return w && IsWindowVisible(w) && !IsIconic(w);
}

void show(bool out, long long left, const std::string &page, bool remember)
{
	std::string url = page.empty() ? PAGE : page;
	card::show(obs_window(), content(out, left), [out, url, remember](card::End e) {
		if (!test.empty())
			info("credit notice: card %s", e == card::End::Action ? "button clicked" : e == card::End::Dismissed ? "closed with its x"
						    : e == card::End::TimedOut  ? "hid itself"
										: "closed");
		if (e == card::End::Closed)
			return;   // (not by the streamer: it may show again)
		if (remember && credit_notice::mark(seen, out))
			save();
		if (e == card::End::Action)
			open_url(url);
	});
}

void tick()
{
	HWND w = obs_window();
	if (!obs_window_up(w) || now_s() - started < GRACE_S)
		return;
	if (!test.empty()) {
		// test mode: shows the card again 3 s after it ends, low and out in turn
		if (test_up && !card::showing()) {
			test_up = false;
			test_next = now_s() + 3;
			test_out = !test_out;
		}
		if (!test_up && now_s() >= test_next) {
			show(test_out, 120, "", false);
			test_up = card::showing();
			info("credit notice: test card \"%s\" %s", test_out ? "out" : "low", test_up ? "shown" : "couldn't be shown");
		}
		return;
	}
	HubStatus st = Hub::get().status();
	credit_notice::Now n;
	n.state = st.credit_state();
	n.known = st.signed_in && !n.state.empty();
	n.account = !st.login.empty() ? "twitch:" + st.login : !st.kick_login.empty() ? "kick:" + st.kick_login : "youtube:" + st.yt_login;
	n.settings_open = st.settings_open;
	n.settings_saw = st.settings_saw;
	n.uses_credit = st.pets > 0 && (st.react_on || st.automod_on);
	n.showing = card::showing();
	n.showing_out = n.showing && card::tone() == card::Tone::Danger;
	if (n.known)
		load();
	credit_notice::Step r = credit_notice::step(n, seen);
	if (r.save)
		save();
	if (r.close)
		card::close();
	if (r.show)
		show(r.show == 2, st.reactions_left(), st.credit_page, true);
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg == WM_TIMER && wp == TICK) {
		tick();
		return 0;
	}
	return DefWindowProcW(h, msg, wp, lp);
}

} // namespace

void credit_notice_start()
{
	if (msg_wnd)
		return;
	const char *t = getenv("OBSPET_NOTICE_TEST");
	test = t && (!strcmp(t, "low") || !strcmp(t, "out")) ? t : "";
	test_out = test == "out";
	HINSTANCE inst = GetModuleHandleW(nullptr);
	WNDCLASSEXW wc{sizeof(wc)};
	wc.lpfnWndProc = proc;
	wc.hInstance = inst;
	wc.lpszClassName = L"OBSPETS.CreditNotice";
	RegisterClassExW(&wc);
	msg_wnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, inst, nullptr);
	if (!msg_wnd) {
		warn("credit notice: no window (%lu)", GetLastError());
		return;
	}
	started = now_s();
	SetTimer(msg_wnd, TICK, TICK_MS, nullptr);
	if (!test.empty())
		info("credit notice: OBSPET_NOTICE_TEST=%s, showing that card in %.0f s", test.c_str(), GRACE_S);
}

void credit_notice_stop()
{
	card::shutdown();
	if (msg_wnd) {
		KillTimer(msg_wnd, TICK);
		DestroyWindow(msg_wnd);
		msg_wnd = nullptr;
		UnregisterClassW(L"OBSPETS.CreditNotice", GetModuleHandleW(nullptr));
	}
}

} // namespace obspet
