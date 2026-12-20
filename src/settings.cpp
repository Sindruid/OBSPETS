// The settings page's side in the plugin (see settings.hpp). Serves live state for every OBSPETS
// and OBSPETS Chat source, applies partial updates through obs_source_update(), lists installed
// fonts, and runs source/account actions from the browser.
#include "settings.hpp"
#include "chat-source.hpp"
#include "sintools-chat/engine.hpp"
#include "sintools-chat/look.hpp"
#include "sintools-chat/mirror.hpp"

#include <QByteArray>
#include "hub.hpp"
#include "pack.hpp"
#include "pet.hpp"
#include "util.hpp"

#include <obs-frontend-api.h>
#include <util/platform.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shobjidl.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <regex>
#include <tuple>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace obspet {

namespace {

std::string jstr(const std::string &s)
{
	std::string o = "\"";
	for (unsigned char c : s) {
		switch (c) {
		case '"':
			o += "\\\"";
			break;
		case '\\':
			o += "\\\\";
			break;
		case '\n':
			o += "\\n";
			break;
		case '\r':
			o += "\\r";
			break;
		case '\t':
			o += "\\t";
			break;
		default:
			if (c < 0x20) {
				char b[8];
				snprintf(b, sizeof b, "\\u%04x", c);
				o += b;
			} else {
				o += (char)c;
			}
		}
	}
	return o + "\"";
}

// {"angry":"Angry",...}: the reactions this character can't do, and the animations they need
static std::string cant_json(const Pack *P)
{
	std::string o = "{";
	if (P)
		for (int i = 0; i < NREACT_NEEDS; i++) {
			std::string need = P->lacks(REACT_NEEDS[i].reaction);
			if (!need.empty())
				o += (o.size() > 1 ? "," : "") + jstr(REACT_NEEDS[i].reaction) + ":" + jstr(need);
		}
	return o + "}";
}

std::string url_encode(const std::string &s)
{
	std::string out;
	char hex[4];
	for (unsigned char c : s) {
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
			out += (char)c;
		} else {
			snprintf(hex, sizeof hex, "%%%02X", c);
			out += hex;
		}
	}
	return out;
}

HttpResp json_resp(const std::string &body, int status = 200)
{
	HttpResp r;
	r.status = status;
	r.body = body;
	return r;
}

HttpResp fail(int status, const std::string &why)
{
	return json_resp("{\"error\":" + jstr(why) + "}", status);
}

const char *reward_str(Reward r)
{
	switch (r) {
	case Reward::Checking:
		return "checking";
	case Reward::Missing:
		return "missing";
	case Reward::There:
		return "there";
	case Reward::Made:
		return "made";
	case Reward::NotAllowed:
		return "not_allowed";
	case Reward::Failed:
		return "failed";
	default:
		return "unknown";
	}
}

const char *chat_kind_str(ChatKind k)
{
	switch (k) {
	case ChatKind::Ours:
		return "ours";
	case ChatKind::Other:
		return "other";
	default:
		return "none";
	}
}

bool good_test(const std::string &t)
{
	static const std::regex re("^(follow|sub|pet|toy|spin|fly|gift:[0-9]{1,3}|bits:[0-9]{1,6}|raid:[0-9]{1,5}|mood:[a-z_]{1,20})$");
	return std::regex_match(t, re);
}

// Runs `fn` on OBS's UI thread and waits up to 3 s, aborting promptly if the server is stopping
// (so obs_module_unload on the UI thread can never deadlock waiting for a request thread).
bool run_on_ui(std::function<void()> fn)
{
	if (chat_server::is_stopping())
		return false;
	struct State {
		std::mutex mu;
		std::condition_variable cv;
		bool done = false;
		std::function<void()> fn;
	};
	auto st = std::make_shared<State>();
	st->fn = std::move(fn);
	auto *heap = new std::shared_ptr<State>(st);
	obs_queue_task(
		OBS_TASK_UI,
		[](void *p) {
			auto *hp = static_cast<std::shared_ptr<State> *>(p);
			std::shared_ptr<State> s = std::move(*hp);
			delete hp;
			s->fn();
			{
				std::lock_guard<std::mutex> g(s->mu);
				s->done = true;
			}
			s->cv.notify_all();
		},
		heap, false);
	std::unique_lock<std::mutex> lk(st->mu);
	for (int i = 0; i < 30; i++) {
		if (st->cv.wait_for(lk, std::chrono::milliseconds(100), [&] { return st->done; }))
			return true;
		if (chat_server::is_stopping())
			return false;
	}
	return st->done;
}

std::string narrow(const wchar_t *w)
{
	if (!w || !*w)
		return "";
	int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
	if (n <= 1)
		return "";
	std::string out(n - 1, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n, nullptr, nullptr);
	return out;
}

// Installed font family names, cached once per run.
const std::vector<std::string> &system_fonts()
{
	static std::once_flag once;
	static std::vector<std::string> fonts;
	std::call_once(once, [] {
		std::set<std::string> seen;
		HDC hdc = GetDC(nullptr);
		if (hdc) {
			LOGFONTW lf{};
			lf.lfCharSet = DEFAULT_CHARSET;
			EnumFontFamiliesExW(
				hdc, &lf,
				[](const LOGFONTW *f, const TEXTMETRICW *, DWORD, LPARAM lp) -> int {
					if (f && f->lfFaceName[0] && f->lfFaceName[0] != L'@')
						static_cast<std::set<std::string> *>(reinterpret_cast<void *>(lp))->insert(narrow(f->lfFaceName));
					return 1;
				},
				reinterpret_cast<LPARAM>(&seen), 0);
			ReleaseDC(nullptr, hdc);
		}
		fonts.assign(seen.begin(), seen.end());
		std::sort(fonts.begin(), fonts.end(), [](const std::string &a, const std::string &b) { return lower(a) < lower(b); });
	});
	return fonts;
}

// Native Windows folder picker on a short-lived STA thread.
bool pick_folder_dialog(std::string &out_path)
{
	bool picked = false;
	std::thread t([&] {
		if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
			return;
		IFileOpenDialog *dlg = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg))) && dlg) {
			DWORD opts = 0;
			if (SUCCEEDED(dlg->GetOptions(&opts)))
				dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
			dlg->SetTitle(L"Choose a character folder");
			if (SUCCEEDED(dlg->Show(nullptr))) {
				IShellItem *item = nullptr;
				if (SUCCEEDED(dlg->GetResult(&item)) && item) {
					PWSTR p = nullptr;
					if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
						out_path = narrow(p);
						picked = true;
						CoTaskMemFree(p);
					}
					item->Release();
				}
			}
			dlg->Release();
		}
		CoUninitialize();
	});
	t.join();
	return picked;
}

std::vector<std::string> read_avoid_items(obs_data_t *s)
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

// Auto mod's state, counts and record (HubStatus), as fields of an object (no braces)
std::string automod_fields(const HubStatus &st)
{
	std::string o = "\"automod_state\":" + jstr(st.automod_state);
	o += ",\"automod_detail\":" + jstr(st.automod_detail);
	o += ",\"automod_ago\":" + std::to_string((long long)std::floor(st.automod_ago));
	o += ",\"automod_checked\":" + std::to_string(st.automod_checked);
	o += ",\"automod_deleted\":" + std::to_string(st.automod_deleted);
	o += ",\"automod_failed\":" + std::to_string(st.automod_failed);
	o += ",\"automod_missed\":" + std::to_string(st.automod_missed);
	o += ",\"automod_log\":[";
	for (size_t i = 0; i < st.automod_log.size(); i++) {
		const AutomodEntry &e = st.automod_log[i];
		o += i ? ",{" : "{";
		o += "\"at\":" + std::to_string((long long)e.at);
		o += ",\"platform\":" + jstr(e.platform);
		o += ",\"user\":" + jstr(e.user);
		o += ",\"text\":" + jstr(e.text);
		o += ",\"state\":" + std::to_string(e.state);
		o += ",\"error\":" + jstr(e.error) + "}";
	}
	return o + "]";
}

std::string account_json(const HubStatus &st)
{
	std::string o = "{";
	o += "\"signed_in\":" + std::string(st.signed_in ? "true" : "false");
	o += ",\"linking\":" + std::string(st.linking ? "true" : "false");
	o += ",\"link_platform\":" + jstr(st.link_platform);
	o += ",\"link_direct\":" + std::string(st.link_direct ? "true" : "false");
	o += ",\"login\":" + jstr(st.login);
	o += ",\"kick_login\":" + jstr(st.kick_login);
	o += ",\"twitch_live\":" + std::string(st.twitch_live ? "true" : "false");
	o += ",\"kick_live\":" + std::string(st.kick_live ? "true" : "false");
	o += ",\"yt_login\":" + jstr(st.yt_login);
	o += ",\"yt_name\":" + jstr(st.yt_name);
	o += ",\"youtube_live\":" + std::string(st.youtube_live ? "true" : "false");
	o += ",\"youtube_chat\":" + jstr(st.youtube_chat);
	o += ",\"youtube_missing\":" + jstr(st.youtube_missing);
	o += ",\"code\":" + jstr(st.code);
	o += ",\"link_url\":" + jstr(st.link_url);
	o += ",\"message\":" + jstr(st.message);
	o += ",\"twitch_missing\":" + jstr(st.twitch_missing);
	o += ",\"kick_missing\":" + jstr(st.kick_missing);
	// one sign-in for both plugins: lent by Sintools / Sintools' that OBSPETS can't use yet / a sign-in here is for Sintools too
	o += ",\"twitch_shared\":" + std::string(st.twitch_shared ? "true" : "false");
	o += ",\"kick_shared\":" + std::string(st.kick_shared ? "true" : "false");
	o += ",\"youtube_shared\":" + std::string(st.youtube_shared ? "true" : "false");
	o += ",\"twitch_theirs\":" + jstr(st.twitch_theirs);
	o += ",\"kick_theirs\":" + jstr(st.kick_theirs);
	o += ",\"youtube_theirs\":" + jstr(st.youtube_theirs);
	o += ",\"both\":" + std::string(st.both ? "true" : "false");
	o += ",\"moods_server_on\":" + std::string(st.moods_server_on ? "true" : "false");
	o += ",\"mood_note\":" + jstr(st.mood_note);
	// the channel-point rewards by kind (REWARD_KINDS): each one's title and state on each platform
	o += ",\"rewards\":{";
	bool first = true;
	for (const RewardKind &rk : REWARD_KINDS) {
		const char *kind = rk.kind;
		auto it = st.rewards.find(kind);
		RewardStatus r = it != st.rewards.end() ? it->second : RewardStatus();
		o += (first ? "" : ",") + jstr(kind) + ":{\"title\":" + jstr(r.title) + ",\"twitch\":" + jstr(reward_str(r.twitch)) +
		     ",\"twitch_msg\":" + jstr(r.twitch_msg) + ",\"kick\":" + jstr(reward_str(r.kick)) +
		     ",\"kick_msg\":" + jstr(r.kick_msg) + ",\"twitch_img\":" + jstr(r.twitch_look.img) +
		     ",\"twitch_custom\":" + (r.twitch_look.custom ? "true" : "false") +
		     ",\"twitch_color\":" + jstr(r.twitch_look.color) +
		     ",\"twitch_cost\":" + std::to_string(r.twitch_look.cost) + ",\"kick_cost\":" + std::to_string(r.kick_look.cost) + "}";
		first = false;
	}
	o += "}";
	o += std::string(",\"automod_on\":") + (st.automod_on ? "true" : "false");
	o += ",\"automod\":[";
	for (size_t i = 0; i < st.automod.size(); i++)
		o += (i ? "," : "") + jstr(st.automod[i]);
	o += "]";
	o += ",\"ai_gap\":" + std::to_string((int)std::lround(st.ai_gap));
	o += std::string(",\"react_on\":") + (st.react_on ? "true" : "false");
	o += ",\"daily_cap\":" + std::to_string(st.daily_cap);
	// the account's credit (-1 = not known yet), how far it goes, and where to add some
	o += ",\"credit_micro\":" + std::to_string(st.credit_micro);
	o += ",\"credit_state\":" + jstr(st.credit_state());
	o += ",\"reactions_left\":" + std::to_string(st.reactions_left());
	o += ",\"credit_page\":" + jstr(st.credit_page);
	o += "," + automod_fields(st);
	return o + "}";
}

HttpResp handle_state(const HttpReq &r)
{
	bool do_check = r.q("check") == "1";
	Hub::get().settings_seen();
	HubStatus st = Hub::get().status();

	std::string sources_json = "[";
	std::string pics_json = "[";
	std::map<std::string, std::string> first_reward;   // by kind: the first pet's titles (the ones looked for)

	bool ok = run_on_ui([&] {
		struct Pic {
			std::string name;
			bool is_chat = false;
		};
		struct SrcInfo {
			std::string kind, name, settings_json, meta_json;
			bool active = false;
		};
		std::vector<Pic> pics;
		std::vector<SrcInfo> srcs;

		struct Ctx {
			std::vector<Pic> *pics;
			std::vector<SrcInfo> *srcs;
			std::map<std::string, std::string> *first_reward;
		} ctx{&pics, &srcs, &first_reward};

		obs_enum_sources(
			[](void *p, obs_source_t *s) {
				auto *c = static_cast<Ctx *>(p);
				const char *raw_name = obs_source_get_name(s);
				if (!raw_name || !*raw_name)
					return true;
				std::string name = raw_name;
				const char *id = obs_source_get_unversioned_id(s);
				bool is_pet = id && strcmp(id, PET_SOURCE_ID) == 0;
				bool is_chat = is_chat_id(id);
				if ((obs_source_get_output_flags(s) & OBS_SOURCE_VIDEO) && !is_pet)
					c->pics->push_back({name, is_chat});

				if (is_pet) {
					PetSource *pet = PetSource::from(s);
					Data cfg(obs_source_get_settings(s));
					const char *sj = cfg ? obs_data_get_json_with_defaults(cfg.get()) : nullptr;

					PackPtr P;
					std::string pack_err, auto_chat, auto_alert;
					bool moved = false;
					if (pet) {
						std::lock_guard<std::mutex> g(pet->mu_);
						P = pet->ui.pack;
						pack_err = pet->ui.pack_err;
						auto_chat = pet->ui.auto_chat;
						auto_alert = pet->ui.auto_alert;
						moved = pet->ui.moved;
					}
					std::string chat_name;
					ChatKind ck = pet_chat_kind(pet, cfg.get(), chat_name);
					std::string eff_name = pet_name_now(pet, cfg.get());
					// each reward's title now ("reward_now", "toy_reward_now", ...: its key + "_now")
					std::string rew_meta;
					for (const RewardKind &rk : REWARD_KINDS) {
						std::string title = pet_reward_now(pet, cfg.get(), rk.kind);
						if (!c->first_reward->count(rk.kind) && !title.empty())
							(*c->first_reward)[rk.kind] = title;
						rew_meta += ",\"" + std::string(rk.key) + "_now\":" + jstr(title);
					}

					auto avoids = read_avoid_items(cfg.get());
					std::string avoid_arr = "[";
					for (size_t i = 0; i < avoids.size(); i++)
						avoid_arr += (i ? "," : "") + jstr(avoids[i]);
					avoid_arr += "]";

					std::string meta = "{";
					meta += "\"pack_ok\":" + std::string(P ? "true" : "false");
					meta += ",\"pack_id\":" + jstr(P ? P->id : "");
					meta += ",\"pack_name\":" + jstr(P ? P->name : "");
					meta += ",\"pack_err\":" + jstr(pack_err);
					meta += ",\"pack_status\":" + jstr(pet ? pet->pack_status() : "");
					meta += ",\"pack_cant\":" + cant_json(P.get());
					meta += ",\"pack_has_sounds\":" + std::string(P && P->nsounds > 0 ? "true" : "false");
					meta += ",\"auto_chat\":" + jstr(auto_chat);
					meta += ",\"auto_alert\":" + jstr(auto_alert);
					meta += ",\"moved\":" + std::string(moved ? "true" : "false");
					meta += ",\"chat_kind\":" + jstr(chat_kind_str(ck));
					meta += ",\"chat_name\":" + jstr(chat_name);
					meta += ",\"effective_name\":" + jstr(eff_name);
					meta += rew_meta;
					meta += ",\"avoid_items\":" + avoid_arr;
					meta += "}";
					c->srcs->push_back({"pet", name, sj ? sj : "{}", meta, obs_source_active(s)});
				} else if (is_chat) {
					auto chat = ChatSource::from(s);
					Data cfg(obs_source_get_settings(s));
					const char *sj = cfg ? obs_data_get_json_with_defaults(cfg.get()) : nullptr;
					std::string meta = "{";
					meta += "\"status\":" + jstr(chat ? chat->status_text() : "");
					meta += ",\"follow\":" + std::string(cfg && obs_data_get_bool(cfg.get(), "follow") ? "true" : "false");
					meta += ",\"legacy\":" + std::string(id && strcmp(id, LEGACY_CHAT_ID) == 0 ? "true" : "false");
					meta += ",\"plugin\":" + jstr(chat ? chat->plugin() : std::string());
					meta += "}";
					c->srcs->push_back({"chat", name, sj ? sj : "{}", meta, obs_source_active(s)});
				}
				return true;
			},
			&ctx);

		std::sort(pics.begin(), pics.end(), [](const Pic &a, const Pic &b) { return lower(a.name) < lower(b.name); });
		// Pets first, then Chats, sorted by name within each kind
		std::sort(srcs.begin(), srcs.end(), [](const SrcInfo &a, const SrcInfo &b) {
			if (a.kind != b.kind)
				return a.kind == "pet";
			return lower(a.name) < lower(b.name);
		});

		for (size_t i = 0; i < srcs.size(); i++) {
			auto &it = srcs[i];
			sources_json += (i ? "," : "") + std::string("{\"kind\":") + jstr(it.kind) + ",\"name\":" + jstr(it.name) +
					",\"active\":" + (it.active ? "true" : "false") + ",\"settings\":" + it.settings_json +
					",\"meta\":" + it.meta_json + "}";
		}
		sources_json += "]";

		for (size_t i = 0; i < pics.size(); i++) {
			pics_json += (i ? "," : "") + std::string("{\"name\":") + jstr(pics[i].name) +
				     ",\"is_obspet_chat\":" + (pics[i].is_chat ? "true" : "false") + "}";
		}
		pics_json += "]";
	});

	if (!ok)
		return fail(503, "OBS is busy or closing");

	if (do_check && st.signed_in && !st.linking)
		for (auto &[kind, title] : first_reward)
			Hub::get().check_reward(kind, title);

	auto packs = list_packs();
	std::string packs_json = "[";
	for (size_t i = 0; i < packs.size(); i++) {
		std::string err;
		auto P = load_pack(packs[i].path, err);
		std::string name = P ? P->name : packs[i].id;
		packs_json += (i ? "," : "") + std::string("{\"id\":") + jstr(packs[i].id) + ",\"name\":" + jstr(name) +
			      ",\"user\":" + (packs[i].user ? "true" : "false") + ",\"ok\":" + (P ? "true" : "false") +
			      ",\"nsounds\":" + std::to_string(P ? P->nsounds : 0) + ",\"hat\":" + (P && !P->hat.image.empty() ? "true" : "false") +
			      ",\"cant\":" + cant_json(P.get()) + ",\"fly\":" + (P ? fly_json(*P) : std::string("null")) +
			      ",\"move\":" + (P ? move_json(*P) : std::string("null")) + "}";
	}
	packs_json += "]";

	std::string o = "{";
	o += "\"version\":" + jstr(PLUGIN_VERSION);
	o += ",\"backend\":" + jstr(Hub::backend());
	o += std::string(",\"no_echo\":") + (obs_prevents_monitoring_echo() ? "true" : "false");
	// where "you" hear the pet, and whether Desktop Audio records that too (then the stream does)
	o += ",\"monitor\":{\"device\":" + jstr(monitor_device_name()) + ",\"capture\":" + jstr(monitor_capture_name()) +
	     ",\"echo\":" + (monitor_reaches_stream() ? "true" : "false") + "}";
	o += ",\"default_bots\":" + jstr(DEFAULT_BOTS);
	o += ",\"chat_look\":" + chat_look_state();   // (Sintools Chat's shared look, and who shares it)
	o += ",\"account\":" + account_json(st);
	o += ",\"sources\":" + sources_json;
	o += ",\"picture_sources\":" + pics_json;
	o += ",\"packs\":" + packs_json;
	o += "}";
	return json_resp(o);
}

// A flying pet's wings, drawn by the plugin (wings.hpp), for the previews on the settings page and in
// Characters: ?style=dragon&color=7db4de&edge=auto&span=24, or ?style=own&pack=<id> for a character's
// own drawing -> {"fw","fh","rx","ry","n","flaps","glide","fold1","fold2","glides","w","h","rgba": base64}
static HttpResp handle_wings(const HttpReq &r)
{
	wings::Look L;
	wings::Strip own;
	bool is_own = r.q("style") == "own";
	if (is_own) {
		for (auto &e : list_packs()) {
			if (e.id != r.q("pack"))
				continue;
			std::string err;
			auto P = load_pack(e.path, err);
			if (P && !P->fly.image.empty())
				own = own_wing_strip(*P);
			break;
		}
	}
	L.style = wings::style_of(r.q("style"));
	auto hex = [](std::string h, uint32_t &out) {
		if (!h.empty() && h[0] == '#')
			h = h.substr(1);
		if (h.size() != 6 || h.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
			return false;
		out = (uint32_t)std::stoul(h, nullptr, 16);
		return true;
	};
	if (!hex(r.q("color"), L.color))
		L.color = wings::default_color(L.style);
	L.edge_auto = !hex(r.q("edge"), L.edge);
	double span = atof(r.q("span").c_str());
	L.span = std::clamp(std::isfinite(span) ? std::round(span) : 24.0, 6.0, 140.0);
	wings::Strip st = is_own ? own : wings::make(L);
	if (st.empty())
		return json_resp("{\"n\":0}");
	static const char *B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	const auto &px = st.img.px;
	std::string b64;
	b64.reserve((px.size() + 2) / 3 * 4);
	for (size_t i = 0; i < px.size(); i += 3) {
		uint32_t v = (uint32_t)px[i] << 16 | (i + 1 < px.size() ? (uint32_t)px[i + 1] << 8 : 0) | (i + 2 < px.size() ? px[i + 2] : 0);
		b64 += B64[(v >> 18) & 63];
		b64 += B64[(v >> 12) & 63];
		b64 += i + 1 < px.size() ? B64[(v >> 6) & 63] : '=';
		b64 += i + 2 < px.size() ? B64[v & 63] : '=';
	}
	char head[320];
	snprintf(head, sizeof head,
		 "{\"fw\":%d,\"fh\":%d,\"rx\":%g,\"ry\":%g,\"n\":%d,\"flaps\":%d,\"glide\":%d,\"fold1\":%d,\"fold2\":%d,\"glides\":%s,"
		 "\"w\":%d,\"h\":%d,\"rgba\":\"",
		 st.fw, st.fh, st.rx, st.ry, st.n, st.flaps, st.glide, st.fold1, st.fold2, st.can_glide ? "true" : "false", st.img.w, st.img.h);
	return json_resp(head + b64 + "\"}");
}

HttpResp handle_fonts()
{
	const auto &fonts = system_fonts();
	std::string o = "{\"fonts\":[";
	for (size_t i = 0; i < fonts.size(); i++)
		o += (i ? "," : "") + jstr(fonts[i]);
	o += "]}";
	return json_resp(o);
}

HttpResp handle_update(const HttpReq &r)
{
	std::string name = r.q("name");
	if (name.empty())
		return fail(400, "missing source name");
	Data patch = data_json(r.body);
	if (!patch)
		return fail(400, "invalid json");

	std::string err, renamed;
	std::vector<std::pair<std::string, std::string>> checks;   // {kind, title}: rewards to look for again
	std::vector<std::tuple<std::string, std::string, long long>> new_costs;   // {kind, title, cost}: prices changed
	bool ok = run_on_ui([&] {
		SourceRef src(obs_get_source_by_name(name.c_str()));
		if (!src) {
			err = "source not found";
			return;
		}
		PetSource *pet = PetSource::from(src.get());
		auto chat = ChatSource::from(src.get());
		if (!pet && !chat) {
			err = "not an OBSPETS source";
			return;
		}
		if (pet) {
			// Sanitize avoid_list and clear legacy comma-separated "avoid" when updated
			if (obs_data_has_user_value(patch.get(), "avoid_list")) {
				obs_data_array_t *in = obs_data_get_array(patch.get(), "avoid_list");
				obs_data_array_t *out = obs_data_array_create();
				std::set<std::string> seen;
				for (size_t i = 0; in && i < obs_data_array_count(in); i++) {
					obs_data_t *it = obs_data_array_item(in, i);
					std::string val = trim(str(it, "value"));
					obs_data_release(it);
					if (!val.empty() && seen.insert(val).second) {
						Data row = data_new();
						obs_data_set_string(row.get(), "value", val.c_str());
						obs_data_array_push_back(out, row.get());
					}
				}
				obs_data_array_release(in);
				obs_data_set_array(patch.get(), "avoid_list", out);
				obs_data_array_release(out);
				obs_data_set_string(patch.get(), "avoid", "");
			}

			// Smart pet 1 rename when switching character (if name wasn't customized)
			if (obs_data_has_user_value(patch.get(), "pack") && !obs_data_has_user_value(patch.get(), "name")) {
				Data cur(obs_source_get_settings(src.get()));
				std::string pdir = obs_data_has_user_value(patch.get(), "pack_dir") ? trim(str(patch.get(), "pack_dir"))
												    : trim(str(cur.get(), "pack_dir"));
				if (pdir.empty()) {
					std::string old_name, cur_id;
					{
						std::lock_guard<std::mutex> g(pet->mu_);
						old_name = pet->ui.pack ? pet->ui.pack->name : "";
						cur_id = pet->ui.pack ? pet->ui.pack->id : "";
					}
					std::string nm = trim(str(cur.get(), "name"));
					std::string new_id = str(patch.get(), "pack");
					if (!new_id.empty() && new_id != cur_id && (nm.empty() || nm == old_name)) {
						std::string want = pet_pack_name(new_id);
						if (want != nm) {
							obs_data_set_string(patch.get(), "name", want.c_str());
							renamed = want;
						}
					}
				}
			}

			bool named = obs_data_has_user_value(patch.get(), "name") || !renamed.empty();
			std::vector<std::string> check;   // the kinds whose title may have changed
			for (const RewardKind &rk : REWARD_KINDS) {
				if (named || obs_data_has_user_value(patch.get(), rk.key))
					check.push_back(rk.kind);
				if (obs_data_has_user_value(patch.get(), rk.cost_key)) {
					long long c = pet_reward_cost(patch.get(), rk.kind);
					obs_data_set_int(patch.get(), rk.cost_key, c);
					new_costs.emplace_back(rk.kind, "", c);
				}
			}
			obs_source_update(src.get(), patch.get());
			if (!new_costs.empty()) {
				Data cur(obs_source_get_settings(src.get()));
				for (auto &[kind, title, c] : new_costs)
					title = pet_reward_now(pet, cur.get(), kind);
			}
			if (!check.empty()) {
				Data cur(obs_source_get_settings(src.get()));
				for (auto &kind : check) {
					std::string title = pet_reward_now(pet, cur.get(), kind);
					if (!title.empty())
						checks.emplace_back(kind, title);
				}
			}
		} else {
			obs_source_update(src.get(), patch.get());
		}
	});

	if (!ok)
		return fail(503, "OBS is busy or closing");
	if (!err.empty())
		return fail(404, err);
	for (auto &[kind, title, c] : new_costs)
		Hub::get().set_reward_cost(kind, title, c);
	for (auto &[kind, title] : checks)
		Hub::get().check_reward(kind, title);

	std::string o = "{\"ok\":true";
	if (!renamed.empty())
		o += ",\"renamed\":" + jstr(renamed);
	return json_resp(o + "}");
}

HttpResp handle_action(const HttpReq &r)
{
	Data d = data_json(r.body);
	if (!d)
		return fail(400, "invalid json");
	std::string act = str(d.get(), "action");
	std::string source = str(d.get(), "source");

	if (act == "sign_in") {
		std::string pf = str(d.get(), "platform");
		if (pf != "twitch" && pf != "kick" && pf != "youtube")
			return fail(400, "bad platform");
		Hub::get().sign_in(pf);
		return json_resp("{\"ok\":true}");
	}
	if (act == "sign_out") {
		Hub::get().sign_out();
		return json_resp("{\"ok\":true}");
	}
	if (act == "cancel_sign_in") {
		Hub::get().cancel_sign_in();
		return json_resp("{\"ok\":true}");
	}
	if (act == "open_sign_in_page") {
		Hub::get().open_sign_in_page();
		return json_resp("{\"ok\":true}");
	}
	if (act == "open_packs_folder") {
		std::string dir = user_packs_dir();
		os_mkdirs(dir.c_str());
		open_folder(dir);
		return json_resp("{\"ok\":true}");
	}
	if (act == "pick_folder") {
		std::string chosen;
		if (!pick_folder_dialog(chosen))
			return json_resp("{\"ok\":true,\"cancelled\":true}");
		return json_resp("{\"ok\":true,\"cancelled\":false,\"path\":" + jstr(chosen) + "}");
	}
	if (act == "add_pet") {
		std::string added;
		if (!run_on_ui([&] { added = add_pet_to_scene(); }))
			return fail(503, "OBS is busy or closing");
		if (added.empty())
			return fail(400, "couldn't add pet to the current scene");
		return json_resp("{\"ok\":true,\"name\":" + jstr(added) + "}");
	}
	if (act == "add_chat") {
		std::string added;
		if (!run_on_ui([&] {
			    SourceRef src(source.empty() ? nullptr : obs_get_source_by_name(source.c_str()));
			    PetSource *pet = src ? PetSource::from(src.get()) : nullptr;
			    added = add_chat_for_pet(pet);
		    }))
			return fail(503, "OBS is busy or closing");
		if (added.empty())
			return fail(400, "couldn't add Sintools Chat to the current scene");
		return json_resp("{\"ok\":true,\"name\":" + jstr(added) + "}");
	}

	// Sintools Chat's shared look (the chats that use it, in OBSPETS and Sintools alike)
	if (act == "chat_look") {
		if (obs_data_get_bool(d.get(), "reset")) {
			ov::patch_shared_look(ov::ChatLook::defaults().json());
		} else {
			Data patch(obs_data_get_obj(d.get(), "patch"));
			if (!patch || !ov::patch_shared_look(obs_data_get_json(patch.get())))
				return fail(400, "no look");
		}
		return json_resp("{\"ok\":true,\"chat_look\":" + chat_look_state() + "}");
	}
	// a still of made-up chat in a look, drawn by the chat itself: {look: {...}, w, h}
	if (act == "chat_preview") {
		Data look(obs_data_get_obj(d.get(), "look"));
		std::string png;
		bool pending = false;
		if (!ov::chat_preview_png(look ? obs_data_get_json(look.get()) : "{}", (int)obs_data_get_int(d.get(), "w"),
					  (int)obs_data_get_int(d.get(), "h"), png, pending))
			return fail(500, "couldn't draw the chat");
		return json_resp("{\"ok\":true,\"png\":" + jstr(QByteArray::fromStdString(png).toBase64().toStdString()) + ",\"pending\":" + (pending ? "true" : "false") + "}");
	}

	if (act == "set_automod") {
		// {on, cats: ["bots", ...]}: the account's Auto Mod (only known category names go through)
		static const std::set<std::string> CATS = {"bots", "scams", "slurs", "threats", "sexual", "self_promo", "flooding"};
		std::vector<std::string> cats;
		obs_data_array_t *arr = obs_data_get_array(d.get(), "cats");
		for (size_t i = 0; arr && i < obs_data_array_count(arr); i++) {
			obs_data_t *it = obs_data_array_item(arr, i);
			std::string k = str(it, "value");
			obs_data_release(it);
			if (CATS.count(k) && std::find(cats.begin(), cats.end(), k) == cats.end())
				cats.push_back(k);
		}
		obs_data_array_release(arr);
		Hub::get().set_automod(obs_data_get_bool(d.get(), "on"), cats);
		return json_resp("{\"ok\":true}");
	}
	if (act == "set_reacting") {
		// {on, gap, daily_cap}: the account's reactions to chat (Hub clamps the numbers)
		Hub::get().set_reacting(obs_data_get_bool(d.get(), "on"), (int)obs_data_get_int(d.get(), "gap"),
					(int)obs_data_get_int(d.get(), "daily_cap"));
		return json_resp("{\"ok\":true}");
	}

	// Actions targeting a specific source
	if (source.empty())
		return fail(400, "missing source");

	if (act == "test") {
		std::string what = str(d.get(), "what");
		if (!good_test(what))
			return fail(400, "bad reaction");
		std::string err;
		if (!run_on_ui([&] {
			    SourceRef src(obs_get_source_by_name(source.c_str()));
			    PetSource *pet = src ? PetSource::from(src.get()) : nullptr;
			    if (!pet) {
				    err = "pet source not found";
				    return;
			    }
			    pet->test(what);
		    }))
			return fail(503, "OBS is busy or closing");
		return err.empty() ? json_resp("{\"ok\":true}") : fail(404, err);
	}
	if (act == "try_chat") {
		std::string text = trim(str(d.get(), "text")), user = trim(str(d.get(), "user"));
		bool play = obs_data_get_bool(d.get(), "play");
		if (text.empty())
			return fail(400, "type a chat message to try");
		text = text.substr(0, 300);
		if (!user.empty() && user[0] == '@')
			user = user.substr(1);
		if (user.empty() || user.size() > 25)
			user = "viewer";
		PetSource *pet = nullptr;
		std::string err;
		if (!run_on_ui([&] {
			    SourceRef src(obs_get_source_by_name(source.c_str()));
			    pet = src ? PetSource::from(src.get()) : nullptr;
			    if (!pet)
				    err = "pet source not found";
		    }))
			return fail(503, "OBS is busy or closing");
		if (!err.empty())
			return fail(404, err);
		ChatTry t = Hub::get().try_chat(pet, user, text);   // (pet: only a key into the hub's profiles)
		if (!t.error.empty())
			return json_resp("{\"ok\":false,\"error\":" + jstr(t.error) + "}");
		bool played = false;
		if (play && t.kind != "none" && !t.prof.automod_only)
			run_on_ui([&] {
				SourceRef src(obs_get_source_by_name(source.c_str()));
				if (PetSource *ps = src ? PetSource::from(src.get()) : nullptr) {
					ps->try_mood(t.kind, user, text, t.del);
					played = true;
				}
			});
		std::string o = "{\"ok\":true,\"kind\":" + jstr(t.kind) + ",\"why\":" + jstr(t.why);
		o += ",\"score\":" + std::to_string(t.score);
		o += std::string(",\"delete\":") + (t.del ? "true" : "false");
		o += std::string(",\"played\":") + (played ? "true" : "false");
		o += std::string(",\"moods_on\":") + (t.prof.on ? "true" : "false");
		o += std::string(",\"automod_only\":") + (t.prof.automod_only ? "true" : "false");
		o += std::string(",\"allow_delete\":") + (t.prof.allow_delete ? "true" : "false");
		return json_resp(o + "}");
	}
	if (act == "check_reward" || act == "make_reward") {
		// {source, kind}: kind is one of REWARD_KINDS ("pet" when it's missing)
		std::string kind = str(d.get(), "kind");
		if (kind.empty())
			kind = "pet";
		if (!reward_kind(kind))
			return fail(400, "unknown reward kind");
		std::string rew, err;
		long long cost = reward_cost_default(kind);
		if (!run_on_ui([&] {
			    SourceRef src(obs_get_source_by_name(source.c_str()));
			    PetSource *pet = src ? PetSource::from(src.get()) : nullptr;
			    if (!pet) {
				    err = "pet source not found";
				    return;
			    }
			    Data cfg(obs_source_get_settings(src.get()));
			    rew = pet_reward_now(pet, cfg.get(), kind);
			    cost = pet_reward_cost(cfg.get(), kind);
		    }))
			return fail(503, "OBS is busy or closing");
		if (!err.empty())
			return fail(404, err);
		if (act == "make_reward")
			Hub::get().ensure_reward(kind, rew, cost);
		else
			Hub::get().check_reward(kind, rew, true);
		return json_resp("{\"ok\":true}");
	}
	if (act == "fit_to_screen") {
		bool fitted = false;
		std::string err;
		if (!run_on_ui([&] {
			    SourceRef src(obs_get_source_by_name(source.c_str()));
			    PetSource *pet = src ? PetSource::from(src.get()) : nullptr;
			    if (!pet) {
				    err = "pet source not found";
				    return;
			    }
			    fitted = fit_to_screen(src.get());
			    pet->status_dirty_ = true;
		    }))
			return fail(503, "OBS is busy or closing");
		if (!err.empty())
			return fail(404, err);
		return json_resp(std::string("{\"ok\":") + (fitted ? "true" : "false") +
				 (fitted ? "" : ",\"error\":\"couldn't fit it to the screen (is it in a moved group?)\"") + "}");
	}
	if (act == "reload_pack") {
		std::string err;
		if (!run_on_ui([&] {
			    SourceRef src(obs_get_source_by_name(source.c_str()));
			    PetSource *pet = src ? PetSource::from(src.get()) : nullptr;
			    if (!pet) {
				    err = "pet source not found";
				    return;
			    }
			    pet->reload_pack();
		    }))
			return fail(503, "OBS is busy or closing");
		return err.empty() ? json_resp("{\"ok\":true}") : fail(404, err);
	}
	if (act == "reset_defaults") {
		std::string err;
		if (!run_on_ui([&] {
			    SourceRef src(obs_get_source_by_name(source.c_str()));
			    if (!src || (!PetSource::from(src.get()) && !ChatSource::from(src.get()))) {
				    err = "source not found";
				    return;
			    }
			    Data empty = data_new();
			    obs_source_reset_settings(src.get(), empty.get());
		    }))
			return fail(503, "OBS is busy or closing");
		return err.empty() ? json_resp("{\"ok\":true}") : fail(404, err);
	}
	return fail(400, "unknown action");
}

} // namespace

static std::atomic<int> obs_phase{(int)ObsPhase::Starting};

void settings_obs_phase(ObsPhase p)
{
	obs_phase = (int)p;
}

ObsPhase settings_obs_phase()
{
	return (ObsPhase)obs_phase.load();
}

// The page a Sign in link opens: it waits for sindruid.com's sign-in page, then goes there.
static std::string sign_in_page(const std::string &pf)
{
	std::string name = pf == "kick" ? "Kick" : pf == "youtube" ? "YouTube" : "Twitch";
	std::string note = pf == "youtube" ? "<p class=note>Google's delete permission sounds broad: OBSPETS only uses it to delete chat "
					     "spam. Untick it and Auto Mod only flags spam.</p>"
					   : "";
	return "<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width'>"
	       "<title>Sign in with " + name + " · OBSPETS</title><style>"
	       "body{margin:0;min-height:100vh;display:grid;place-items:center;background:#111;color:#ddd;"
	       "font:15px/1.5 system-ui,sans-serif}main{max-width:420px;padding:24px;text-align:center}"
	       ".note{color:#999;font-size:13px}.err{color:#f08a6c}</style></head><body><main>"
	       "<p id=msg>Opening " + name + " sign-in&hellip;</p>" + note +
	       "</main><script>"
	       "const k=new URLSearchParams(location.search).get('k'),msg=document.getElementById('msg'),t0=Date.now();"
	       "(async function poll(){"
	       "try{const r=await(await fetch('/settings/api/sign-in-url?k='+encodeURIComponent(k),{cache:'no-store'})).json();"
	       "if(r.url)return location.replace(r.url);"
	       "if(r.error){msg.className='err';msg.textContent=r.error;return}}catch(e){}"
	       "if(Date.now()-t0>20000){msg.className='err';msg.textContent=\"sindruid.com didn't answer. Close this tab and try again.\";return}"
	       "setTimeout(poll,400)})();"
	       "</script></body></html>";
}

HttpResp settings_api(const HttpReq &r)
{
	std::string what = r.path.substr(14);   // after /settings/api/
	switch (settings_obs_phase()) {
	case ObsPhase::Up:
		break;
	case ObsPhase::Starting:
		return fail(503, "starting");
	case ObsPhase::Switching:
		return fail(503, "switching");
	case ObsPhase::Closing:
		return fail(503, "closing");
	}
	if (r.method == "GET") {
		if (what == "ping")   // (the page asks every few seconds whether OBS is still there)
			return json_resp("{\"ok\":true}");
		if (what == "state")
			return handle_state(r);
		if (what == "fonts")
			return handle_fonts();
		if (what == "wings")
			return handle_wings(r);
		// A Sign in link in a source's properties (account_row in pet-source.cpp): starts signing in
		// with that platform, and this page goes on to the sign-in page itself (one tab, not two)
		if (what == "sign-in") {
			std::string pf = r.q("pf");
			if (pf != "twitch" && pf != "kick" && pf != "youtube")
				return fail(400, "bad platform");
			Hub::get().sign_in(pf, false);
			HttpResp out;
			out.type = "text/html; charset=utf-8";
			out.body = sign_in_page(pf);
			return out;
		}
		if (what == "sign-in-url") {   // (that page asks until sindruid.com has answered)
			std::string err, url = Hub::get().sign_in_url(err);
			return json_resp("{\"url\":" + jstr(url) + ",\"error\":" + jstr(err) + "}");
		}
		if (what == "screenmirror")   // your pets and chat on your screen too (sintools-chat/mirror)
			return json_resp("{\"ok\":true,\"mirror\":" + ov::mirror::state_json() + "}");
		if (what == "automod") {   // (the Auto mod page asks every few seconds: the hub only, no sources)
			HubStatus st = Hub::get().status();
			return json_resp("{" + automod_fields(st) + ",\"ai_gap\":" + std::to_string((int)std::lround(st.ai_gap)) + "}");
		}
		return fail(404, "unknown");
	}
	if (r.method == "POST") {
		if (what == "update")
			return handle_update(r);
		if (what == "action")
			return handle_action(r);
		if (what == "screenmirror")
			return json_resp("{\"ok\":true,\"mirror\":" + ov::mirror::patch(r.body) + "}");
		return fail(404, "unknown");
	}
	return fail(405, "method");
}

std::string settings_url(const std::string &kind, const std::string &name, const std::string &section)
{
	if (!chat_server::start())
		return "";
	std::string url = chat_server::base_url() + "/settings/?k=" + chat_server::key();
	if (!section.empty())
		url += "&s=" + section;
	if (!kind.empty() && !name.empty())
		url += "#" + kind + ":" + url_encode(name);
	return url;
}

std::string sign_in_link(const std::string &platform)
{
	if (!chat_server::start())
		return "";
	return chat_server::base_url() + "/settings/api/sign-in?k=" + chat_server::key() + "&pf=" + platform;
}

void open_settings(const std::string &kind, const std::string &name, const std::string &section)
{
	if (!chat_server::start())
		return;
	std::string url = chat_server::base_url() + "/settings/?k=" + chat_server::key();
	if (!section.empty())
		url += "&s=" + section;
	if (!kind.empty() && !name.empty())
		url += "#" + kind + ":" + url_encode(name);
	open_url(url);
}

} // namespace obspet
