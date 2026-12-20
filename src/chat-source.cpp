// Sintools Chat in OBSPETS (see chat-source.hpp).
#include "chat-source.hpp"
#include "hub.hpp"
#include "settings.hpp"

#include "sintools-chat/engine.hpp"
#include "sintools-chat/look.hpp"
#include "sintools-chat/mirror.hpp"
#include "sintools-chat/net.hpp"
#include "sintools-chat/pet-link.hpp"
#include "sintools-chat/util.hpp"

#include <obs-frontend-api.h>
#include <plugin-support.h>

#include <QObject>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace obspet {

const char *CHAT_SOURCE_ID = "sintools_chat";
const char *LEGACY_CHAT_ID = "obspet_chat";

bool is_chat_id(const char *id)
{
	return ov::is_chat(id);
}

// ------------------------------------------------------------------ a chat, from a pet

std::optional<ChatSource> ChatSource::from(obs_source_t *s)
{
	if (!ov::pet_link::is_chat(s))
		return std::nullopt;
	return ChatSource(s);
}

std::string ChatSource::call(const char *what, const std::string &args)
{
	return ov::pet_link::call(s_, what, args);
}

bool ChatSource::layout(long long &top, long long &h, long long &seq)
{
	Data d = data_json(call("layout", "{}"));
	if (!d || !obs_data_get_bool(d.get(), "ok"))
		return false;
	top = (long long)obs_data_get_double(d.get(), "top");
	h = (long long)obs_data_get_double(d.get(), "h");
	seq = (long long)obs_data_get_double(d.get(), "seq");
	return true;
}

std::string ChatSource::hidden()
{
	Data d = data_json(call("layout", "{}"));
	return d ? lower(str(d.get(), "hide")) : "";
}

void ChatSource::ask_yank(long long req, const std::string &msg_id, const std::string &user, bool strike)
{
	Data a = data_new();
	obs_data_set_double(a.get(), "req", (double)req);
	obs_data_set_string(a.get(), "id", msg_id.c_str());
	obs_data_set_string(a.get(), "user", user.c_str());
	obs_data_set_bool(a.get(), "strike", strike);
	call("yank", obs_data_get_json(a.get()));
}

bool ChatSource::yank_reply(long long req, YankReply &out)
{
	Data d = data_json(call("yank_reply", "{\"req\":" + std::to_string(req) + "}"));
	if (!d || !obs_data_get_bool(d.get(), "ready"))
		return false;
	out.found = obs_data_get_bool(d.get(), "found");
	out.fx = obs_data_get_double(d.get(), "fx");
	out.fy = obs_data_get_double(d.get(), "fy");
	out.page_w = obs_data_get_double(d.get(), "page_w");
	out.text = str(d.get(), "text");
	out.img = str(d.get(), "img");
	return true;
}

void ChatSource::yank_done(long long req, bool took)
{
	call("yank_done", "{\"req\":" + std::to_string(req) + ",\"took\":" + (took ? "true" : "false") + "}");
}

std::string ChatSource::add_test_line(const std::string &user, const std::string &text, const std::string &color)
{
	Data a = data_new();
	obs_data_set_string(a.get(), "user", user.c_str());
	obs_data_set_string(a.get(), "text", text.c_str());
	obs_data_set_string(a.get(), "color", color.c_str());
	Data d = data_json(call("test_line", obs_data_get_json(a.get())));
	return d ? str(d.get(), "id") : "";
}

void ChatSource::strike(const std::string &msg_id, bool hide)
{
	call("strike", "{\"id\":" + st::jstr(msg_id) + ",\"hide\":" + (hide ? "true" : "false") + "}");
}

std::string ChatSource::plugin()
{
	Data d = data_json(call("info", "{}"));
	return d ? str(d.get(), "plugin") : "";
}

std::string ChatSource::status_text()
{
	Data d = data_json(call("status", "{}"));
	return d ? str(d.get(), "text") : "";
}

void ChatSource::strike_all(const std::string &msg_id, bool hide, bool keep)
{
	if (msg_id.empty())
		return;
	ov::broadcast("strike", "{\"id\":" + st::jstr(msg_id) + ",\"hide\":" + (hide ? "true" : "false") +
					",\"keep\":" + (keep ? "true" : "false") + "}");
}

void ChatSource::checked_all(const std::vector<std::string> &msg_ids)
{
	std::string ids;
	for (auto &id : msg_ids)
		if (!id.empty())
			ids += (ids.empty() ? "" : ",") + st::jstr(id);
	if (!ids.empty())
		ov::broadcast("checked", "{\"ids\":[" + ids + "]}");
}

void ChatSource::youtube_all(const char *event, obs_data_t *payload)
{
	const char *json = payload ? obs_data_get_json(payload) : "{}";
	ov::broadcast(strcmp(event, "obspet_yt_gone") == 0	 ? "youtube_gone"
		      : strcmp(event, "obspet_yt_follow") == 0 ? "youtube_follow"
							       : "youtube",
		      json ? json : "{}");
}

// ------------------------------------------------------------------ what OBSPETS tells the engine

namespace {

QTimer *g_watch = nullptr;
std::string g_acct_sig, g_yt_sig;

// sign-ins, Kick's socket, YouTube's chat and Auto mod, as the engine's provider answers
std::string account_json(const HubStatus &st)
{
	Data o = data_new();
	auto s = [&](const char *k, const std::string &v) {
		if (!v.empty())
			obs_data_set_string(o.get(), k, v.c_str());
	};
	s("twitch_login", lower(st.login));
	s("kick_login", lower(st.kick_login));
	s("kick_key", st.kick_key);
	s("kick_cluster", st.kick_cluster);
	if (!st.kick_channel_id.empty())
		obs_data_set_int(o.get(), "kick_channel_id", std::atoll(st.kick_channel_id.c_str()));
	if (!st.kick_room.empty())
		obs_data_set_int(o.get(), "kick_chatroom_id", std::atoll(st.kick_room.c_str()));
	s("yt_login", st.yt_login);
	s("yt_name", st.yt_name);
	s("yt_state", st.youtube_chat.empty() ? std::string() : st.youtube_chat);
	if (!st.yt_login.empty()) // (new subscribers come as "youtube_follow" broadcasts too: Sintools needn't look)
		obs_data_set_bool(o.get(), "yt_follows", true);
	// "Wait for Auto mod" holds a platform's lines back only while Auto mod checks that platform
	bool running = st.automod_state == "running";
	Data am = data_new();
	obs_data_set_bool(am.get(), "twitch", running && st.twitch_live);
	obs_data_set_bool(am.get(), "kick", running && st.kick_live);
	obs_data_set_bool(am.get(), "youtube", running && st.youtube_chat == "on_air");
	obs_data_set_obj(o.get(), "automod", am.get());
	// the longest a held line waits: a little over the gap between two checks
	obs_data_set_int(o.get(), "hold_max", std::clamp<long long>(std::llround(st.ai_gap) + 10, 15, 330));
	return obs_data_get_json(o.get());
}

std::string provider(const std::string &what, const std::string &args)
{
	if (what == "account")
		return account_json(Hub::get().status());
	if (what == "badges") { // (a worker thread: Hub::chat_badges blocks)
		Data a = data_json(args);
		std::string b = Hub::get().chat_badges(a ? lower(str(a.get(), "channel")) : "");
		return b.size() > 2 ? b : "";
	}
	if (what == "youtube_recent")
		return Hub::get().youtube_recent();
	if (what == "automod_check") { // (Sintools, before it reads text out: text-to-speech)
		Data a = data_json(args);
		std::string id = a ? Hub::get().check_text(str(a.get(), "platform"), str(a.get(), "user"), str(a.get(), "text")) : "";
		return id.empty() ? "" : "{\"id\":" + st::jstr(id) + "}";
	}
	// one sign-in for both plugins (Sintools asks: never on OBS's UI thread)
	if (what == "signins")
		return Hub::get().signins_json();
	if (what == "token")
		return Hub::get().lend_json(args);
	if (what == "signin") {
		Data a = data_json(args);
		if (a && str(a.get(), "do") == "sign_out")
			Hub::get().sign_out_lent(str(a.get(), "platform"));
		return "{\"ok\":true}";
	}
	return "";
}

// The hub changes its sign-ins and YouTube's state on its own threads: a look every second tells
// the chats when something they use changed.
void watch()
{
	HubStatus st = Hub::get().status();
	std::string a = account_json(st);
	if (a != g_acct_sig) {
		bool first = g_acct_sig.empty();
		g_acct_sig = a;
		if (!first)
			ov::engine_account_changed();
	}
	std::string y = st.youtube_chat + "|" + st.yt_login;
	if (y != g_yt_sig) {
		g_yt_sig = y;
		ov::broadcast("youtube_state", "{}");
	}
}

// the settings page, on the first Sintools Chat's Style & Text (or the first source)
void open_look_settings()
{
	std::string name;
	obs_enum_sources(
		[](void *p, obs_source_t *s) {
			if (!ov::pet_link::is_chat(s))
				return true;
			const char *n = obs_source_get_name(s);
			*static_cast<std::string *>(p) = n ? n : "";
			return false;
		},
		&name);
	open_settings(name.empty() ? "" : "chat", name, "text");
}

} // namespace

void register_chat_source()
{
	st::net_init(); // (the engine's own HTTP: emotes, badges, history)
	ov::EngineHost h;
	h.plugin = "obspet";
	h.provider = provider;
	h.owns_async = true;
	h.open_look_settings = open_look_settings;
	h.look_settings_name = "OBSPETS Settings (Tools → OBSPETS: Settings)";
	ov::engine_load(std::move(h));
	// the old browser OBSPETS Chat: hidden from Add Source, drawn by the engine now
	ov::engine_register(LEGACY_CHAT_ID, "OBSPETS Chat (old)", true, true);
	ov::mirror::load("obspet"); // (your pets and chat on your screen: OBSPETS runs it only without Sintools)
}

void chat_post_load()
{
	ov::mirror::post_load(); // (Sintools runs it when it's installed: it started at load)
	// One Sintools Chat in Add Source: Sintools' when it's installed (it registered at load)
	if (ov::engine_type_registered(CHAT_SOURCE_ID)) {
		obs_log(LOG_INFO, "Sintools Chat comes from Sintools");
		return;
	}
	ov::engine_register(CHAT_SOURCE_ID, "Sintools Chat (OBSPETS)", false, false);
	// OBS 32+ files a source type under its plugin only while obs_module_load runs. This one
	// registers later, so OBS would find no plugin for it, call it missing and draw its name red
	// in Sources: file it under OBSPETS by hand. (We build against older headers: looked up at run time.)
	using AddSource = void (*)(obs_module_t *, const char *);
	HMODULE obs = GetModuleHandleW(L"obs.dll");
	if (auto add = obs ? reinterpret_cast<AddSource>(GetProcAddress(obs, "obs_module_add_source")) : nullptr)
		add(obs_current_module(), CHAT_SOURCE_ID);
}

void chat_loaded()
{
	ov::engine_loaded();
	ov::mirror::loaded();
	if (!g_watch) {
		g_watch = new QTimer();
		g_watch->setInterval(1000);
		QObject::connect(g_watch, &QTimer::timeout, watch);
		g_watch->start();
		watch();
	}
}

void chat_exit()
{
	delete g_watch;
	g_watch = nullptr;
	ov::mirror::exit();
	ov::engine_exit();
	st::net_abort();
}

void chat_unload()
{
	chat_exit();
	ov::mirror::unload();
	ov::engine_unload();
	st::net_shutdown();
}

std::string chat_look_state()
{
	return "{\"look\":" + ov::shared_look_json() + ",\"shared\":" +
	       st::jstr(ov::other_loaded() ? ov::other_title() : std::string()) + "}";
}

} // namespace obspet
