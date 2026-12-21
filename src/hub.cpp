#include "hub.hpp"
#include "chat-server.hpp"
#include "chat-source.hpp"
#include "mood-pace.hpp"
#include "net.hpp"
#include "reward-plan.hpp"
#include "settings.hpp" // (settings_obs_phase: rewards are put right only while OBS is up)
#include "sintools-chat/yt-web.hpp" // (YouTube chat from the public chat page)
#include "sintools-chat/account.hpp" // (one sign-in for both plugins: ov::borrow, broadcasts)
#include "sintools-chat/engine.hpp"  // (stream activity in Sintools Chat)

#include <obs-frontend-api.h>
#include <util/platform.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <future>
#include <thread>

namespace obspet {

static const char *HELIX_URL = "https://api.twitch.tv/helix";
// (tests: OBSPET_HELIX points Helix at a fake server, like OBSPET_BACKEND does the site)
static std::string helix_base()
{
	const char *h = getenv("OBSPET_HELIX");
	return h && *h ? h : HELIX_URL;
}
static const char *EVENTSUB = "wss://eventsub.wss.twitch.tv/ws";
static const char *KICK_API = "https://api.kick.com/public/v1";
static const char *YT_API = "https://www.googleapis.com/youtube/v3";
// Kick's chat socket (Pusher). Kick changes the key now and then: kick_loop asks kick.com for the
// current one, and uses this one if it can't.
static const char *KICK_PUSHER_KEY = "34bf7a0ff419a2a775b9";
static const char *KICK_PUSHER_CLUSTER = "us2";
static const double CONFIG_EVERY = 300;   // s between fetching the page's settings
static const double CREDIT_OUT_EVERY = 60;   // ... while out of credit with the settings page open
static const double SETTINGS_OPEN_FOR = 120;  // s the settings page counts as open after it last asked

static double wall() { return (double)time(nullptr); }

// An id or a channel name that goes into an API's address or a JSON string as it is: only letters,
// digits, '-' and '_' (every real one), so nothing in it can change the request.
static bool safe_id(const std::string &s, size_t max = 64)
{
	if (s.empty() || s.size() > max)
		return false;
	for (unsigned char c : s)
		if (!isalnum(c) && c != '-' && c != '_')
			return false;
	return true;
}
// A wss:// address on twitch.tv (where EventSub may send us to reconnect)
static bool twitch_wss(const std::string &url)
{
	if (url.rfind("wss://", 0) != 0)
		return false;
	size_t end = url.find_first_of("/:?#", 6);
	std::string host = lower(url.substr(6, end == std::string::npos ? std::string::npos : end - 6));
	const std::string tv = ".twitch.tv";
	return host.size() > tv.size() && host.compare(host.size() - tv.size(), tv.size(), tv) == 0 &&
	       host.find('@') == std::string::npos;
}
// A count from an event (bits, gifts, raiders): never negative, never absurd.
static int count_of(long long n) { return (int)std::clamp<long long>(n, 0, 1000000); }
static bool string_list(const std::string &json, const char *key, std::vector<std::string> &out);
static std::string pname(const std::string &pf) { return pf == "kick" ? "Kick" : pf == "youtube" ? "YouTube" : "Twitch"; }
static const char *PLATFORM_IDS[] = {"twitch", "kick", "youtube"};
// A YouTube chat message's id ("LCC.Cg8KDQoLa..." from the Data API, base64 from the chat page):
// letters, digits and - _ . = + / only (it goes into an address, escaped)
static bool yt_id(const std::string &s)
{
	if (s.empty() || s.size() > 256)
		return false;
	for (unsigned char c : s)
		if (!isalnum(c) && c != '-' && c != '_' && c != '.' && c != '=' && c != '+' && c != '/')
			return false;
	return true;
}
static std::string url_escape(const std::string &s)
{
	static const char *hex = "0123456789ABCDEF";
	std::string out;
	for (unsigned char c : s) {
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
			out += (char)c;
		} else {
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}

static const char *CANT_LISTEN = "Can't connect to your Twitch channel right now.";
static const char *CANT_LISTEN_KICK = "Can't connect to your Kick channel right now.";
static const char *CANT_LISTEN_YT = "Can't connect to your YouTube channel right now.";
static const char *UNLINKED = "You were signed out: this OBS was removed from your account on sindruid.com. To sign in again, "
			     "click Sign in with Twitch, Kick or YouTube.";
static const char *DELETED = "You were signed out: your Stream Tools account was deleted on sindruid.com. To sign in again, "
			     "click Sign in with Twitch, Kick or YouTube.";
static const char *TOO_LONG = "Sign-in took too long, so it stopped. Click Sign in with Twitch, Kick or YouTube to start again.";

static void nap(double s, const std::atomic<bool> &stop, std::function<bool()> go_on = nullptr)
{
	for (int i = 0; i < s * 4 && !stop && (!go_on || go_on()); i++)
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
}

Hub &Hub::get()
{
	static Hub h;
	return h;
}

std::string Hub::backend()
{
	const char *b = getenv("OBSPET_BACKEND");
	return b && *b ? b : "https://sindruid.com";
}

void Hub::start()
{
	if (running_.exchange(true))
		return;
	stop_ = false;
	net_init();
	load_account();
	load_automod_log();
	post_task([this] { retry_pending_signouts(); });
	scopes_due_ = true;
	{
		std::lock_guard<std::mutex> g(m_);
		kick_key_ = KICK_PUSHER_KEY;
		kick_cluster_ = KICK_PUSHER_CLUSTER;
	}
	// One sign-in for both plugins: Sintools says when its sign-ins change, and when it signed in for both
	static bool listening = false;
	if (!listening) {
		listening = true;
		ov::add_broadcast_listener([this](const std::string &call, const std::string &args) {
			if (call != "signins_changed" && call != "handoff")
				return;
			Data a = data_json(args);
			if (!a || str(a.get(), "from") == "obspet")
				return;   // (its own)
			if (call == "handoff") {
				if (str(a.get(), "to") == "obspet")
					post_task([this, args] { handoff(args); });
				return;
			}
			sync_due_ = true;
		});
	}
	synced_at_ = now_s() - 57;   // (a first look in a few seconds, once Sintools has loaded too)
	sync_due_ = false;
	worker_ = std::thread([this] { worker_loop(); });
	mood_ = std::thread([this] { mood_loop(); });
	twitch_ = std::thread([this] { twitch_loop(); });
	kick_ = std::thread([this] { kick_loop(); });
	youtube_ = std::thread([this] { youtube_loop(); });
}

void Hub::stop()
{
	if (!running_.exchange(false))
		return;
	stop_ = true;
	net_abort();   // (a request in flight ends now, so OBS never waits on the network to close)
	cv_.notify_all();
	for (auto *t : {&worker_, &mood_, &twitch_, &kick_, &youtube_})
		if (t->joinable())
			t->join();
	// The character editor closes with OBS: tell the website, so its "Edit characters" says OBS isn't
	// running instead of linking to a port nothing answers on (for up to 12 minutes). After the
	// threads, so a check-in in flight can't report the port again after this. At most ~1 s.
	std::string tok;
	{
		std::lock_guard<std::mutex> g(m_);
		if (acct_.valid())
			tok = acct_.api_token;
	}
	if (!tok.empty() && chat_server::port() > 0)
		net_last_word(backend() + "/streamtools/api/pet/editor/closed", {"Authorization: Bearer " + tok}, 1000);
	net_shutdown();
}

void Hub::add(PetClient *p)
{
	std::lock_guard<std::mutex> g(m_);
	pets_.insert(p);
}

void Hub::remove(PetClient *p)
{
	std::lock_guard<std::mutex> g(m_);
	pets_.erase(p);
	profiles_.erase(p);
	rewards_due_ = now_s() + 2.5;   // (one pet fewer: the rewards may need "a pet" no more)
}

void Hub::set_profile(PetClient *p, const MoodProfile &m)
{
	std::lock_guard<std::mutex> g(m_);
	profiles_[p] = m;
}

// A streamer may have several Pets (one per scene, say): the one acting out chat must be one people
// can see. Any with chat reactions on that's in the program now; else an Auto-mod-only one (it only
// asks about spam, so nothing is spent on reactions nobody sees); else any with them on.
PetClient *Hub::mood_pet()
{
	PetClient *any = nullptr, *mod_only = nullptr;
	for (auto &kv : profiles_) {
		if (!kv.second.on)
			continue;
		if (kv.second.automod_only) {
			if (!mod_only)
				mod_only = kv.first;
			continue;
		}
		if (kv.first->on_screen())
			return kv.first;
		if (!any)
			any = kv.first;
	}
	return mod_only ? mod_only : any;
}

HubStatus Hub::status()
{
	std::lock_guard<std::mutex> g(m_);
	HubStatus s;
	s.signed_in = acct_.valid();
	s.login = acct_.twitch.on() ? acct_.twitch.login : "";
	s.kick_login = acct_.kick.on() ? acct_.kick.login : "";
	s.yt_login = acct_.youtube.on() ? acct_.youtube.login : "";
	s.yt_name = acct_.youtube.on() ? (acct_.youtube.name.empty() ? acct_.youtube.login : acct_.youtube.name) : "";
	s.youtube_live = acct_.youtube.on() && youtube_live_;
	s.youtube_chat = acct_.youtube.on() ? yt_chat_ : "";
	s.linking = !link_device_.empty();
	s.link_platform = link_platform_;
	s.code = link_code_;
	s.link_url = link_url_;
	s.link_direct = link_direct_;
	s.message = message_;
	s.twitch_live = twitch_live_;
	s.kick_live = kick_live_;
	s.moods_server_on = cfg_moods_on_;
	s.automod_on = cfg_allow_delete_;
	s.automod = cfg_automod_;
	s.ai_gap = cfg_gap_;
	s.react_on = cfg_react_on_;
	s.daily_cap = cfg_daily_cap_;
	s.credit_micro = acct_.valid() ? credit_micro_ : -1;
	s.credit_low_micro = credit_low_micro_;
	s.avg_charge_micro = avg_charge_micro_;
	s.credit_page = credit_page_;
	s.settings_open = now_s() - settings_seen_at_ < SETTINGS_OPEN_FOR;
	s.settings_saw = HubStatus::credit_state_of(acct_.valid() ? settings_saw_micro_ : -1, credit_low_micro_);
	s.pets = (int)pets_.size();
	s.mood_note = mood_note_;
	automod_state(s);
	s.automod_ago = am_answered_at_ > 0 ? now_s() - am_answered_at_ : -1;
	s.automod_checked = am_checked_;
	s.automod_deleted = am_deleted_;
	s.automod_failed = am_failed_;
	s.automod_missed = am_missed_;
	s.automod_log.assign(automod_log_.rbegin(), automod_log_.rend());
	for (auto &[kind, sl] : rewards_) {
		RewardStatus &r = s.rewards[kind];
		r.title = sl.title;
		auto tw = sl.on.find("twitch"), kk = sl.on.find("kick");
		if (tw != sl.on.end())
			r.twitch = tw->second.r, r.twitch_msg = tw->second.msg, r.twitch_look = tw->second.look;
		if (kk != sl.on.end())
			r.kick = kk->second.r, r.kick_msg = kk->second.msg, r.kick_look = kk->second.look;
	}
	s.twitch_missing = acct_.twitch.on() ? twitch_missing_ : "";
	s.kick_missing = acct_.kick.on() ? kick_missing_ : "";
	s.youtube_missing = acct_.youtube.on() ? youtube_missing_ : "";
	s.twitch_shared = acct_.twitch.on() && acct_.twitch.borrowed;
	s.kick_shared = acct_.kick.on() && acct_.kick.borrowed;
	s.youtube_shared = acct_.youtube.on() && acct_.youtube.borrowed;
	// (signed in here meanwhile: the next look clears it, but the page shouldn't wait for it)
	s.twitch_theirs = acct_.twitch.on() ? "" : their_[0];
	s.kick_theirs = acct_.kick.on() ? "" : their_[1];
	s.youtube_theirs = acct_.youtube.on() ? "" : their_[2];
	s.both = shares_;
	s.kick_key = kick_key_;
	s.kick_cluster = kick_cluster_;
	if (acct_.kick.on()) {
		s.kick_channel_id = acct_.kick.channel_id;
		s.kick_room = acct_.kick.chatroom_id;
	}
	return s;
}

std::vector<std::string> Hub::platforms_on(bool rewards)
{
	std::lock_guard<std::mutex> g(m_);
	std::vector<std::string> out;
	if (acct_.valid() && acct_.twitch.on())
		out.push_back("twitch");
	if (acct_.valid() && acct_.kick.on())
		out.push_back("kick");
	if (acct_.valid() && acct_.youtube.on() && !rewards)   // (YouTube has no channel points)
		out.push_back("youtube");
	return out;
}

void Hub::post_task(std::function<void()> f)
{
	{
		std::lock_guard<std::mutex> g(m_);
		tasks_.push_back(std::move(f));
	}
	cv_.notify_all();
}

// (under the lock, like broadcast: once remove() returns, no hub thread is inside a Pet that's
// being destroyed. hub_status_changed only sets a flag, and never calls back into the hub.)
void Hub::notify()
{
	std::lock_guard<std::mutex> g(m_);
	for (auto *p : pets_)
		p->hub_status_changed();
}

void Hub::broadcast(const HubEvent &e)
{
	std::lock_guard<std::mutex> g(m_);
	for (auto *p : pets_)
		p->hub_event(e);
}

// ------------------------------------------------------------------ the account

// account.json is {"protected": "<base64>"}: the account's JSON, encrypted for this Windows user
// (DPAPI). Before 0.5.1 it was the JSON itself; such a file is read once and saved encrypted.
void Hub::load_account()
{
	std::string path = config_path("account.json");
	Data f(obs_data_create_from_json_file(path.c_str()));
	if (!f)
		return;
	Data d;
	bool plain = !obs_data_has_user_value(f.get(), "protected");
	if (plain) {
		d = std::move(f);
	} else {
		std::string json;
		if (!unprotect(str(f.get(), "protected"), json)) {
			// (copied from another PC or Windows user: it can't be read here, so this OBS signs in again)
			warn("account: the sign-in was saved by another Windows user or PC, so it can't be read here");
			return;
		}
		d = Data(obs_data_create_from_json(json.c_str()));
		if (!d)
			return;
	}
	load_account_from(d.get());
	if (plain) {
		save_account();
		os_unlink((path + ".bak").c_str());   // (the plain copy obs_data_save_json_safe kept)
	}
}

void Hub::load_account_from(obs_data_t *src)
{
	obs_data_addref(src);
	Data d(src);
	std::lock_guard<std::mutex> g(m_);
	acct_.api_token = str(d.get(), "api_token");
	// Twitch at the top (as 0.3 kept it), Kick in its own object
	acct_.twitch.client_id = str(d.get(), "client_id");
	acct_.twitch.access = str(d.get(), "access_token");
	acct_.twitch.refresh = str(d.get(), "refresh_token");
	acct_.twitch.user_id = str(d.get(), "user_id");
	acct_.twitch.login = str(d.get(), "login");
	acct_.twitch.expires_at = obs_data_get_double(d.get(), "expires_at");
	acct_.twitch.products = str(d.get(), "products");
	Data k(obs_data_get_obj(d.get(), "kick"));
	if (k) {
		acct_.kick.access = str(k.get(), "access_token");
		acct_.kick.refresh = str(k.get(), "refresh_token");
		acct_.kick.user_id = str(k.get(), "user_id");
		acct_.kick.login = str(k.get(), "login");
		acct_.kick.expires_at = obs_data_get_double(k.get(), "expires_at");
		acct_.kick.channel_id = str(k.get(), "channel_id");
		acct_.kick.chatroom_id = str(k.get(), "chatroom_id");
		acct_.kick.products = str(k.get(), "products");
	}
	Data y(obs_data_get_obj(d.get(), "youtube"));
	if (y) {
		acct_.youtube.access = str(y.get(), "access_token");
		acct_.youtube.refresh = str(y.get(), "refresh_token");
		acct_.youtube.user_id = str(y.get(), "user_id");
		acct_.youtube.login = str(y.get(), "login");
		acct_.youtube.name = str(y.get(), "name");
		acct_.youtube.expires_at = obs_data_get_double(y.get(), "expires_at");
		acct_.youtube.products = str(y.get(), "products");
	}
}

// The account file sits in OBS's per-user plugin config, outside scene collections (so it never
// ends up in a scene export or a repo).
void Hub::save_account()
{
	Account a;
	{
		std::lock_guard<std::mutex> g(m_);
		a = acct_;
	}
	std::string path = config_path("account.json");
	if (!a.valid()) {
		os_unlink(path.c_str());
		return;
	}
	os_mkdirs(config_path("").c_str());
	Data d = data_new();
	obs_data_set_string(d.get(), "api_token", a.api_token.c_str());
	// (a sign-in Sintools lends is never saved: it comes from Sintools again next time)
	if (a.twitch.own()) {
		obs_data_set_string(d.get(), "products", a.twitch.products.c_str());
		obs_data_set_string(d.get(), "client_id", a.twitch.client_id.c_str());
		obs_data_set_string(d.get(), "access_token", a.twitch.access.c_str());
		obs_data_set_string(d.get(), "refresh_token", a.twitch.refresh.c_str());
		obs_data_set_string(d.get(), "user_id", a.twitch.user_id.c_str());
		obs_data_set_string(d.get(), "login", a.twitch.login.c_str());
		obs_data_set_double(d.get(), "expires_at", a.twitch.expires_at);
	}
	if (a.kick.own()) {
		Data k = data_new();
		obs_data_set_string(k.get(), "products", a.kick.products.c_str());
		obs_data_set_string(k.get(), "access_token", a.kick.access.c_str());
		obs_data_set_string(k.get(), "refresh_token", a.kick.refresh.c_str());
		obs_data_set_string(k.get(), "user_id", a.kick.user_id.c_str());
		obs_data_set_string(k.get(), "login", a.kick.login.c_str());
		obs_data_set_double(k.get(), "expires_at", a.kick.expires_at);
		obs_data_set_string(k.get(), "channel_id", a.kick.channel_id.c_str());
		obs_data_set_string(k.get(), "chatroom_id", a.kick.chatroom_id.c_str());
		obs_data_set_obj(d.get(), "kick", k.get());
	}
	if (a.youtube.own()) {
		Data y = data_new();
		obs_data_set_string(y.get(), "products", a.youtube.products.c_str());
		obs_data_set_string(y.get(), "access_token", a.youtube.access.c_str());
		obs_data_set_string(y.get(), "refresh_token", a.youtube.refresh.c_str());
		obs_data_set_string(y.get(), "user_id", a.youtube.user_id.c_str());
		obs_data_set_string(y.get(), "login", a.youtube.login.c_str());
		obs_data_set_string(y.get(), "name", a.youtube.name.c_str());
		obs_data_set_double(y.get(), "expires_at", a.youtube.expires_at);
		obs_data_set_obj(d.get(), "youtube", y.get());
	}
	std::string sealed = protect(obs_data_get_json(d.get()));
	if (sealed.empty()) {
		warn("account: Windows couldn't encrypt the sign-in, so it isn't saved (signing in again is needed after OBS restarts)");
		os_unlink(path.c_str());
		return;
	}
	d = data_new();
	obs_data_set_string(d.get(), "protected", sealed.c_str());
	obs_data_save_json_safe(d.get(), path.c_str(), "tmp", "bak");
}

// Signs in with a platform, or, already signed in, adds it to the account: the same device sign-in
// with this install's API token, so the platform joins the account this OBS is in.
void Hub::sign_in(const std::string &platform, bool open)
{
	std::string pf = platform == "kick" || platform == "youtube" ? platform : "twitch";
	{
		std::lock_guard<std::mutex> g(m_);   // (so sign_in_url doesn't hand out the last one's page)
		link_url_full_.clear();
		link_error_.clear();
	}
	post_task([this, pf, open] {
		std::string tok;
		{
			std::lock_guard<std::mutex> g(m_);
			tok = acct_.api_token;
		}
		Data body = data_new();
		std::string name = "OBS on " + computer_name();
		obs_data_set_string(body.get(), "product", "obspet");   // (a Stream Tools account serves several products)
		obs_data_set_string(body.get(), "platform", pf.c_str());
		obs_data_set_string(body.get(), "device_name", name.c_str());
		// Sintools in this OBS: the sign-in is for it too (its permissions, and its install)
		ov::TheirSignins their = ov::their_signins();
		if (their.shared) {
			Data a = data_new();
			obs_data_set_string(a.get(), "product", "sintools");
			obs_data_set_string(a.get(), "api_token", their.api_token.c_str());
			obs_data_array_t *arr = obs_data_array_create();
			obs_data_array_push_back(arr, a.get());
			obs_data_set_array(body.get(), "also", arr);
			obs_data_array_release(arr);
		}
		// Where the browser can find this OBS on 127.0.0.1, and a secret for this sign-in: then the page
		// skips the code to compare, and the browser comes back here to finish (signin_return).
		std::string proof;
		if (chat_server::start()) {
			std::random_device rd;   // (the OS's CSPRNG on MSVC)
			char hex[65];
			for (int i = 0; i < 32; i++)
				snprintf(hex + i * 2, 3, "%02x", (unsigned)(rd() & 0xFF));
			proof = hex;
			obs_data_set_int(body.get(), "port", chat_server::port());
			obs_data_set_string(body.get(), "proof", proof.c_str());
		}
		std::vector<std::string> hs = {"Content-Type: application/json"};
		if (!tok.empty())
			hs.push_back("Authorization: Bearer " + tok);
		HttpResult r = http("POST", backend() + "/streamtools/api/device/start", hs, obs_data_get_json(body.get()));
		Data d = data_json(r.body);
		if (r.status == 401) {
			signed_out(r);
			std::lock_guard<std::mutex> g(m_);
			link_error_ = message_.empty() ? "Signed out. Try signing in again." : message_;
			return;
		}
		if (!r.ok() || !d) {
			warn("sign-in: sindruid.com answered %ld %s", r.status, r.error.c_str());
			std::string why = d ? str(d.get(), "message") : "";
			std::lock_guard<std::mutex> g(m_);
			message_ = !why.empty() && r.status ? why : "Couldn't reach sindruid.com. Check that this PC is online, then try again.";
			link_error_ = message_;
		} else {
			std::string url = str(d.get(), "verification_uri_complete");
			{
				std::lock_guard<std::mutex> g(m_);
				link_device_ = str(d.get(), "device_code");
				link_code_ = str(d.get(), "user_code");
				link_url_ = str(d.get(), "verification_uri");
				link_url_full_ = url;
				link_platform_ = pf;
				link_direct_ = !proof.empty() && obs_data_get_bool(d.get(), "loopback");   // (an older site: the code to compare)
				link_proof_ = link_direct_ ? proof : "";
				link_every_ = std::max(2.0, (double)obs_data_get_int(d.get(), "interval"));
				link_expires_ = now_s() + (double)obs_data_get_int(d.get(), "expires_in");
				link_next_ = now_s() + link_every_;
				message_.clear();
			}
			if (open && !getenv("OBSPET_NO_BROWSER"))   // (tests)
				open_url(url);
		}
		notify();
	});
}

void Hub::sign_out()
{
	post_task([this] {
		std::string tok, yt;
		{
			std::lock_guard<std::mutex> g(m_);
			tok = acct_.api_token;
			yt = acct_.youtube.refresh;
			acct_ = Account();
			link_device_.clear();
			link_code_.clear();
			message_ = "Signed out of this OBS. The pet still walks about, but won't react to your channel until you sign in again.";
			rewards_.clear();
		}
		// Signs out this OBS only: its tokens and the YouTube data on this PC go, but YouTube's grant with
		// Google isn't revoked (that would end it in every OBS and on the website, and the site would then
		// have to forget the channel: YouTube's policies). To revoke it, the streamer disconnects YouTube
		// on the account page (every OBS then drops it and revokes: drop()), deletes the account, or
		// removes Stream Tools on Google's permissions page.
		if (!tok.empty() && !site_signout(tok, false))
			add_pending_signout(tok, false, "");
		twitch_gen_++;
		kick_gen_++;
		youtube_gen_++;
		save_account();
		forget_youtube("");
		notify();
		ov::broadcast("signins_changed", "{\"from\":\"obspet\"}");
	});
}

bool Hub::sign_out_on_site()
{
	std::string tok = api_token();
	return tok.empty() || site_signout(tok, false);
}

// Tells sindruid.com this OBS signed out. `youtube`: it revoked YouTube with Google, so the site
// forgets the channel (only sign-outs from 0.15.0 and older, still pending, say so). -> it got there
// (or the sign-in was already gone there)
bool Hub::site_signout(const std::string &api_token, bool youtube)
{
	HttpResult r = http("POST", backend() + "/streamtools/api/device/signout",
			    {"Authorization: Bearer " + api_token, "Content-Type: application/json"}, youtube ? "{\"youtube\":true}" : "{}");
	return r.ok() || r.status == 401;
}

// Revokes a YouTube refresh token with Google. -> done (or Google had already ended it)
static bool revoke_youtube(const std::string &refresh_token)
{
	HttpResult r = http("POST", "https://oauth2.googleapis.com/revoke", {"Content-Type: application/x-www-form-urlencoded"},
			    "token=" + url_escape(refresh_token));
	return r.ok() || r.status == 400;   // (400: invalid_token, already ended)
}

// A sign-out that couldn't reach sindruid.com or Google (this PC was offline) is kept, encrypted like
// the sign-in, and tried again each time OBS starts, until both have heard it. Entries: "api_token" +
// "youtube" (tell the site), "revoke" (a YouTube refresh token to revoke with Google).
void Hub::add_pending_signout(const std::string &api_token, bool youtube, const std::string &revoke)
{
	std::lock_guard<std::mutex> g(pending_m_);
	Data o = data_new();
	obs_data_set_string(o.get(), "api_token", api_token.c_str());
	obs_data_set_bool(o.get(), "youtube", youtube);
	obs_data_set_string(o.get(), "revoke", revoke.c_str());
	std::vector<std::string> list = load_pending_signouts();
	list.push_back(obs_data_get_json(o.get()));
	save_pending_signouts(list);
	warn("sign-out: couldn't reach %s; trying again when OBS next starts", api_token.empty() ? "Google" : "sindruid.com");
}

void Hub::retry_pending_signouts()
{
	std::lock_guard<std::mutex> g(pending_m_);
	std::vector<std::string> list = load_pending_signouts(), left;
	for (auto &json : list) {
		Data o = data_json(json);
		if (!o)
			continue;
		std::string tok = str(o.get(), "api_token"), rv = str(o.get(), "revoke");
		bool yt = obs_data_get_bool(o.get(), "youtube");
		if (!tok.empty() && site_signout(tok, yt))
			tok.clear();
		if (!rv.empty() && revoke_youtube(rv)) {
			info("YouTube: access revoked with Google (a sign-out from before)");
			rv.clear();
		}
		if (tok.empty() && rv.empty())
			continue;
		obs_data_set_string(o.get(), "api_token", tok.c_str());
		obs_data_set_string(o.get(), "revoke", rv.c_str());
		left.push_back(obs_data_get_json(o.get()));
	}
	if (left.size() != list.size())
		save_pending_signouts(left);
}

std::vector<std::string> Hub::load_pending_signouts()
{
	std::vector<std::string> out;
	Data f(obs_data_create_from_json_file(config_path("signout-pending.json").c_str()));
	std::string json;
	if (!f || !unprotect(str(f.get(), "protected"), json))
		return out;
	Data d(obs_data_create_from_json(json.c_str()));
	obs_data_array_t *arr = d ? obs_data_get_array(d.get(), "list") : nullptr;
	for (size_t i = 0; arr && i < obs_data_array_count(arr); i++) {
		Data o(obs_data_array_item(arr, i));
		out.push_back(obs_data_get_json(o.get()));
	}
	obs_data_array_release(arr);
	return out;
}

void Hub::save_pending_signouts(const std::vector<std::string> &list)
{
	std::string path = config_path("signout-pending.json");
	if (list.empty()) {
		os_unlink(path.c_str());
		return;
	}
	Data d = data_new();
	obs_data_array_t *arr = obs_data_array_create();
	for (auto &json : list) {
		Data o = data_json(json);
		if (o)
			obs_data_array_push_back(arr, o.get());
	}
	obs_data_set_array(d.get(), "list", arr);
	obs_data_array_release(arr);
	std::string sealed = protect(obs_data_get_json(d.get()));
	if (sealed.empty())
		return;
	os_mkdirs(config_path("").c_str());
	d = data_new();
	obs_data_set_string(d.get(), "protected", sealed.c_str());
	obs_data_save_json_safe(d.get(), path.c_str(), "tmp", "bak");
}

// YouTube's sign-in is over here (signed out, or the account or the platform ended it): the YouTube
// data kept on this PC goes (the chat lines for Sintools Chat and what Auto mod caught on YouTube), and
// with a `refresh_token`, Google is told to end the grant (YouTube's policies: revoke at once when the
// streamer revokes access, here by disconnecting YouTube or the account on the website; that ends it
// for every OBS signed in with this channel). "" = don't revoke (a sign-out of this OBS only).
void Hub::forget_youtube(const std::string &refresh_token)
{
	if (!refresh_token.empty()) {
		if (revoke_youtube(refresh_token))
			info("YouTube: access revoked with Google");
		else
			add_pending_signout("", false, refresh_token);
	}
	bool had;
	{
		std::lock_guard<std::mutex> g(m_);
		yt_recent_.clear();
		size_t n = automod_log_.size();
		automod_log_.erase(std::remove_if(automod_log_.begin(), automod_log_.end(), [](const AutomodEntry &e) { return e.platform == "youtube"; }),
				   automod_log_.end());
		had = automod_log_.size() != n;
	}
	if (had)
		save_automod_log();
}

void Hub::cancel_sign_in()
{
	post_task([this] {
		{
			std::lock_guard<std::mutex> g(m_);
			link_device_.clear();
			link_code_.clear();
			message_.clear();
		}
		notify();
	});
}

std::string Hub::sign_in_url(std::string &err)
{
	std::lock_guard<std::mutex> g(m_);
	err = link_error_;
	return link_device_.empty() ? std::string() : link_url_full_;
}

void Hub::open_sign_in_page()
{
	std::string url;
	{
		std::lock_guard<std::mutex> g(m_);
		url = link_url_full_.empty() ? link_url_ : link_url_full_;
	}
	if (!url.empty())
		open_url(url);
}

// The site refused this OBS's token (401): this OBS was signed out on the website ("Sign it out"), or
// the account was deleted (the answer says "account": "deleted"). Forget the account and say why. Only
// a deleted account revokes YouTube with Google (YouTube's policies: deleting the account is a way to
// revoke it); signing out one OBS leaves YouTube working in the others and on the website.
void Hub::signed_out(const HttpResult &r)
{
	Data d = data_json(r.body);
	bool deleted = d && str(d.get(), "account") == "deleted";
	std::string yt;
	bool had_yt;
	{
		std::lock_guard<std::mutex> g(m_);
		yt = deleted ? acct_.youtube.refresh : "";
		had_yt = acct_.youtube.on();
		acct_ = Account();
		message_ = deleted ? DELETED : UNLINKED;
		rewards_.clear();
		credit_micro_ = -1;   // (another account's, next time)
		// (what Auto mod deleted was this channel's: the next account starts afresh)
		automod_log_.clear();
		am_checked_ = am_deleted_ = am_failed_ = am_missed_ = am_report_checked_ = am_report_deleted_ = 0;
		am_answered_at_ = -1e9;
	}
	twitch_gen_++;
	kick_gen_++;
	youtube_gen_++;
	save_account();
	save_automod_log();
	notify();
	if (had_yt)
		post_task([this, yt] { forget_youtube(yt); });
	ov::broadcast("signins_changed", "{\"from\":\"obspet\"}");
}

// One platform's sign-in is over (disconnected on the website, or the platform ended it): forget
// just that one, say why.
void Hub::drop(const std::string &pf, const std::string &why, bool revoke)
{
	std::string yt;
	bool own;
	{
		std::lock_guard<std::mutex> g(m_);
		own = plat(pf).own();
		if (pf == "youtube" && revoke && own)
			yt = acct_.youtube.refresh;
		plat(pf) = Platform();
		for (auto &kv : rewards_)
			kv.second.on.erase(pf);
		message_ = why;
	}
	gen_of(pf)++;
	save_account();
	notify();
	if (pf == "youtube")
		post_task([this, yt] { forget_youtube(yt); });
	if (own)   // (Sintools, which may borrow it, lets go too)
		ov::broadcast("signins_changed", "{\"from\":\"obspet\"}");
}

void Hub::poll_link()
{
	std::string device;
	{
		std::lock_guard<std::mutex> g(m_);
		if (link_device_.empty() || now_s() < link_next_)
			return;
		if (now_s() > link_expires_) {
			link_device_.clear();
			link_code_.clear();
			message_ = TOO_LONG;
		} else {
			device = link_device_;
			link_next_ = now_s() + link_every_;
		}
	}
	if (device.empty()) {
		notify();
		return;
	}
	Data body = data_new();
	obs_data_set_string(body.get(), "device_code", device.c_str());
	HttpResult r = http("POST", backend() + "/streamtools/api/device/poll", {"Content-Type: application/json"},
			    obs_data_get_json(body.get()));
	Data d = data_json(r.body);
	if (!d)
		return;   // offline for a moment: the next poll tries again
	std::string err = str(d.get(), "error");
	if (err == "authorization_pending")
		return;
	if (err == "slow_down") {
		std::lock_guard<std::mutex> g(m_);
		link_every_ += 2;
		return;
	}
	std::string got = str(d.get(), "platform");
	if (got.empty())
		got = "twitch";
	Data o(obs_data_get_obj(d.get(), got.c_str()));
	bool fresh = false, signed_now = false;
	{
		std::lock_guard<std::mutex> g(m_);
		link_device_.clear();
		link_code_.clear();
		std::string api = str(d.get(), "api_token");
		if (!err.empty() || !r.ok() || !o || (api.empty() && !acct_.valid())) {
			std::string why = str(d.get(), "message");   // (e.g. "not_owned": the account hasn't bought OBSPETS)
			message_ = err == "expired_token" ? TOO_LONG
				   : !why.empty()         ? why
							  : "Sign-in didn't finish. Click Sign in with Twitch, Kick or YouTube to try again.";
		} else {
			if (!api.empty() && api != acct_.api_token) {
				acct_ = Account();   // a new install's sign-in: start clean
				acct_.api_token = api;
				fresh = true;
			}
			Platform &P = plat(got);
			P = Platform();
			P.client_id = str(o.get(), "client_id");
			P.access = str(o.get(), "access_token");
			P.refresh = str(o.get(), "refresh_token");
			P.user_id = str(o.get(), "user_id");
			P.login = str(o.get(), "login");
			P.expires_at = wall() + (double)obs_data_get_int(o.get(), "expires_in");
			if (got == "youtube")
				P.name = str(o.get(), "display_name");
			// who the tokens are for ("products": ["obspet", "sintools"]; obs_data skips lists of strings)
			std::vector<std::string> prods;
			if (string_list(r.body, "products", prods)) {
				P.products.clear();
				for (auto &x : prods)
					P.products += (P.products.empty() ? "" : ",") + x;
			}
			message_.clear();
			cfg_at_ = -1e9;   // fetch the page's settings now
			for (auto &kv : rewards_) {   // look for the rewards on this channel
				kv.second.on.erase(got);
				kv.second.checked = -1e9;
			}
			rewards_due_ = now_s() + 3;   // (and put them right there)
			fails_of(got) = 0;
			missing_of(got).clear();
			scopes_due_ = true;
			info("signed in to sindruid.com with %s as %s", pname(got).c_str(), P.login.c_str());
			signed_now = true;
		}
	}
	for (const char *pf : PLATFORM_IDS)
		if (fresh || got == pf)
			gen_of(pf)++;
	save_account();
	if (signed_now) {
		// For Sintools too: it lets go of its own sign-in there and borrows this one (and takes the
		// install the site made for it, if it had none)
		Data also(obs_data_get_obj(d.get(), "also"));
		Data st(also ? obs_data_get_obj(also.get(), "sintools") : nullptr);
		if (st && str(st.get(), "error").empty()) {
			Data h = data_new();
			obs_data_set_string(h.get(), "from", "obspet");
			obs_data_set_string(h.get(), "to", "sintools");
			obs_data_set_string(h.get(), "platform", got.c_str());
			std::string api = str(st.get(), "api_token");
			if (!api.empty())
				obs_data_set_string(h.get(), "api_token", api.c_str());
			ov::broadcast("handoff", obs_data_get_json(h.get()));
		} else if (st) {
			std::lock_guard<std::mutex> g(m_);
			message_ = str(st.get(), "message");
		}
		ov::broadcast("signins_changed", "{\"from\":\"obspet\"}");
	}
	notify();
}

// ------------------------------------------------------------------ one sign-in for both plugins
// (obs-shared/sintools-chat/account.hpp) Each platform's sign-in belongs to the plugin it was made in:
// it renews it and lends the access token to the other. Where only Sintools is signed in, OBSPETS
// borrows Sintools' (when it was made for OBSPETS too: else the page offers "Use in OBSPETS").

void Hub::sync_borrowed()
{
	ov::TheirSignins their = ov::their_signins();
	bool any = false;
	for (int i = 0; i < 3; i++) {
		const std::string pf = PLATFORM_IDS[i];
		{
			std::lock_guard<std::mutex> g(m_);
			if (plat(pf).own()) {
				any |= !their_[i].empty();
				their_[i].clear();
				continue;
			}
		}
		const auto &t = their.pf[i];
		bool usable = their.shared && t.on && ov::covers(t.products, "sintools", pf, "obspet");
		std::string theirs = their.shared && t.on && !usable ? (t.name.empty() ? t.login : t.name) : "";
		ov::Lent l;
		ov::Borrow b = usable ? ov::borrow(pf, "", l) : ov::Borrow::None;
		if (b == ov::Borrow::Later)
			continue;
		bool changed = false;
		{
			std::lock_guard<std::mutex> g(m_);
			Platform &P = plat(pf);
			if (P.own())
				continue;   // (signed in here meanwhile)
			if (their_[i] != theirs) {
				their_[i] = theirs;
				any = true;
			}
			if (b != ov::Borrow::Ok) {
				if (P.borrowed) {
					P = Platform();
					info("%s: Sintools no longer lends its sign-in", pname(pf).c_str());
					changed = true;
				}
			} else {
				changed = !P.borrowed || P.user_id != l.user_id;
				bool same = P.user_id == l.user_id;
				std::string cid = same ? P.channel_id : "", room = same ? P.chatroom_id : "";
				P = Platform();
				P.access = l.access;
				P.client_id = l.client_id;
				P.user_id = l.user_id;
				P.login = l.login;
				P.name = l.name;
				P.expires_at = l.expires_at;
				P.products = l.products;
				P.channel_id = !l.channel_id.empty() ? l.channel_id : cid;   // (Kick's chat ids: else kick_ids looks them up)
				P.chatroom_id = !l.chatroom_id.empty() ? l.chatroom_id : room;
				P.borrowed = true;
				if (changed)
					info("%s: using Sintools' sign-in (%s)", pname(pf).c_str(), l.login.c_str());
			}
		}
		if (changed) {
			any = true;
			gen_of(pf)++;
			scopes_due_ = true;
			std::lock_guard<std::mutex> g(m_);
			for (auto &kv : rewards_) {   // (look for the rewards on this channel)
				kv.second.on.erase(pf);
				kv.second.checked = -1e9;
			}
			rewards_due_ = now_s() + 3;   // (and put them right there)
		}
	}
	{
		std::lock_guard<std::mutex> g(m_);
		any |= shares_ != their.shared;
		shares_ = their.shared;
	}
	if (any)
		notify();
}

// Sintools signed in for both: OBSPETS lets go of its own sign-in on that platform (it borrows the
// new one) and takes the install the site made for it, if it had none.
void Hub::handoff(const std::string &args)
{
	Data a = data_json(args);
	if (!a)
		return;
	std::string pf = str(a.get(), "platform"), api = str(a.get(), "api_token");
	Platform old;
	bool fresh = false;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!api.empty() && api != acct_.api_token) {
			fresh = acct_.valid();
			if (fresh)
				acct_ = Account();   // (the site made a new install: the old one's gone)
			acct_.api_token = api;
			message_.clear();
			cfg_at_ = -1e9;   // its settings and credit, now
		}
		if ((pf == "twitch" || pf == "kick" || pf == "youtube") && plat(pf).own()) {
			old = plat(pf);
			plat(pf) = Platform();
		}
	}
	if (old.on())
		info("%s: signed in again in Sintools, for both: using that one", pname(pf).c_str());
	if (fresh)
		for (const char *p : PLATFORM_IDS)
			gen_of(p)++;
	else if (old.on())
		gen_of(pf)++;
	save_account();
	// (the old Twitch token stops working now; never YouTube's: Google would end the new grant too)
	if (pf == "twitch" && old.on())
		http("POST", "https://id.twitch.tv/oauth2/revoke", {"Content-Type: application/x-www-form-urlencoded"},
		     "client_id=" + url_escape(old.client_id) + "&token=" + url_escape(old.access));
	sync_borrowed();
	notify();
}

std::string Hub::signins_json()
{
	std::lock_guard<std::mutex> g(m_);
	Data o = data_new();
	obs_data_set_int(o.get(), "shared", 1);
	obs_data_set_string(o.get(), "api_token", acct_.api_token.c_str());
	for (const char *pf : PLATFORM_IDS) {
		const Platform &P = plat(pf);
		if (!P.own())
			continue;
		Data p = data_new();
		obs_data_set_string(p.get(), "login", P.login.c_str());
		obs_data_set_string(p.get(), "user_id", P.user_id.c_str());
		obs_data_set_string(p.get(), "name", P.name.c_str());
		obs_data_set_string(p.get(), "products", P.products.empty() ? "obspet" : P.products.c_str());
		obs_data_set_obj(o.get(), pf, p.get());
	}
	return obs_data_get_json(o.get());
}

std::string Hub::lend_json(const std::string &args)
{
	Data a = data_json(args);
	std::string pf = a ? str(a.get(), "platform") : "", stale = a ? str(a.get(), "stale") : "";
	if (pf != "twitch" && pf != "kick" && pf != "youtube")
		return "";
	std::string access;
	double exp;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!plat(pf).own() || !acct_.valid())
			return "{\"signed_out\":true}";
		access = plat(pf).access;
		exp = plat(pf).expires_at;
	}
	if ((!stale.empty() && stale == access) || (exp > 0 && wall() > exp - 120)) {
		if (!refresh(pf, access)) {
			std::lock_guard<std::mutex> g(m_);
			if (!plat(pf).own())
				return "{\"signed_out\":true}";
			if (plat(pf).access == access)
				return "{\"later\":true}";
		}
	}
	std::lock_guard<std::mutex> g(m_);
	const Platform &P = plat(pf);
	if (!P.own())
		return "{\"signed_out\":true}";
	Data o = data_new();
	obs_data_set_string(o.get(), "access", P.access.c_str());
	obs_data_set_string(o.get(), "client_id", P.client_id.c_str());
	obs_data_set_string(o.get(), "user_id", P.user_id.c_str());
	obs_data_set_string(o.get(), "login", P.login.c_str());
	obs_data_set_string(o.get(), "name", (P.name.empty() ? P.login : P.name).c_str());
	obs_data_set_double(o.get(), "expires_at", P.expires_at);
	obs_data_set_string(o.get(), "products", P.products.empty() ? "obspet" : P.products.c_str());
	obs_data_set_string(o.get(), "channel_id", P.channel_id.c_str());
	obs_data_set_string(o.get(), "chatroom_id", P.chatroom_id.c_str());
	return obs_data_get_json(o.get());
}

// Sintools signed out of a platform it borrowed from OBSPETS: one sign-in, so OBSPETS signs out of it too
void Hub::sign_out_lent(const std::string &platform)
{
	if (platform != "twitch" && platform != "kick" && platform != "youtube")
		return;
	post_task([this, platform] {
		Platform old;
		{
			std::lock_guard<std::mutex> g(m_);
			if (!plat(platform).own())
				return;
			old = plat(platform);
		}
		drop(platform, "Signed out of " + pname(platform) + " (in Sintools).", false);
		if (platform == "twitch")
			http("POST", "https://id.twitch.tv/oauth2/revoke", {"Content-Type: application/x-www-form-urlencoded"},
			     "client_id=" + url_escape(old.client_id) + "&token=" + url_escape(old.access));
		else if (platform == "kick")
			http("POST", "https://id.kick.com/oauth/revoke?token=" + url_escape(old.access) + "&token_hint_type=access_token", {});
	});
}

// A list of short strings in a JSON object, like "automod":["bots","scams"] (obs_data skips lists
// of plain strings). Category names only: no escapes in them.
static bool string_list(const std::string &json, const char *key, std::vector<std::string> &out)
{
	size_t k = json.find("\"" + std::string(key) + "\"");
	if (k == std::string::npos)
		return false;
	size_t a = json.find('[', k), colon = json.find(':', k);
	if (a == std::string::npos || colon == std::string::npos || colon > a)
		return false;
	size_t b = json.find(']', a);
	if (b == std::string::npos)
		return false;
	out.clear();
	for (size_t i = a; (i = json.find('"', i + 1)) != std::string::npos && i < b;) {
		size_t j = json.find('"', i + 1);
		if (j == std::string::npos || j > b)
			break;
		out.push_back(json.substr(i + 1, j - i - 1));
		i = j;
	}
	return true;
}

std::string Hub::api_token()
{
	std::lock_guard<std::mutex> g(m_);
	return acct_.api_token;
}

// The account's credit, as the site just said (m_ held). -> its state ("ok", "low", "out") changed,
// so whatever shows it should update (a reaction's answer only notifies then, not every time).
bool Hub::set_credit(long long micro)
{
	auto state = [this] { return credit_micro_ < 0 ? 0 : credit_micro_ == 0 ? 1 : credit_micro_ < credit_low_micro_ ? 2 : 3; };
	int before = state();
	credit_micro_ = std::max(0LL, micro);
	return state() != before;
}

void Hub::fetch_config()
{
	std::string tok;
	{
		std::lock_guard<std::mutex> g(m_);
		// out of credit with the settings page open (someone may be adding credit): look every minute.
		// Otherwise every 5 minutes, like the mood pause, so an idle OBS out of credit costs no more.
		bool fast = credit_micro_ == 0 && now_s() - settings_seen_at_ < SETTINGS_OPEN_FOR;
		if (!acct_.valid() || now_s() - cfg_at_ < (fast ? CREDIT_OUT_EVERY : CONFIG_EVERY))
			return;
		cfg_at_ = now_s();
		tok = acct_.api_token;
	}
	// with the port of this PC's character editor, so sindruid.com/streamtools/obspets can link to it
	// (http://127.0.0.1:<port>/editor/open). Only the port: the editor's key never leaves this PC.
	std::vector<std::string> hs{"Authorization: Bearer " + tok};
	if (chat_server::start())
		hs.push_back("X-OBSPET-Editor-Port: " + std::to_string(chat_server::port()));
	HttpResult r = http("GET", backend() + "/streamtools/api/pet/config", hs);
	if (r.status == 401) {
		signed_out(r);
		return;
	}
	Data d = data_json(r.body);
	if (!r.ok() || !d)
		return;
	std::vector<std::pair<std::string, std::string>> gone;   // platform, the account's channel on it now ("" = none)
	// what the config changes that's shown (properties, settings page): only a change notifies, so a
	// look that changed nothing doesn't rebuild an open properties window
	auto shown = [this] {
		std::string s = std::to_string(cfg_moods_on_) + std::to_string(cfg_allow_delete_) + std::to_string((int)cfg_gap_) + "|" + std::to_string(cfg_react_on_) +
				std::to_string(cfg_daily_cap_) + "|" + mood_note_ + "|" + std::to_string(credit_micro_ < 0 ? -1 : credit_micro_ == 0 ? 0 : credit_micro_ < credit_low_micro_ ? 1 : 2);
		for (auto &a : cfg_automod_)
			s += "|" + a;
		return s;
	};
	std::string before;
	bool changed;
	{
		std::lock_guard<std::mutex> g(m_);
		before = shown();
		cfg_moods_on_ = obs_data_get_bool(d.get(), "moods_on");
		cfg_allow_delete_ = obs_data_get_bool(d.get(), "allow_delete");
		cfg_gap_ = std::max(1.0, (double)obs_data_get_int(d.get(), "min_gap_s"));
		cfg_react_on_ = obs_data_has_user_value(d.get(), "react_on") ? obs_data_get_bool(d.get(), "react_on") : cfg_moods_on_;
		cfg_daily_cap_ = (int)obs_data_get_int(d.get(), "daily_cap");
		std::vector<std::string> am;
		if (string_list(r.body, "automod", am))
			cfg_automod_ = am;
		if (cfg_moods_on_ && mood_note_.find("turned off") != std::string::npos)
			mood_note_.clear();
		// the credit (sites before 0.9's don't say: then it stays unknown)
		if (obs_data_has_user_value(d.get(), "credit_micro")) {
			credit_low_micro_ = obs_data_get_int(d.get(), "credit_low_micro");
			avg_charge_micro_ = obs_data_get_int(d.get(), "avg_charge_micro");
			std::string pg = str(d.get(), "credit_page");
			if (!pg.empty())
				credit_page_ = pg;
			bool was_out = credit_micro_ == 0;
			set_credit(obs_data_get_int(d.get(), "credit_micro"));
			if (was_out && credit_micro_ > 0)
				paused_until_ = 0;   // credit was added: ask about chat again now, not in 5 minutes
		}
		// a platform disconnected on the website (or swapped for another account): stop using it here
		Data pl(obs_data_get_obj(d.get(), "platforms"));
		for (const char *pf : PLATFORM_IDS) {
			Data one(pl ? obs_data_get_obj(pl.get(), pf) : nullptr);
			if (pl && plat(pf).own() && (!one || str(one.get(), "user_id") != plat(pf).user_id))
				gone.push_back({pf, one ? str(one.get(), "login") : ""});
		}
		changed = shown() != before;
	}
	for (auto &[pf, now] : gone) {
		if (now.empty())
			drop(pf, pname(pf) + " was disconnected from your Stream Tools account on sindruid.com, so this OBS stopped using it.");
		else   // (swapped for another channel, likely signed in elsewhere: Google's grant isn't ended, it may be shared)
			drop(pf, "Your Stream Tools account uses " + now + " for " + pname(pf) + " now, so this OBS stopped using the one it had. Sign in with " +
					 pname(pf) + " to use " + now + " here.",
			     false);
	}
	if (changed)   // (drop() notifies by itself)
		notify();
}

void Hub::settings_seen()
{
	std::lock_guard<std::mutex> g(m_);
	settings_seen_at_ = now_s();
	settings_saw_micro_ = credit_micro_;
	// out of credit: the streamer may be back from adding some, so look now (at most every 15 s)
	if (credit_micro_ == 0 && now_s() - cfg_at_ > 15)
		cfg_at_ = -1e9;
}

// Access tokens last a few hours. The Worker holds the apps' secrets, so refreshing goes through it.
// `stale` is the token the caller found expired: if another thread renewed it meanwhile, that's
// used (Kick takes each refresh token only once, so two renewals at once would sign it out).
bool Hub::refresh(const std::string &pf, const std::string &stale)
{
	bool lent;
	{
		std::lock_guard<std::mutex> g(m_);
		if (plat(pf).access != stale)
			return plat(pf).on();
		lent = plat(pf).borrowed;
	}
	if (lent) {
		// Sintools' sign-in: Sintools renews it (never with refresh_m_ held: Sintools may be asking
		// OBSPETS for a token of its own meanwhile)
		ov::Lent l;
		ov::Borrow b = ov::borrow(pf, stale, l);
		if (b == ov::Borrow::Later)
			return false;
		bool gone = false;
		{
			std::lock_guard<std::mutex> g(m_);
			Platform &P = plat(pf);
			if (!P.borrowed || P.access != stale)
				return P.on();
			if (b != ov::Borrow::Ok) {
				P = Platform();
				gone = true;
			} else {
				P.access = l.access;
				P.client_id = l.client_id;
				P.expires_at = l.expires_at;
			}
		}
		if (gone) {
			gen_of(pf)++;
			notify();
		}
		return !gone;
	}
	std::lock_guard<std::mutex> one(refresh_m_);
	std::string tok, rt;
	{
		std::lock_guard<std::mutex> g(m_);
		if (plat(pf).access != stale)
			return plat(pf).on();
		tok = acct_.api_token;
		rt = plat(pf).refresh;
	}
	if (tok.empty() || rt.empty())
		return false;
	Data body = data_new();
	obs_data_set_string(body.get(), "refresh_token", rt.c_str());
	HttpResult r = http("POST", backend() + "/streamtools/api/" + pf + "/refresh",
			    {"Content-Type: application/json", "Authorization: Bearer " + tok}, obs_data_get_json(body.get()));
	Data d = data_json(r.body);
	if (!r.ok() || !d) {
		if (r.status == 401 && d && str(d.get(), "error") == "signed_out")
			signed_out(r);
		else if (d && str(d.get(), "error") == "not_owned")
			drop(pf, str(d.get(), "message"));
		else if (r.status == 401)
			drop(pf, pname(pf) + " ended this sign-in (this happens after a password change, or when the app is removed in your " +
					 pname(pf) + " settings). Click Sign in with " + pname(pf) + " to sign in with it again.");
		return false;
	}
	{
		std::lock_guard<std::mutex> g(m_);
		Platform &P = plat(pf);
		P.access = str(d.get(), "access_token");
		std::string nr = str(d.get(), "refresh_token");
		if (!nr.empty())
			P.refresh = nr;
		P.expires_at = wall() + (double)obs_data_get_int(d.get(), "expires_in");
	}
	save_account();
	return true;
}

// A Helix call with the streamer's Twitch token; refreshes it once on a 401. -> HTTP status
long Hub::helix(const std::string &method, const std::string &path, const std::string &body, std::string *out)
{
	for (int attempt = 0; attempt < 2; attempt++) {
		std::string cid, access;
		{
			std::lock_guard<std::mutex> g(m_);
			cid = acct_.twitch.client_id;
			access = acct_.twitch.access;
		}
		if (access.empty())
			return 401;
		std::vector<std::string> hs = {"Client-Id: " + cid, "Authorization: Bearer " + access};
		if (!body.empty())
			hs.push_back("Content-Type: application/json");
		HttpResult r = http(method, helix_base() + path, hs, body);
		if (r.status == 401 && attempt == 0 && refresh("twitch", access))
			continue;
		if (out)
			*out = r.body;
		return r.status;
	}
	return 401;
}

// The same for Kick's public API.
long Hub::kick_api(const std::string &method, const std::string &path, const std::string &body, std::string *out)
{
	for (int attempt = 0; attempt < 2; attempt++) {
		std::string access;
		{
			std::lock_guard<std::mutex> g(m_);
			access = acct_.kick.access;
		}
		if (access.empty())
			return 401;
		std::vector<std::string> hs = {"Authorization: Bearer " + access, "Accept: application/json"};
		if (!body.empty())
			hs.push_back("Content-Type: application/json");
		HttpResult r = http(method, KICK_API + path, hs, body);
		if (r.status == 401 && attempt == 0 && refresh("kick", access))
			continue;
		if (out)
			*out = r.body;
		return r.status;
	}
	return 401;
}

void Hub::delete_message(const std::string &msg_id)
{
	if (msg_id.empty())
		return;
	post_task([this, msg_id] {
		std::string pf, uid;
		{
			std::unique_lock<std::mutex> lock(m_);
			auto it = yanked_.find(msg_id);
			if (it == yanked_.end()) {
				lock.unlock();
				automod_done(msg_id, 3, "");   // a mod deleted it first (Auto mod didn't)
				return;
			}
			pf = it->second;
			yanked_.erase(it);
			if (ours_.size() > 1000)
				ours_.clear();
			ours_.insert(msg_id);   // (its delete event comes back: that's us, not a mod)
			uid = acct_.twitch.user_id;
		}
		if (pf == "youtube" ? !yt_id(msg_id) : !safe_id(msg_id) || (pf != "kick" && !safe_id(uid))) {
			warn("not deleting a chat message with an unexpected id");
			automod_done(msg_id, 2, "Its id looked wrong, so it was left.");
			return;
		}
		// (YouTube's chat is read from its chat page, whose message ids aren't the Data API's: look it up)
		std::string yt_msg = pf == "youtube" ? yt_api_message_id(msg_id) : "";
		if (pf == "youtube" && yt_msg.empty()) {
			warn("couldn't find a YouTube chat message to delete in YouTube's list");
			automod_done(msg_id, 2, "YouTube didn't list it (deleted already, or the stream is over).");
			return;
		}
		long st = pf == "kick"	  ? kick_api("DELETE", "/chat/" + msg_id, "", nullptr)
			  : pf == "youtube" ? yt_api("DELETE", "/liveChat/messages?id=" + url_escape(yt_msg), "", nullptr)
					    : helix("DELETE", "/moderation/chat?broadcaster_id=" + uid + "&moderator_id=" + uid + "&message_id=" + msg_id,
						    "", nullptr);
		if (st == 204 || st == 200 || st == 404) {   // (404: it was gone already)
			info("deleted a spam message from %s chat", pname(pf).c_str());
			// YouTube doesn't always send the delete back to the channel that made it: strike it in
			// every chat now (a second strike, when it does, changes nothing)
			if (pf == "youtube")
				yt_strike(msg_id, "");
			automod_done(msg_id, 1, "");
			return;
		}
		warn("couldn't delete a %s chat message (HTTP %ld)", pname(pf).c_str(), st);
		std::string why = !st ? "Couldn't reach " + pname(pf) + "."
			: st == 401 || st == 403 ? pname(pf) + " didn't allow it. Sign in with " + pname(pf) + " again (Account)."
			: pname(pf) + " said no (HTTP " + std::to_string(st) + ").";
		automod_done(msg_id, 2, why);
	});
}

// What came of a delete: the record's entry, and its counts.
void Hub::automod_done(const std::string &msg_id, int state, const std::string &error)
{
	{
		std::lock_guard<std::mutex> g(m_);
		auto it = std::find_if(automod_log_.begin(), automod_log_.end(), [&](const AutomodEntry &e) { return e.id == msg_id; });
		if (it == automod_log_.end() || it->state == 1)
			return;
		it->state = state;
		it->error = error;
		if (state == 1) {
			am_deleted_++;
			am_report_deleted_++;
		} else if (state == 2) {
			am_failed_++;
		}
	}
	save_automod_log();
}

// Why Auto mod isn't deleting anything right now, if it isn't (the first thing in the way).
void Hub::automod_state(HubStatus &s)
{
	bool any = std::any_of(profiles_.begin(), profiles_.end(), [](const auto &kv) { return kv.second.on && kv.second.allow_delete; });
	// every platform it's signed in with lacks the permission to delete
	auto lacks = [](const std::string &missing) { return missing.find("Auto Mod") != std::string::npos; }; // (the *_SCOPES name below)
	bool may = (acct_.twitch.on() && !lacks(twitch_missing_)) || (acct_.kick.on() && !lacks(kick_missing_)) ||
		   (acct_.youtube.on() && !lacks(youtube_missing_));
	// a message no check has answered for a while (the AI or sindruid.com keeps failing)
	double t = now_s();
	bool stalled = std::any_of(lines_.begin(), lines_.end(), [&](const Line &l) { return l.is_new && t - l.at > 30; });
	std::string st = !acct_.valid() ? "signed_out"
		: !any || !cfg_allow_delete_ ? "off"
		: !cfg_moods_on_ ? "checks_off"
		: cfg_automod_.empty() ? "no_categories"
		: credit_micro_ == 0 ? "credit_out"
		: !mood_note_.empty() ? "paused"
		: !twitch_live_ && !kick_live_ && yt_chat_ != "on_air" ? "not_connected"
		: !may ? "no_permission"
		: stalled ? "stalled"
		: "running";
	s.automod_state = st;
	s.automod_detail = st == "paused" ? mood_note_ : "";
}

// The record of what Auto mod deleted, kept across restarts for the streamer to look back at, for 30
// days at most. It holds what people wrote, so it's encrypted for this Windows user, like the sign-in.
static const double AUTOMOD_KEEP_DAYS = 30;
void Hub::load_automod_log()
{
	Data f(obs_data_create_from_json_file(config_path("automod-log.json").c_str()));
	std::string json;
	if (!f || !unprotect(str(f.get(), "protected"), json))
		return;
	Data d(obs_data_create_from_json(json.c_str()));
	obs_data_array_t *arr = d ? obs_data_get_array(d.get(), "log") : nullptr;
	std::lock_guard<std::mutex> g(m_);
	automod_log_.clear();
	for (size_t i = 0; arr && i < obs_data_array_count(arr); i++) {
		Data o(obs_data_array_item(arr, i));
		AutomodEntry e;
		e.at = obs_data_get_double(o.get(), "at");
		e.platform = str(o.get(), "platform");
		e.user = str(o.get(), "user");
		e.text = str(o.get(), "text");
		e.id = str(o.get(), "id");
		e.state = (int)obs_data_get_int(o.get(), "state");
		e.error = str(o.get(), "error");
		if (e.state == 0) {   // (OBS closed before it heard back)
			e.state = 2;
			e.error = "OBS closed before " + pname(e.platform) + " answered.";
		}
		if (e.at < wall() - AUTOMOD_KEEP_DAYS * 86400)
			continue;   // (kept for 30 days: what people wrote, YouTube's included, doesn't stay longer)
		automod_log_.push_back(e);
	}
	obs_data_array_release(arr);
}

void Hub::save_automod_log()
{
	std::string path = config_path("automod-log.json");
	Data d = data_new();
	obs_data_array_t *arr = obs_data_array_create();
	size_t n;
	{
		std::lock_guard<std::mutex> g(m_);
		automod_log_.erase(std::remove_if(automod_log_.begin(), automod_log_.end(),
						  [](const AutomodEntry &e) { return e.at < wall() - AUTOMOD_KEEP_DAYS * 86400; }),
				   automod_log_.end());
		n = automod_log_.size();
		for (auto &e : automod_log_) {
			Data o = data_new();
			obs_data_set_double(o.get(), "at", e.at);
			obs_data_set_string(o.get(), "platform", e.platform.c_str());
			obs_data_set_string(o.get(), "user", e.user.c_str());
			obs_data_set_string(o.get(), "text", e.text.c_str());
			obs_data_set_string(o.get(), "id", e.id.c_str());
			obs_data_set_int(o.get(), "state", e.state);
			obs_data_set_string(o.get(), "error", e.error.c_str());
			obs_data_array_push_back(arr, o.get());
		}
	}
	obs_data_set_array(d.get(), "log", arr);
	obs_data_array_release(arr);
	if (!n) {
		os_unlink(path.c_str());
		return;
	}
	std::string sealed = protect(obs_data_get_json(d.get()));
	if (sealed.empty())
		return;   // (Windows couldn't encrypt it: this session's record still shows)
	os_mkdirs(config_path("").c_str());
	d = data_new();
	obs_data_set_string(d.get(), "protected", sealed.c_str());
	obs_data_save_json_safe(d.get(), path.c_str(), "tmp", "bak");
}

void Hub::mood_not_shown(const std::string &kind)
{
	std::lock_guard<std::mutex> g(m_);
	if (kind != last_kind_)
		return;   // (another reaction came since)
	last_kind_ = prev_kind_;
	last_react_at_ = prev_react_at_;
	prev_kind_.clear();
	prev_react_at_ = -1e9;
}

bool Hub::gone(const std::string &msg_id)
{
	if (msg_id.empty())
		return false;
	std::lock_guard<std::mutex> g(m_);
	return gone_.count(msg_id) > 0 && !ours_.count(msg_id);
}

void Hub::mark_gone(const std::string &id, const std::string &user)
{
	std::string u = lower(user);
	std::lock_guard<std::mutex> g(m_);
	auto hit = [&](const std::string &mid, const std::string &who) {
		return id.empty() && u.empty() ? true : !id.empty() ? mid == id : lower(who) == u;
	};
	if (gone_.size() > 5000)
		gone_.clear();
	if (!id.empty())
		gone_.insert(id);
	for (auto &h : recent_)
		if (!h.id.empty() && hit(h.id, h.user))
			gone_.insert(h.id);
	// the mood model never sees it again, and there's nothing left to delete
	lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [&](const Line &l) { return hit(l.id, l.user); }), lines_.end());
	for (auto &mid : gone_)
		yanked_.erase(mid);
}

void Hub::yt_strike(const std::string &mid, const std::string &user_id)
{
	if (mid.empty() && user_id.empty())
		return;
	{
		std::lock_guard<std::mutex> g(m_);
		yt_recent_.erase(std::remove_if(yt_recent_.begin(), yt_recent_.end(),
						[&](const std::string &l) {
							return (!mid.empty() && l.find("\"id\":\"" + mid + "\"") != std::string::npos) ||
							       (!user_id.empty() && l.find("\"uid\":\"" + user_id + "\"") != std::string::npos);
						}),
				 yt_recent_.end());
	}
	Data ev = data_new();
	obs_data_set_string(ev.get(), "id", mid.c_str());
	obs_data_set_string(ev.get(), "uid", user_id.c_str());
	ChatSource::youtube_all("obspet_yt_gone", ev.get());
}

// ------------------------------------------------------------------ the channel-point rewards

void Hub::set_reward(const std::string &kind, const std::string &pf, const std::string &title, Reward r, const std::string &msg,
		     const RewardLook &look)
{
	{
		std::lock_guard<std::mutex> g(m_);
		RewardSlot &sl = rewards_[kind];
		if (title != sl.title)
			return;   // (the title changed meanwhile)
		sl.on[pf] = {r, msg, look};
	}
	notify();
}

// A picture's biggest size, from Helix's {"url_1x", "url_2x", "url_4x"}.
static std::string biggest_url(obs_data_t *o, const char *key)
{
	Data im(o ? obs_data_get_obj(o, key) : nullptr);
	if (!im)
		return "";
	for (const char *k : {"url_4x", "url_2x", "url_1x"}) {
		std::string u = str(im.get(), k);
		if (u.rfind("https://", 0) == 0)
			return u;
	}
	return "";
}

// Whether a list of rewards ({"data": [{"title": ...}]}, Helix's and Kick's alike) has one with this
// title (any case), and if so how it looks.
static bool has_title(const std::string &json, const std::string &title, RewardLook *look = nullptr)
{
	Data d = data_json(json);
	bool found = false;
	obs_data_array_t *arr = d ? obs_data_get_array(d.get(), "data") : nullptr;
	for (size_t i = 0; arr && i < obs_data_array_count(arr) && !found; i++) {
		obs_data_t *it = obs_data_array_item(arr, i);
		if (lower(trim(str(it, "title"))) == lower(trim(title))) {
			found = true;
			if (look) {
				look->img = biggest_url(it, "image");   // (null until the streamer uploads one)
				look->custom = !look->img.empty();
				if (look->img.empty())
					look->img = biggest_url(it, "default_image");
				look->color = str(it, "background_color");
				look->id = str(it, "id");
				look->cost = obs_data_get_int(it, "cost");
			}
		}
		obs_data_release(it);
	}
	obs_data_array_release(arr);
	return found;
}

Reward Hub::look_reward(const std::string &pf, const std::string &title, RewardLook *look)
{
	std::string uid, out;
	{
		std::lock_guard<std::mutex> g(m_);
		uid = plat(pf).user_id;
	}
	if (pf != "kick" && !safe_id(uid))
		return Reward::Unknown;
	long st = pf == "kick" ? kick_api("GET", "/channels/rewards", "", &out)
			       : helix("GET", "/channel_points/custom_rewards?broadcaster_id=" + uid, "", &out);
	if (st == 200)
		return has_title(out, title, look) ? Reward::There : Reward::Missing;
	if (st == 403)
		return Reward::NotAllowed;
	if (st != 401)
		warn("reading the %s channel's rewards: HTTP %ld %.200s", pname(pf).c_str(), st, out.c_str());
	return Reward::Unknown;   // (tries again next time the window opens)
}

// Auto mod's switch and categories are the account's (sindruid.com keeps them, for every OBS on
// it). Shown at once; the site's answer has the last word.
void Hub::set_automod(bool on, const std::vector<std::string> &cats)
{
	std::string tok;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!acct_.valid())
			return;
		tok = acct_.api_token;
		cfg_allow_delete_ = on;
		cfg_automod_ = cats;
	}
	notify();
	post_task([this, tok, on, cats] {
		// (obs_data can't hold a list of plain strings: the JSON by hand; the names are checked ones)
		std::string list = "[";
		for (size_t i = 0; i < cats.size(); i++)
			list += (i ? ",\"" : "\"") + cats[i] + "\"";
		list += "]";
		std::string json = "{\"allow_delete\":" + std::string(on ? "true" : "false") + ",\"automod\":" + list + "}";
		HttpResult r = http("POST", backend() + "/streamtools/api/pet/config",
				    {"Content-Type: application/json", "Authorization: Bearer " + tok}, json);
		if (r.status == 401) {
			signed_out(r);
			return;
		}
		if (!r.ok())
			warn("saving Auto mod: HTTP %ld %.200s", r.status, r.body.c_str());
		{
			std::lock_guard<std::mutex> g(m_);
			cfg_at_ = -1e9;   // (read it back from the site on the next look)
		}
		fetch_config();
		notify();
	});
}

// React to chat, the time between reactions and the daily limit are the account's too (they decide
// what the credit on sindruid.com is spent on). Like Auto mod: shown at once, the site has the last word.
void Hub::set_reacting(bool on, int gap_s, int daily_cap)
{
	gap_s = std::clamp(gap_s, 1, 600);
	daily_cap = std::clamp(daily_cap, 0, 100000);
	std::string tok;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!acct_.valid())
			return;
		tok = acct_.api_token;
		cfg_react_on_ = on;
		cfg_moods_on_ = on;
		cfg_gap_ = gap_s;
		cfg_daily_cap_ = daily_cap;
	}
	notify();
	post_task([this, tok, on, gap_s, daily_cap] {
		std::string json = "{\"moods_on\":" + std::string(on ? "true" : "false") + ",\"min_gap_s\":" +
				   std::to_string(gap_s) + ",\"daily_cap\":" + std::to_string(daily_cap) + "}";
		HttpResult r = http("POST", backend() + "/streamtools/api/pet/config",
				    {"Content-Type: application/json", "Authorization: Bearer " + tok}, json);
		if (r.status == 401) {
			signed_out(r);
			return;
		}
		if (!r.ok())
			warn("saving the reactions to chat: HTTP %ld %.200s", r.status, r.body.c_str());
		{
			std::lock_guard<std::mutex> g(m_);
			cfg_at_ = -1e9;   // (read it back from the site on the next look)
		}
		fetch_config();
		notify();
	});
}

// The page looked (again: its Recheck button): the rewards are put right now, or soon. The title it
// passes is the one it shows; the hub works out the one wanted itself (want_titles).
void Hub::check_reward(const std::string &kind, const std::string &title, bool again)
{
	(void)kind;
	(void)title;
	std::lock_guard<std::mutex> g(m_);
	if (!acct_.valid())
		return;
	if (again ? now_s() - rewards_done_ < 3 : now_s() - rewards_done_ < 60)
		return;
	if (rewards_due_ < 0 || rewards_due_ > now_s() + 0.5)
		rewards_due_ = now_s() + (again ? 0 : 0.5);
}

// Makes a reward (once reconcile_rewards has found that there's none): its title, the streamer's
// price, and the kind's color and cooldown (REWARD_KINDS). Its id is kept.
void Hub::make_reward(const std::string &kind, const std::string &pf, const std::string &title, long long cost)
{
	std::string uid, out, key;
	{
		std::lock_guard<std::mutex> g(m_);
		uid = plat(pf).user_id;
		key = channel_key(pf);
	}
	if (pf != "kick" && !safe_id(uid)) {
		set_reward(kind, pf, title, Reward::Failed, "Sign in again, then try again.");
		return;
	}
	Data b = data_new();
	obs_data_set_string(b.get(), "title", title.c_str());
	const RewardKind *rk = reward_kind(kind);
	if (!rk)
		rk = &REWARD_KINDS[0];
	obs_data_set_int(b.get(), "cost", clamp_reward_cost(cost));
	obs_data_set_bool(b.get(), "should_redemptions_skip_request_queue", true);
	obs_data_set_string(b.get(), "background_color", rk->color);
	long c;
	if (pf == "kick") {
		obs_data_set_bool(b.get(), "is_enabled", true);
		c = kick_api("POST", "/channels/rewards", obs_data_get_json(b.get()), &out);
	} else {
		obs_data_set_bool(b.get(), "is_global_cooldown_enabled", true);
		obs_data_set_int(b.get(), "global_cooldown_seconds", rk->cooldown);
		c = helix("POST", "/channel_points/custom_rewards?broadcaster_id=" + uid, obs_data_get_json(b.get()), &out);
	}
	RewardLook lk;
	if (c == 200 || c == 201) {
		has_title(out, title, &lk);   // (the answer is the new reward)
		if (lk.id.empty()) {          // (Kick may answer with the reward itself, not a list)
			Data d = data_json(out);
			Data one(d ? obs_data_get_obj(d.get(), "data") : nullptr);
			if (one)
				lk.id = str(one.get(), "id");
		}
		info("made the %s channel-point reward \"%s\" (id %s)", pname(pf).c_str(), title.c_str(), lk.id.c_str());
		if (!lk.id.empty() && !key.empty()) {
			std::lock_guard<std::mutex> g(m_);
			RewardKept &k = kept_[key][kind];
			k.id = lk.id;
			k.titles.insert(k.titles.begin(), title);
		}
		save_kept();
		set_reward(kind, pf, title, Reward::Made, "", lk);
	} else if (c == 403) {
		set_reward(kind, pf, title, Reward::NotAllowed);
	} else {
		warn("making the %s channel-point reward: HTTP %ld %.200s", pname(pf).c_str(), c, out.c_str());
		std::string why = c == 400 && (out.find("DUPLICATE") != std::string::npos || out.find("already") != std::string::npos)
					  ? pname(pf) + " already has a reward called “" + title + "”. Press Recheck."
				  : c == 400 && out.find("title") != std::string::npos
					  ? pname(pf) + " didn't accept that title. Try a shorter one (45 letters at most), or another word."
					  : pname(pf) + " said no. Try again in a moment.";
		set_reward(kind, pf, title, Reward::Failed, why);
		std::lock_guard<std::mutex> g(m_);
		rewards_due_ = now_s() + 5;   // (look again: a duplicate is then found and kept)
	}
}

// Create Reward on the page: puts the rewards right, and makes this kind's where there's none.
void Hub::ensure_reward(const std::string &kind, const std::string &title, long long cost)
{
	(void)title;
	std::vector<std::string> pfs = platforms_on(true);
	{
		std::lock_guard<std::mutex> g(m_);
		RewardSlot &sl = rewards_[kind];
		for (auto &pf : pfs)
			if (sl.on[pf].r != Reward::There && sl.on[pf].r != Reward::Made)
				sl.on[pf] = {Reward::Checking, ""};
	}
	notify();
	post_task([this, kind, cost] { reconcile_rewards(kind, cost); });
}

// ------------------------------------------------------------------ which reward is which

void Hub::rewards_changed(double delay_s)
{
	std::lock_guard<std::mutex> g(m_);
	double at = now_s() + std::max(0.0, delay_s);
	rewards_due_ = at;   // (a later change moves it later: typing a name renames once, at the end)
}

std::string Hub::reward_title(const std::string &kind)
{
	std::lock_guard<std::mutex> g(m_);
	auto w = want_titles();
	auto it = w.find(kind);
	return it == w.end() ? std::string() : it->second.title;
}

std::map<std::string, Hub::WantTitle> Hub::want_titles()
{
	std::vector<PetClient::RewardInfo> all;
	std::set<std::string> names;   // (the same pet in several sources, one per scene, is still one pet)
	for (auto *p : pets_) {
		PetClient::RewardInfo i = p->reward_info();
		if (i.names.empty())
			continue;
		for (auto &n : i.names) {
			if (trim(n).empty())
				return {};   // (a pet whose name isn't known yet: wait for it)
			names.insert(lower(trim(n)));
		}
		all.push_back(std::move(i));
	}
	if (all.empty())
		return {};
	// several sources: the titles of the one first by name (one reward of each kind for all of them)
	std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.source < b.source; });
	const PetClient::RewardInfo &first = all[0];
	std::string name = names.size() == 1 ? trim(first.names[0]) : std::string("a pet");
	std::map<std::string, WantTitle> out;
	for (const RewardKind &rk : REWARD_KINDS) {
		auto t = first.tmpl.find(rk.kind);
		std::string tmpl = t == first.tmpl.end() || trim(t->second).empty() ? std::string(rk.title) : t->second;
		std::string title = rewards::fill(tmpl, name);
		if (!title.empty())
			out[rk.kind] = {title, tmpl};
	}
	return out;
}

std::string Hub::channel_key(const std::string &pf)
{
	const Platform &P = plat(pf);
	if (!P.on())
		return "";
	std::string who = !P.user_id.empty() ? P.user_id : lower(P.login);
	return who.empty() ? "" : pf + ":" + who;
}

// rewards.json: {"channels": {"twitch:123": {"pet": {"id": "...", "titles": "Pet Yuki\nPet Mochi"}}}}
void Hub::load_kept()
{
	if (kept_loaded_)
		return;
	kept_loaded_ = true;
	Data d(obs_data_create_from_json_file_safe(config_path("rewards.json").c_str(), "bak"));
	Data ch(d ? obs_data_get_obj(d.get(), "channels") : nullptr);
	if (!ch)
		return;
	for (obs_data_item_t *it = obs_data_first(ch.get()); it; obs_data_item_next(&it)) {
		Data kinds(obs_data_item_get_obj(it));
		if (!kinds)
			continue;
		std::string key = obs_data_item_get_name(it);
		for (const RewardKind &rk : REWARD_KINDS) {
			Data one(obs_data_get_obj(kinds.get(), rk.kind));
			if (!one)
				continue;
			RewardKept k;
			k.id = str(one.get(), "id");
			for (auto &t : split(str(one.get(), "titles"), '\n'))
				if (!trim(t).empty())
					k.titles.push_back(t);
			if (!k.id.empty())
				kept_[key][rk.kind] = k;
		}
	}
}

void Hub::save_kept()
{
	Data d = data_new(), ch = data_new();
	{
		std::lock_guard<std::mutex> g(m_);
		for (auto &[key, kinds] : kept_) {
			Data kd = data_new();
			for (auto &[kind, k] : kinds) {
				Data one = data_new();
				obs_data_set_string(one.get(), "id", k.id.c_str());
				std::string titles;
				for (size_t i = 0; i < k.titles.size() && i < 8; i++)
					titles += (i ? "\n" : "") + k.titles[i];
				obs_data_set_string(one.get(), "titles", titles.c_str());
				obs_data_set_obj(kd.get(), kind.c_str(), one.get());
			}
			obs_data_set_obj(ch.get(), key.c_str(), kd.get());
		}
	}
	obs_data_set_obj(d.get(), "channels", ch.get());
	os_mkdirs(config_path("").c_str());
	obs_data_save_json_safe(d.get(), config_path("rewards.json").c_str(), "tmp", "bak");
}

// A redemption's kind: by the reward's id (Twitch), else its title (the one wanted now, or one this
// OBS gave it before). "" if it isn't one of the pets'.
std::string Hub::redeem_kind(const std::string &pf, const std::string &id, const std::string &title)
{
	std::lock_guard<std::mutex> g(m_);
	load_kept();
	std::string key = channel_key(pf);
	auto ch = kept_.find(key);
	if (!id.empty()) {
		if (ch != kept_.end())
			for (auto &[kind, k] : ch->second)
				if (k.id == id)
					return kind;
		for (const RewardKind &rk : REWARD_KINDS) {
			auto c = conflict_ids_.find(key + "|" + rk.kind);
			if (c != conflict_ids_.end() && std::find(c->second.begin(), c->second.end(), id) != c->second.end())
				return rk.kind;
		}
	}
	for (auto &[kind, w] : want_titles())
		if (rewards::same(w.title, title))
			return kind;
	if (ch != kept_.end())
		for (auto &[kind, k] : ch->second)
			for (auto &t : k.titles)
				if (rewards::same(t, title))
					return kind;
	return "";
}

// A channel's rewards ({"data": [...]}, Helix's and Kick's alike) -> each one's id, title and color,
// and how it looks (by id)
static std::vector<rewards::Have> rewards_in(const std::string &json, std::map<std::string, RewardLook> &looks)
{
	std::vector<rewards::Have> out;
	Data d = data_json(json);
	obs_data_array_t *arr = d ? obs_data_get_array(d.get(), "data") : nullptr;
	for (size_t i = 0; arr && i < obs_data_array_count(arr); i++) {
		obs_data_t *it = obs_data_array_item(arr, i);
		rewards::Have h;
		h.id = str(it, "id");
		h.title = str(it, "title");
		h.color = str(it, "background_color");
		if (!h.id.empty()) {
			RewardLook lk;
			lk.img = biggest_url(it, "image");
			lk.custom = !lk.img.empty();
			if (lk.img.empty())
				lk.img = biggest_url(it, "default_image");
			lk.color = h.color;
			lk.id = h.id;
			lk.cost = obs_data_get_int(it, "cost");
			looks[h.id] = lk;
			out.push_back(h);
		}
		obs_data_release(it);
	}
	obs_data_array_release(arr);
	return out;
}

// Puts each kind's reward right on every channel: finds which reward it is (rewards::plan), renames
// it when the pets' name or the title changed, and makes it only for Create Reward (make_kind). One
// at a time (the worker), and only while OBS is up: a scene collection that's closing or loading has
// half its pets.
void Hub::reconcile_rewards(const std::string &make_kind, long long make_cost)
{
	std::map<std::string, WantTitle> want;
	std::vector<std::string> pfs = platforms_on(true);
	{
		std::lock_guard<std::mutex> g(m_);
		if (settings_obs_phase() != ObsPhase::Up) {
			rewards_due_ = now_s() + 3;
			return;
		}
		rewards_done_ = now_s();
		load_kept();
		want = want_titles();
		for (auto &[kind, w] : want) {
			RewardSlot &sl = rewards_[kind];
			if (sl.title != w.title)
				sl.on.clear();
			sl.title = w.title;
			sl.checked = now_s();
		}
	}
	if (want.empty() || pfs.empty())
		return;
	notify();
	for (auto &pf : pfs) {
		std::string uid, key;
		{
			std::lock_guard<std::mutex> g(m_);
			uid = plat(pf).user_id;
			key = channel_key(pf);
		}
		if (key.empty() || (pf != "kick" && !safe_id(uid)))
			continue;
		std::string all, mine;
		long st = pf == "kick" ? kick_api("GET", "/channels/rewards", "", &all)
				       : helix("GET", "/channel_points/custom_rewards?broadcaster_id=" + uid, "", &all);
		if (st != 200) {
			for (auto &[kind, w] : want)
				set_reward(kind, pf, w.title, st == 403 ? Reward::NotAllowed : make_kind == kind ? Reward::Failed : Reward::Unknown,
					   st == 403 ? "" : "Couldn't reach " + pname(pf) + ". Try again in a moment.");
			if (st != 403 && st != 401) {
				warn("reading the %s channel's rewards: HTTP %ld %.200s", pname(pf).c_str(), st, all.c_str());
				std::lock_guard<std::mutex> g(m_);
				rewards_due_ = now_s() + 60;
			}
			continue;
		}
		std::map<std::string, RewardLook> looks;
		std::vector<rewards::Have> have = rewards_in(all, looks);
		if (pf != "kick") {   // (which of them OBSPETS made: only those may it rename)
			std::map<std::string, RewardLook> unused;
			if (helix("GET", "/channel_points/custom_rewards?broadcaster_id=" + uid + "&only_manageable_rewards=true", "", &mine) == 200)
				for (auto &m : rewards_in(mine, unused))
					for (auto &h : have)
						if (h.id == m.id)
							h.ours = true;
		}
		std::vector<std::string> taken;   // (ids that are a kind's already: never another's)
		{
			std::lock_guard<std::mutex> g(m_);
			for (auto &[kind, k] : kept_[key])
				if (std::any_of(have.begin(), have.end(), [&](const rewards::Have &h) { return h.id == k.id; }))
					taken.push_back(k.id);
		}
		for (const RewardKind &rk : REWARD_KINDS) {
			auto wi = want.find(rk.kind);
			if (wi == want.end())
				continue;
			const std::string kind = rk.kind, &title = wi->second.title;
			rewards::Want w;
			w.title = title;
			w.tmpl = wi->second.tmpl;
			w.color = rk.color;
			w.can_tell_ours = pf != "kick";
			{
				std::lock_guard<std::mutex> g(m_);
				auto k = kept_[key].find(kind);
				if (k != kept_[key].end()) {
					w.stored_id = k->second.id;
					w.known = k->second.titles;
				}
				conflict_ids_.erase(key + "|" + kind);
			}
			for (auto &id : taken)
				if (id != w.stored_id)
					w.taken.push_back(id);
			rewards::Plan p = rewards::plan(w, have);
			auto keep = [&](const std::string &id, const std::string &as) {
				std::lock_guard<std::mutex> g(m_);
				RewardKept &k = kept_[key][kind];
				if (k.id != id)
					info("the %s reward on %s is \"%s\" (id %s)", kind.c_str(), pname(pf).c_str(), as.c_str(), id.c_str());
				k.id = id;
				k.titles.erase(std::remove_if(k.titles.begin(), k.titles.end(), [&](const std::string &t) { return rewards::same(t, as); }),
					       k.titles.end());
				k.titles.insert(k.titles.begin(), as);
				taken.push_back(id);
			};
			RewardLook lk = looks.count(p.id) ? looks[p.id] : RewardLook{};
			if (p.act == rewards::Act::Keep) {
				keep(p.id, title);
				set_reward(kind, pf, title, Reward::There, "", lk);
			} else if (p.act == rewards::Act::Rename) {
				Data b = data_new();
				obs_data_set_string(b.get(), "title", title.c_str());
				std::string out;
				long c = !safe_id(p.id) ? 0
					 : pf == "kick" ? kick_api("PATCH", "/channels/rewards/" + p.id, obs_data_get_json(b.get()), &out)
							: helix("PATCH", "/channel_points/custom_rewards?broadcaster_id=" + uid + "&id=" + p.id,
								obs_data_get_json(b.get()), &out);
				if (c == 200 || c == 204) {
					info("renamed the %s channel-point reward \"%s\" to \"%s\"", pname(pf).c_str(), p.from.c_str(), title.c_str());
					keep(p.id, p.from);   // (a redeem under the old title still counts, while Twitch catches up)
					keep(p.id, title);
					set_reward(kind, pf, title, Reward::There, "", lk);
				} else {
					warn("renaming the %s channel-point reward \"%s\" to \"%s\": HTTP %ld %.200s", pname(pf).c_str(),
					     p.from.c_str(), title.c_str(), c, out.c_str());
					keep(p.id, p.from);   // (it's still this kind's: its redeems still reach the pets)
					std::string why =
						c == 403 ? "“" + p.from + "” wasn't made by OBSPETS, so " + pname(pf) +
								   " only lets you rename it to “" + title + "” on " + pname(pf) + "'s own site."
						: c == 400 && (out.find("DUPLICATE") != std::string::npos || out.find("already") != std::string::npos)
							? pname(pf) + " already has another reward called “" + title +
								  "”, so “" + p.from + "” keeps its name. Rename or delete that one, then press Recheck."
						: c == 400 ? pname(pf) + " didn't accept “" + title + "”. Try a shorter title (45 letters at most)."
							   : "Couldn't rename “" + p.from + "” on " + pname(pf) + " yet. It tries again in a minute.";
					set_reward(kind, pf, title, Reward::Failed, why, lk);
					if (c != 403 && c != 400) {
						std::lock_guard<std::mutex> g(m_);
						rewards_due_ = now_s() + 60;
					}
				}
			} else if (p.act == rewards::Act::Conflict) {
				std::string names;
				for (size_t i = 0; i < p.candidates.size(); i++)
					names += (i ? ", “" : "“") + p.candidates[i] + "”";
				warn("the %s channel has %zu OBSPETS rewards that could be the %s reward: %s", pname(pf).c_str(),
				     p.candidates.size(), kind.c_str(), names.c_str());
				{
					std::lock_guard<std::mutex> g(m_);
					conflict_ids_[key + "|" + kind] = p.ids;
				}
				set_reward(kind, pf, title, Reward::Failed,
					   pname(pf) + " has more than one OBSPETS reward for this: " + names +
						   ". Delete the ones you don't want on " + pname(pf) + ", then press Recheck. Redeems of any of them still work.");
			} else if (make_kind == kind) {
				{
					std::lock_guard<std::mutex> g(m_);
					kept_[key].erase(kind);   // (the one it kept is gone)
				}
				make_reward(kind, pf, title, make_cost);
			} else {
				set_reward(kind, pf, title, Reward::Missing);
			}
		}
		save_kept();
	}
	notify();
}

void Hub::set_reward_cost(const std::string &kind, const std::string &title, long long cost)
{
	std::vector<std::string> pfs = platforms_on(true);
	if (pfs.empty() || title.empty())
		return;
	cost = clamp_reward_cost(cost);
	post_task([this, kind, title, pfs, cost] {
		for (auto &pf : pfs) {
			RewardLook lk;
			Reward now = look_reward(pf, title, &lk);
			if (now != Reward::There || lk.id.empty() || lk.cost == cost) {
				if (now == Reward::There || now == Reward::Missing || now == Reward::NotAllowed)
					set_reward(kind, pf, title, now, "", lk);
				continue;
			}
			std::string uid, out;
			{
				std::lock_guard<std::mutex> g(m_);
				uid = plat(pf).user_id;
			}
			Data b = data_new();
			obs_data_set_int(b.get(), "cost", cost);
			long c;
			if (pf == "kick") {
				if (!safe_id(lk.id))
					continue;
				c = kick_api("PATCH", "/channels/rewards/" + lk.id, obs_data_get_json(b.get()), &out);
			} else {
				if (!safe_id(uid) || !safe_id(lk.id))
					continue;
				c = helix("PATCH", "/channel_points/custom_rewards?broadcaster_id=" + uid + "&id=" + lk.id,
					  obs_data_get_json(b.get()), &out);
			}
			if (c == 200 || c == 204) {
				info("set the %s channel-point reward \"%s\" to %lld points", pname(pf).c_str(), title.c_str(), cost);
				lk.cost = cost;
				set_reward(kind, pf, title, Reward::There, "", lk);
			} else {
				warn("setting the price of the %s channel-point reward: HTTP %ld %.200s", pname(pf).c_str(), c, out.c_str());
				// Twitch lets an app change only the rewards it made
				std::string why = c == 403 ? "This reward wasn't made by OBSPETS, so " + pname(pf) +
								     " only lets you change its price on " + pname(pf) + "'s own site."
							   : pname(pf) + " didn't take the new price. Try again in a moment.";
				set_reward(kind, pf, title, Reward::Failed, why, lk);
			}
		}
	});
}

ChatTry Hub::try_chat(PetClient *pet, const std::string &user, const std::string &text)
{
	ChatTry out;
	std::string tok, login;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!acct_.valid()) {
			out.error = "Sign in on the Account page first: the AI that reads chat runs on your Stream Tools account.";
			return out;
		}
		auto it = profiles_.find(pet);
		if (it != profiles_.end())
			out.prof = it->second;
		else if (PetClient *mp = mood_pet())
			out.prof = profiles_[mp];
		out.prof.allow_delete = out.prof.allow_delete && cfg_allow_delete_;   // (Auto mod: off here or on the site)
		tok = acct_.api_token;
		login = acct_.twitch.on() ? acct_.twitch.login : acct_.kick.on() ? acct_.kick.login : acct_.youtube.login;
	}
	const MoodProfile &prof = out.prof;
	Data body = data_new();
	obs_data_array_t *arr = obs_data_array_create();
	{
		Data o = data_new();
		obs_data_set_string(o.get(), "user", user.c_str());
		obs_data_set_string(o.get(), "text", text.c_str());
		obs_data_set_bool(o.get(), "new", true);
		obs_data_array_push_back(arr, o.get());
	}
	obs_data_set_array(body.get(), "lines", arr);
	obs_data_array_release(arr);
	obs_data_set_string(body.get(), "name", prof.name.c_str());
	obs_data_set_string(body.get(), "describe", prof.describe.c_str());
	obs_data_set_string(body.get(), "pronouns", prof.pronouns.c_str());
	obs_data_set_string(body.get(), "personality", prof.personality.c_str());
	obs_data_set_string(body.get(), "state", prof.state.c_str());
	if (!prof.skip.empty()) {
		obs_data_array_t *sk = obs_data_array_create();
		for (auto &k : prof.skip) {
			Data o = data_new();
			obs_data_set_string(o.get(), "kind", k.c_str());
			obs_data_array_push_back(sk, o.get());
		}
		obs_data_set_array(body.get(), "skip", sk);
		obs_data_array_release(sk);
	}
	obs_data_set_string(body.get(), "channel", login.c_str());
	obs_data_set_bool(body.get(), "test", true);
	std::string json = obs_data_get_json(body.get());

	// (the settings server waits ~6 s for its requests when OBS closes: stay inside that)
	HttpResult r;
	Data d;
	for (int tries = 0; tries < 2; tries++) {
		r = http("POST", backend() + "/streamtools/api/pet/mood", {"Content-Type: application/json", "Authorization: Bearer " + tok}, json, 5);
		d = data_json(r.body);
		if (r.status == 429 && d && str(d.get(), "error") == "too_soon" && tries == 0) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1500));   // (chat was asked about a moment ago)
			continue;
		}
		break;
	}
	if (r.status == 401) {
		out.error = "This OBS isn't signed in any more. Sign in again on the Account page.";
		return out;
	}
	if (!r.ok()) {
		std::string err = d ? str(d.get(), "error") : "", msg = d ? str(d.get(), "message") : "";
		if (!r.status)
			out.error = "Can't reach sindruid.com right now. Check your connection and try again.";
		else if (err == "paused" && str(d.get(), "reason") == "credit") {
			out.error = "Your credit is used up, so the AI can't look at chat. Add credit on sindruid.com/streamtools/obspets, then try again.";
			bool changed;
			{
				std::lock_guard<std::mutex> g(m_);
				changed = set_credit(0);
				cfg_at_ = -1e9;
			}
			if (changed)
				notify();
		} else if (err == "paused" && !msg.empty())
			out.error = "Chat reactions are paused: " + msg;
		else if (err == "too_soon")
			out.error = "Chat was just checked. Try again in a couple of seconds.";
		else
			out.error = msg.empty() ? "The AI didn't answer. Try again." : msg;
		return out;
	}
	out.kind = d ? str(d.get(), "kind") : "";
	if (out.kind.empty())
		out.kind = "none";
	out.why = d ? str(d.get(), "why") : "";
	out.score = mood_score(out.kind, d && obs_data_has_user_value(d.get(), "score") ? obs_data_get_int(d.get(), "score") : -1);
	out.del = d && obs_data_get_bool(d.get(), "delete") && prof.allow_delete;
	if (out.del)
		out.kind = "yank";
	info("chat tester: %s%s", out.kind.c_str(), out.del ? " (Auto mod would delete it)" : "");
	return out;
}

// ------------------------------------------------------------------ badges for Sintools Chat

// Every badge picture a chat in `channel` can show, as {"set/version": url}: Twitch's global ones,
// then the channel's own (subscriber months, bits, ...). Helix needs a Twitch sign-in, so "{}"
// without one. Asked by a chat page from the chat server's thread; fetched on the worker; kept for an hour.
std::string Hub::chat_badges(const std::string &channel)
{
	if (!channel.empty() && !safe_id(channel, 25))
		return "{}";   // (not a Twitch name)
	{
		std::lock_guard<std::mutex> g(m_);
		if (!acct_.valid() || !acct_.twitch.on())
			return "{}";
		auto it = badges_.find(channel);
		if (it != badges_.end() && now_s() - it->second.first < 3600)
			return it->second.second;
	}
	auto done = std::make_shared<std::promise<std::string>>();
	std::future<std::string> got = done->get_future();
	post_task([this, channel, done] {
		Data out = data_new();
		auto add = [&](const std::string &body) {
			Data d = data_json(body);
			obs_data_array_t *sets = d ? obs_data_get_array(d.get(), "data") : nullptr;
			for (size_t i = 0; sets && i < obs_data_array_count(sets); i++) {
				Data set(obs_data_array_item(sets, i));
				std::string sid = str(set.get(), "set_id");
				obs_data_array_t *vs = obs_data_get_array(set.get(), "versions");
				for (size_t j = 0; vs && j < obs_data_array_count(vs); j++) {
					Data v(obs_data_array_item(vs, j));
					obs_data_set_string(out.get(), (sid + "/" + str(v.get(), "id")).c_str(), str(v.get(), "image_url_2x").c_str());
				}
				obs_data_array_release(vs);
			}
			obs_data_array_release(sets);
		};
		std::string body, uid, login;
		{
			std::lock_guard<std::mutex> g(m_);
			uid = acct_.twitch.user_id;
			login = lower(acct_.twitch.login);
		}
		bool ok = helix("GET", "/chat/badges/global", "", &body) == 200;
		if (ok)
			add(body);
		if (!channel.empty() && channel != login) {
			uid.clear();
			if (helix("GET", "/users?login=" + channel, "", &body) == 200) {
				Data d = data_json(body);
				obs_data_array_t *a = d ? obs_data_get_array(d.get(), "data") : nullptr;
				if (a && obs_data_array_count(a) > 0) {
					Data u(obs_data_array_item(a, 0));
					uid = str(u.get(), "id");
				}
				obs_data_array_release(a);
			}
		}
		if (safe_id(uid) && helix("GET", "/chat/badges?broadcaster_id=" + uid, "", &body) == 200)
			add(body);   // (after the global ones, so the channel's own win)
		std::string json = obs_data_get_json(out.get());
		if (ok) {
			std::lock_guard<std::mutex> g(m_);
			badges_[channel] = {now_s(), json};
		}
		done->set_value(json);
	});
	// (in steps: once the hub stops, nothing answers, and the chat server must not wait on it)
	for (int i = 0; i < 80; i++) {
		if (got.wait_for(std::chrono::milliseconds(250)) == std::future_status::ready)
			return got.get();
		if (stop_)
			break;
	}
	return "{}";
}

// ------------------------------------------------------------------ the worker

void Hub::worker_loop()
{
	while (!stop_) {
		std::function<void()> task;
		{
			std::unique_lock<std::mutex> lk(m_);
			cv_.wait_for(lk, std::chrono::milliseconds(250), [this] { return stop_ || !tasks_.empty(); });
			if (stop_)
				break;
			if (!tasks_.empty()) {
				task = std::move(tasks_.front());
				tasks_.pop_front();
			}
		}
		if (task) {
			task();
			continue;
		}
		poll_link();
		bool rewards_now = false;
		{
			std::lock_guard<std::mutex> g(m_);
			if (rewards_due_ > 0 && now_s() >= rewards_due_ && acct_.valid()) {
				rewards_due_ = -1;
				rewards_now = true;
			}
		}
		if (rewards_now)
			reconcile_rewards();
		if (sync_due_.exchange(false) || now_s() - synced_at_ > 60) {
			synced_at_ = now_s();
			sync_borrowed();
		}
		fetch_config();
		if (scopes_due_.exchange(false))
			for (auto &pf : platforms_on())
				check_scopes(pf);
	}
}

void Hub::mood_loop()
{
	while (!stop_) {
		mood_tick();
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
	}
}

// ------------------------------------------------------------------ moods

// The most chat lines a check sends: the newest, new or not (the backend keeps as many).
static const size_t CHAT_LINES = 100;

// A chat line from either platform (pf "" = a test line from the pet's window).
void Hub::hear(const std::string &pf, const std::string &user, const std::string &text, const std::string &color,
	       const std::string &id, bool trusted)
{
	std::string t = trim(text);
	if (t.empty()) {
		ChatSource::checked_all({id});
		return;
	}
	HubEvent e;
	e.t = HubEvent::T::Chat;
	e.user = user;
	e.text = t;
	broadcast(e);   // (busy chat keeps the pets awake, even without moods)
	// Lines no check will look at: a command for a bot, an ignored chatter, one pushed out before a
	// check got to it. An Sintools Chat waiting for Auto mod shows them now (told without m_ held).
	std::vector<std::string> unchecked;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!id.empty()) {
			recent_.push_back({id, lower(user)});
			while (recent_.size() > 300)
				recent_.pop_front();
		}
		bool skip = t[0] == '!';   // a command for a bot
		if (PetClient *mp = mood_pet(); mp && !skip) {
			auto &ig = profiles_[mp].ignore;
			skip = std::find(ig.begin(), ig.end(), lower(user)) != ig.end();
		}
		if (skip)
			unchecked.push_back(id);
		else
			keep_line({user, t.substr(0, 300), color, id, pf, trusted, true, false, now_s(), ++line_seq_}, unchecked);
	}
	ChatSource::checked_all(unchecked);
}

void Hub::keep_line(Line l, std::vector<std::string> &unchecked)
{
	lines_.push_back(std::move(l));
	while (lines_.size() > CHAT_LINES) {
		const Line &f = lines_.front();
		if (f.is_new) {
			if (now_s() - am_answered_at_ < 120)
				am_missed_++;   // (more than CHAT_LINES between two checks: Auto mod never saw it)
			if (!f.check_only)   // (text Sintools asked about isn't left unless it was checked)
				unchecked.push_back(f.id);
		}
		lines_.pop_front();
	}
}

std::string Hub::check_text(const std::string &pf, const std::string &user, const std::string &text)
{
	std::string t = trim(text);
	if (t.empty())
		return "";
	std::string id;
	std::vector<std::string> unchecked;
	{
		std::lock_guard<std::mutex> g(m_);
		HubStatus s;
		automod_state(s);
		if (s.automod_state != "running")
			return "";
		id = "obspets-check-" + std::to_string(line_seq_ + 1);
		std::string by = trim(user).empty() ? std::string("Someone") : trim(user);
		if (by.size() > 24) {   // (whole UTF-8 characters)
			size_t n = 24;
			while (n > 0 && (static_cast<unsigned char>(by[n]) & 0xC0) == 0x80)
				n--;
			by.resize(n);
		}
		// (at most 40 characters, like the names sindruid.com reads: the answer's `who` must match it)
		Line l{by + " (not in chat)", t.substr(0, 300), "", id, pf, false, true, false, now_s(), ++line_seq_};
		l.check_only = true;
		l.by = by;
		keep_line(std::move(l), unchecked);
	}
	ChatSource::checked_all(unchecked);
	return id;
}

// A check: one question for everything new, as soon as the account's pace allows (at once when
// nothing was asked in the last few seconds, else when that time is up). Each one is an Auto mod
// check, and also asks what the pet would do and how much that's worth (which decides whether its
// sound is heard: mood-pace.hpp). While no pet is on screen, the check only looks for deletes.
void Hub::mood_tick()
{
	MoodProfile prof;
	std::string tok, login, personality;
	Data body = data_new();
	std::vector<Line> batch;
	std::vector<std::string> only;   // the reactions worth asking about now (empty: every one)
	bool nothing = false;            // none: don't ask at all
	bool full = false;               // it could react: the lines count as judged
	bool mod = false;                // Auto mod looks at this one
	bool rip = false;                // the pet rips Auto mod's delete out on stream, this time
	long long first = 0;             // lines no check had seen (what Auto mod checked, once it's answered)
	long long told_checked = 0, told_deleted = 0;   // the counts this one tells sindruid.com
	double asked = 0;                // when (a reaction counts from then, so the next ask isn't held back by the answer's delay)
	// The lines Auto mod is done with and left, or will never ask about: every Sintools Chat waiting
	// for it hears of them when this returns, by whichever way (so after m_ is let go).
	std::vector<std::string> passed;
	struct Tell {
		std::vector<std::string> &ids;
		~Tell() { ChatSource::checked_all(ids); }
	} tell{passed};
	{
		std::lock_guard<std::mutex> g(m_);
		PetClient *mp = mood_pet();
		if (!mp || !acct_.valid() || !cfg_moods_on_)
			return;
		prof = profiles_[mp];
		if (!prof.on)
			return;
		// Auto mod is on when any Pet has it on: it deletes for the whole channel, whichever Pet
		// acts chat out
		prof.allow_delete = std::any_of(profiles_.begin(), profiles_.end(), [](const auto &kv) { return kv.second.on && kv.second.allow_delete; });
		if (prof.automod_only && !(prof.allow_delete && cfg_allow_delete_ && !cfg_automod_.empty()))
			return;   // (only Auto mod would use it, and it can't delete anything)
		bool any = std::any_of(lines_.begin(), lines_.end(), [](const Line &l) { return l.is_new; });
		double t = now_s();
		if (!any || t < last_ask_ + cfg_gap_ || t < paused_until_)
			return;
		last_ask_ = asked = t;
		// Only ask about what could still happen, so the model reads a shorter menu (and nothing is
		// asked when nothing could): off screen, only Auto mod's deletes matter.
		bool can_delete = prof.allow_delete && cfg_allow_delete_ && !cfg_automod_.empty();
		if (!prof.automod_only && !mp->on_screen()) {
			if (can_delete)
				only = {"yank"};
			else
				nothing = true;
		}
		full = !prof.automod_only && only.empty();
		mod = can_delete;
		if (nothing) {   // (what's new now is context for the next question)
			for (auto &l : lines_) {
				if (l.is_new)
					passed.push_back(l.id);
				l.is_new = false;
			}
			return;
		}
		tok = acct_.api_token;
		login = acct_.twitch.on() ? acct_.twitch.login : acct_.kick.on() ? acct_.kick.login : acct_.youtube.login;
		personality = prof.personality;   // the character's own (set in the character editor)
		// New: what no check has seen. A check that could react also gets the last few seconds that
		// only Auto mod has seen (while the pet waited), so a line just before it isn't missed.
		obs_data_array_t *arr = obs_data_array_create();
		for (auto &l : lines_) {
			bool fresh = l.is_new || (full && !l.judged && t - l.at <= 15);
			if (l.is_new)
				first++;
			Data o = data_new();
			obs_data_set_string(o.get(), "user", l.user.c_str());
			obs_data_set_string(o.get(), "text", l.text.c_str());
			obs_data_set_bool(o.get(), "new", fresh);
			obs_data_array_push_back(arr, o.get());
			if (fresh)
				batch.push_back(l);
			l.is_new = false;
			if (full)
				l.judged = true;
		}
		obs_data_set_array(body.get(), "lines", arr);
		obs_data_array_release(arr);
		// what Auto mod did since the last answer, for the account's page (only OBS knows it)
		told_checked = am_report_checked_;
		told_deleted = am_report_deleted_;
		obs_data_set_int(body.get(), "checked", told_checked);
		obs_data_set_int(body.get(), "deleted", told_deleted);
		if (!last_kind_.empty()) {
			Data last = data_new();
			obs_data_set_string(last.get(), "kind", last_kind_.c_str());
			obs_data_set_double(last.get(), "ago", t - last_react_at_);
			obs_data_set_obj(body.get(), "last", last.get());
		}
	}
	obs_data_set_string(body.get(), "name", prof.name.c_str());
	obs_data_set_string(body.get(), "describe", prof.describe.c_str());
	obs_data_set_string(body.get(), "pronouns", prof.pronouns.c_str());
	obs_data_set_string(body.get(), "personality", personality.c_str());
	obs_data_set_string(body.get(), "state", prof.state.c_str());
	if (!prof.skip.empty()) {
		obs_data_array_t *sk = obs_data_array_create();
		for (auto &k : prof.skip) {
			Data o = data_new();
			obs_data_set_string(o.get(), "kind", k.c_str());
			obs_data_array_push_back(sk, o.get());
		}
		obs_data_set_array(body.get(), "skip", sk);
		obs_data_array_release(sk);
	}
	if (!only.empty()) {
		obs_data_array_t *on = obs_data_array_create();
		for (auto &k : only) {
			Data o = data_new();
			obs_data_set_string(o.get(), "kind", k.c_str());
			obs_data_array_push_back(on, o.get());
		}
		obs_data_set_array(body.get(), "only", on);
		obs_data_array_release(on);
	}
	obs_data_set_string(body.get(), "channel", login.c_str());

	HttpResult r = http("POST", backend() + "/streamtools/api/pet/mood", {"Content-Type: application/json", "Authorization: Bearer " + tok},
			    obs_data_get_json(body.get()), 12);
	Data d = data_json(r.body);
	std::string err = d ? str(d.get(), "error") : "";
	if (r.status == 401) {
		for (auto &b : batch)
			if (!b.check_only)   // (text Sintools asked about counts as left only once it's checked)
				passed.push_back(b.id);
		signed_out(r);
		return;
	}
	if (!r.ok()) {
		std::string note;
		double pause = 30;
		if (err == "paused" && d && str(d.get(), "reason") == "credit") {
			// out of credit: the status says so (credit_state), with where to add some. The config is
			// then read every minute, and credit coming back ends the pause at once.
			pause = 300;
			bool changed;
			{
				std::lock_guard<std::mutex> g(m_);
				changed = set_credit(0);
				cfg_at_ = -1e9;
			}
			if (changed) {
				warn("out of credit: no reactions to chat (or Auto mod) until some is added on sindruid.com/streamtools/obspets");
				notify();
			}
		} else if (err == "paused") {
			note = "Reactions to chat are paused: " + (d ? str(d.get(), "message") : "");
			pause = 300;
			std::lock_guard<std::mutex> g(m_);
			cfg_at_ = -1e9;   // the page may have changed: look again soon
		} else if (err == "too_soon") {
			pause = 1;   // (checks may be 1 s apart)
		} else {
			note = r.status ? "" : "Can't reach sindruid.com right now, so it isn't reacting to chat. It keeps trying.";
		}
		// Too soon, or the AI didn't answer: nothing was judged, so the next question asks about
		// those lines again (the ones still among the last 100, for a minute: a line the AI keeps
		// failing on isn't asked about for ever), and Auto mod doesn't skip them.
		bool again = err == "too_soon" || err == "model";
		double now = now_s();
		bool changed;
		{
			std::lock_guard<std::mutex> g(m_);
			if (again)
				for (auto &l : lines_)
					if (now - l.at < 60 && std::any_of(batch.begin(), batch.end(), [&](const Line &b) { return b.seq == l.seq; })) {
						l.is_new = true;
						l.judged = false;
					}
			// (the rest are never asked about again; text Sintools asked about isn't left unchecked)
			for (auto &b : batch)
				if (!b.check_only && std::none_of(lines_.begin(), lines_.end(), [&](const Line &l) { return l.seq == b.seq && l.is_new; }))
					passed.push_back(b.id);
			paused_until_ = now_s() + pause;
			changed = note != mood_note_;
			mood_note_ = note;
		}
		if (changed)
			notify();
		return;
	}
	bool had;
	{
		std::lock_guard<std::mutex> g(m_);
		had = !mood_note_.empty();
		mood_note_.clear();
		am_answered_at_ = now_s();
		am_report_checked_ -= std::min(am_report_checked_, told_checked);
		am_report_deleted_ -= std::min(am_report_deleted_, told_deleted);
		if (mod) {
			am_checked_ += first;
			am_report_checked_ += first;
		}
		// what's left after this one (0.9+ sites say): running low shows up without waiting for the config
		if (d && obs_data_has_user_value(d.get(), "credit_micro") && set_credit(obs_data_get_int(d.get(), "credit_micro")))
			had = true;
	}
	if (had)
		notify();
	std::string kind = str(d.get(), "kind"), who = str(d.get(), "who"), why = str(d.get(), "why");
	bool del = obs_data_get_bool(d.get(), "delete");

	// `who` must be someone in this batch (a model can't make up a name to show). Deletes: only a
	// message in this batch, never the broadcaster, a mod or a VIP, and only if this Pet allows it.
	const Line *viewer = nullptr;
	if (!who.empty())
		for (auto it = batch.rbegin(); it != batch.rend(); ++it)
			if (lower(it->user) == lower(who)) {
				viewer = &*it;
				break;
			}
	bool bad = del && viewer && !viewer->trusted && prof.allow_delete;
	bool remove = bad && !viewer->check_only && !viewer->id.empty() && !viewer->platform.empty();
	// Text Sintools asked about is flagged (Sintools doesn't read it out) when Auto mod picks it, and
	// along with a chatter it deletes when it's theirs: the same name from the same platform (a resub,
	// a redemption). A tip's name proves nothing, so it never counts as a chatter's. Nothing is
	// deleted anywhere for text that isn't in chat.
	std::vector<std::string> flagged;
	if (bad)
		for (auto &b : batch)
			if (b.check_only && (lower(b.user) == lower(viewer->user) ||
					     (remove && !b.platform.empty() && b.platform == viewer->platform && lower(b.by) == lower(viewer->user))))
				flagged.push_back(b.id);
	// The viewer's other lines go too. sindruid.com confirms a delete by judging the viewer's last few
	// lines together (spammers split one pitch over several: "Hey king, how's your day?" / "Make your
	// stream fire with <site>" / "To stop receiving messages, type !noads"), so all of those are the
	// spam, not just the newest. Only lines that were sent with this question (none newer, which no
	// check has judged), from the last few minutes.
	std::vector<Line> also;
	if (remove) {
		static const size_t CONFIRM_LINES = 5;   // (as many as src/mood.js's CONFIRM_LINES judges)
		std::lock_guard<std::mutex> g(m_);
		std::vector<const Line *> mine;
		for (auto &l : lines_)
			if (l.at <= asked && !l.check_only && lower(l.user) == lower(viewer->user) && l.platform == viewer->platform)
				mine.push_back(&l);
		if (mine.size() > CONFIRM_LINES)
			mine.erase(mine.begin(), mine.end() - CONFIRM_LINES);
		for (const Line *l : mine)
			if (!l->id.empty() && l->id != viewer->id && !l->trusted && asked - l->at <= 300 && !gone_.count(l->id))
				also.push_back(*l);
	}
	for (auto &b : batch)
		if ((!remove || (b.id != viewer->id && std::none_of(also.begin(), also.end(), [&](const Line &a) { return a.id == b.id; }))) &&
		    std::find(flagged.begin(), flagged.end(), b.id) == flagged.end())
			passed.push_back(b.id);
	if (!flagged.empty()) {
		info("Auto mod: flagged %zu message(s) from %s that Sintools asked about, so it doesn't read them out", flagged.size(),
		     viewer->user.c_str());
		for (auto &id : flagged)
			ChatSource::strike_all(id, false, false);
	}
	if (bad && viewer->check_only)
		return;   // (nothing in chat to delete or act out)
	if (viewer && viewer->check_only)
		viewer = nullptr;   // (a reaction to text in no chat: at nobody on screen)
	if (remove)
		kind = "yank";
	if (kind == "none" || kind.empty()) {
		info("mood: none%s%s", why.empty() ? "" : ": ", why.c_str());
		return;
	}
	if (prof.automod_only && !remove) {
		info("mood: %s (Auto mod only: nothing to act out)", kind.c_str());
		return;
	}
	{
		std::lock_guard<std::mutex> g(m_);
		// deleted while the model thought about it (a mod was quicker): never put it back on screen
		if (viewer && !viewer->id.empty() && gone_.count(viewer->id) && !ours_.count(viewer->id)) {
			info("mood: %s at a message that was deleted meanwhile: skipped", kind.c_str());
			for (auto &l : also)   // (a mod is on it: a chat waiting for Auto mod isn't kept waiting for these)
				passed.push_back(l.id);
			return;
		}
		// Auto mod's delete: ripped out on stream this time, or it just goes (Pet's "how often")
		if (remove)
			rip = prof.show_deletes && (prof.rip_pct >= 100 || (int)(rip_rng_() % 100) < prof.rip_pct);
		// (a delete the pet doesn't act out isn't a reaction: it doesn't hold the next one back)
		if (!remove || rip) {
			prev_kind_ = last_kind_;
			prev_react_at_ = last_react_at_;
			last_kind_ = kind;
			last_react_at_ = asked;
		}
		if (remove) {
			auto caught = [&](const Line &l) {
				yanked_[l.id] = l.platform;
				// (flagged again after a delete that didn't work: the same entry)
				if (std::none_of(automod_log_.begin(), automod_log_.end(), [&](const AutomodEntry &e) { return e.id == l.id; })) {
					AutomodEntry e;
					e.at = (double)time(nullptr);
					e.platform = l.platform;
					e.user = l.user;
					e.text = l.text;
					e.id = l.id;
					automod_log_.push_back(e);
					while (automod_log_.size() > 50)
						automod_log_.pop_front();
				}
			};
			for (auto &l : also)
				caught(l);
			caught(*viewer);
		}
	}
	int score = mood_score(kind, obs_data_has_user_value(d.get(), "score") ? obs_data_get_int(d.get(), "score") : -1);
	info("mood: %s, worth %d%s%s%s", kind.c_str(), score, viewer ? ", at " : "", viewer ? viewer->user.c_str() : "", remove ? " (deleting it)" : "");
	if (remove) {
		// the rest of the pitch just goes, in every Sintools Chat and on the platform (the pet rips one)
		if (!also.empty())
			info("Auto mod: deleting %zu more line(s) from %s", also.size(), viewer->user.c_str());
		for (auto &l : also) {
			ChatSource::strike_all(l.id, prof.hide_deletes, false);
			delete_message(l.id);
		}
		// Auto mod deletes it now, not when the pet gets there: nobody else in chat should read it
		// any longer than it takes to catch. An Sintools Chat keeps the line, crossed out (or its
		// text a bar: hide_deletes), for the pet to rip out (told first, so it never drops it on
		// the platform's delete event). Not ripped this time: every Sintools Chat drops it at once.
		ChatSource::strike_all(viewer->id, prof.hide_deletes, rip);
		delete_message(viewer->id);
		if (!rip)
			return;
	} else if (prof.automod_only) {
		return;
	}
	HubEvent e;
	e.t = HubEvent::T::Mood;
	e.kind = kind;
	if (viewer) {
		e.user = viewer->user;
		e.color = viewer->color;
		e.text = viewer->text;
		e.msg_id = viewer->id;
	}
	if (remove && prof.hide_deletes) {   // (what the pet carries, when it draws the line itself: blanks, struck through)
		e.text.clear();
		for (int i = 0; i < 16; i++)
			e.text += "\xC2\xA0";
	}
	e.remove = remove;
	e.score = score;
	std::lock_guard<std::mutex> g(m_);
	if (PetClient *mp = mood_pet())
		mp->hub_event(e);   // one pet acts it out (two pets doing the same thing looks odd)
}

// ------------------------------------------------------------------ Twitch

std::string Hub::chat_color(const std::string &user_id)
{
	{
		std::lock_guard<std::mutex> g(m_);
		auto it = colors_.find(user_id);
		if (it != colors_.end())
			return it->second;
	}
	std::string out, color;
	if (safe_id(user_id) && helix("GET", "/chat/color?user_id=" + user_id, "", &out) == 200) {
		Data d = data_json(out);
		obs_data_array_t *arr = d ? obs_data_get_array(d.get(), "data") : nullptr;
		if (arr && obs_data_array_count(arr)) {
			obs_data_t *it = obs_data_array_item(arr, 0);
			color = str(it, "color");
			obs_data_release(it);
		}
		obs_data_array_release(arr);
	}
	std::lock_guard<std::mutex> g(m_);
	if (colors_.size() > 5000)
		colors_.clear();   // (a long stream with many redeemers: start over rather than grow for ever)
	colors_[user_id] = color;
	return color;
}

bool Hub::subscribe_all(const std::string &session)
{
	std::string uid;
	{
		std::lock_guard<std::mutex> g(m_);
		uid = acct_.twitch.user_id;
	}
	struct Sub {
		const char *type, *version;
		std::vector<std::pair<const char *, std::string>> cond;
	};
	std::vector<Sub> subs = {
		{"channel.follow", "2", {{"broadcaster_user_id", uid}, {"moderator_user_id", uid}}},
		{"channel.subscribe", "1", {{"broadcaster_user_id", uid}}},
		{"channel.subscription.message", "1", {{"broadcaster_user_id", uid}}},
		{"channel.subscription.gift", "1", {{"broadcaster_user_id", uid}}},
		{"channel.cheer", "1", {{"broadcaster_user_id", uid}}},
		{"channel.raid", "1", {{"to_broadcaster_user_id", uid}}},
		{"channel.channel_points_custom_reward_redemption.add", "1", {{"broadcaster_user_id", uid}}},
		{"channel.chat.message", "1", {{"broadcaster_user_id", uid}, {"user_id", uid}}},
		// deletions, so the pet never puts a deleted message back on screen (same scope as chat)
		{"channel.chat.message_delete", "1", {{"broadcaster_user_id", uid}, {"user_id", uid}}},
		{"channel.chat.clear_user_messages", "1", {{"broadcaster_user_id", uid}, {"user_id", uid}}},
		{"channel.chat.clear", "1", {{"broadcaster_user_id", uid}, {"user_id", uid}}},
	};
	int ok = 0;
	for (auto &s : subs) {
		Data b = data_new(), cond = data_new(), tr = data_new();
		obs_data_set_string(b.get(), "type", s.type);
		obs_data_set_string(b.get(), "version", s.version);
		for (auto &c : s.cond)
			obs_data_set_string(cond.get(), c.first, c.second.c_str());
		obs_data_set_obj(b.get(), "condition", cond.get());
		obs_data_set_string(tr.get(), "method", "websocket");
		obs_data_set_string(tr.get(), "session_id", session.c_str());
		obs_data_set_obj(b.get(), "transport", tr.get());
		std::string out;
		long st = helix("POST", "/eventsub/subscriptions", obs_data_get_json(b.get()), &out);
		if (st == 202)
			ok++;
		else
			warn("Twitch: couldn't listen for %s (HTTP %ld): %.200s", s.type, st, out.c_str());
	}
	info("Twitch: listening for %d of %d kinds of events", ok, (int)subs.size());
	return ok > 0;
}

// Stream activity to Sintools Chat (chats with "Stream activity" on show it as a line of its own).
// With Sintools loaded, Sintools sends its Activity dock's instead. kind: e's, unless given; text:
// what happened, unless given
static void activity_to_chat(const std::string &platform, const HubEvent &e, std::string kind = "", std::string text = "",
			     const std::string &msg = "")
{
	if (ov::other_loaded())
		return;
	auto many = [](long long n, const char *one, const char *more) { return std::to_string(n) + " " + (n == 1 ? one : more); };
	ov::Activity a;
	a.platform = platform;
	a.name = e.user;
	a.color = e.color;
	a.msg = msg;
	if (e.t == HubEvent::T::Redeem) {
		kind = "redeem";
	} else if (e.t != HubEvent::T::Alert) {
		return;
	}
	if (kind.empty())
		kind = e.kind;
	if (kind == "gift" && e.n > 1)
		kind = "bomb";
	static const std::map<std::string, std::pair<const char *, std::string>> what = {
		{"follow", {"Follow", "followed"}}, {"sub", {"Sub", "subscribed"}}, {"resub", {"Resub", "resubscribed"}},
		{"gift", {"Gift sub", "gifted a sub"}}, {"bomb", {"Gift bomb", ""}}, {"bits", {"Cheer", ""}},
		{"kicks", {"Kicks", ""}}, {"raid", {"Raid", ""}}, {"host", {"Host", ""}}, {"redeem", {"Redemption", ""}},
	};
	auto it = what.find(kind);
	if (it == what.end())
		return;
	a.kind = kind;
	a.label = it->second.first;
	if (text.empty()) {
		text = it->second.second;
		if (kind == "follow" && platform == "youtube")
			text = "subscribed"; // (a YouTube "follow" is a free subscription)
		else if (kind == "bomb")
			text = "gifted " + many(e.n, "sub", "subs");
		else if (kind == "bits")
			text = "cheered " + many(e.n, "bit", "bits");
		else if (kind == "kicks")
			text = "sent " + many(e.n, "Kick", "Kicks");
		else if (kind == "raid")
			text = "raided with " + many(e.n, "viewer", "viewers");
		else if (kind == "host")
			text = "hosted with " + many(e.n, "viewer", "viewers");
		else if (kind == "redeem")
			text = "redeemed " + e.title;
	}
	a.text = text;
	ov::engine_activity(a);
}

void Hub::handle_notification(obs_data_t *payload)
{
	obs_data_t *sub = obs_data_get_obj(payload, "subscription");
	obs_data_t *ev = obs_data_get_obj(payload, "event");
	std::string type = str(sub, "type");
	HubEvent e;
	bool send = true;
	std::string act_kind, act_text, act_msg; // (for Sintools Chat, when it isn't e's)
	if (type == "channel.follow") {
		e.kind = "follow";
		e.user = str(ev, "user_name");
	} else if (type == "channel.subscribe") {
		send = !obs_data_get_bool(ev, "is_gift");   // gifts come as channel.subscription.gift
		e.kind = "sub";
		e.user = str(ev, "user_name");
	} else if (type == "channel.subscription.message") {
		e.kind = "sub";
		e.user = str(ev, "user_name");
		act_kind = "resub";
		long long months = obs_data_get_int(ev, "cumulative_months");
		if (months > 0)
			act_text = "resubscribed \xC2\xB7 " + std::to_string(months) + (months == 1 ? " month" : " months");
		Data mm(obs_data_get_obj(ev, "message"));
		act_msg = mm ? str(mm.get(), "text") : "";
	} else if (type == "channel.subscription.gift") {
		e.kind = "gift";
		e.n = std::max(1, count_of(obs_data_get_int(ev, "total")));
		e.user = str(ev, "user_name");
	} else if (type == "channel.cheer") {
		e.kind = "bits";
		e.n = count_of(obs_data_get_int(ev, "bits"));
		e.user = str(ev, "user_name");
	} else if (type == "channel.raid") {
		e.kind = "raid";
		e.n = count_of(obs_data_get_int(ev, "viewers"));
		e.user = str(ev, "from_broadcaster_user_name");
	} else if (type == "channel.channel_points_custom_reward_redemption.add") {
		e.t = HubEvent::T::Redeem;
		obs_data_t *rw = obs_data_get_obj(ev, "reward");
		e.title = str(rw, "title");
		e.reward_id = str(rw, "id");
		obs_data_release(rw);
		e.kind = redeem_kind("twitch", e.reward_id, e.title);
		e.user = str(ev, "user_name");
		e.color = chat_color(str(ev, "user_id"));
	} else if (type == "channel.chat.message") {
		send = false;
		obs_data_t *msg = obs_data_get_obj(ev, "message");
		bool trusted = false;
		obs_data_array_t *badges = obs_data_get_array(ev, "badges");
		for (size_t i = 0; i < obs_data_array_count(badges); i++) {
			obs_data_t *b = obs_data_array_item(badges, i);
			std::string set = str(b, "set_id");
			if (set == "broadcaster" || set == "moderator" || set == "vip")
				trusted = true;
			obs_data_release(b);
		}
		obs_data_array_release(badges);
		hear("twitch", str(ev, "chatter_user_name"), str(msg, "text"), str(ev, "color"), str(ev, "message_id"), trusted);
		obs_data_release(msg);
	} else if (type == "channel.chat.message_delete") {
		send = false;
		if (!str(ev, "message_id").empty())
			mark_gone(str(ev, "message_id"), "");
	} else if (type == "channel.chat.clear_user_messages") {   // a ban or a timeout
		send = false;
		if (!str(ev, "target_user_name").empty())
			mark_gone("", str(ev, "target_user_name"));
	} else if (type == "channel.chat.clear") {
		send = false;
		mark_gone("", "");
	} else {
		send = false;
	}
	obs_data_release(ev);
	obs_data_release(sub);
	if (send) {
		info("Twitch: %s%s%s", e.t == HubEvent::T::Redeem ? "redemption " : e.kind.c_str(),
		     e.t == HubEvent::T::Redeem ? e.title.c_str() : "", e.user.empty() ? "" : (" from " + e.user).c_str());
		broadcast(e);
		activity_to_chat("twitch", e, act_kind, act_text, act_msg);
	}
}

void Hub::twitch_loop()
{
	double retry = 2;
	while (!stop_) {
		int gen = twitch_gen_;
		bool have;
		{
			std::lock_guard<std::mutex> g(m_);
			have = acct_.valid() && acct_.twitch.on();
		}
		if (!have) {
			nap(1, stop_);
			continue;
		}
		std::string url = EVENTSUB;
		bool subscribed = false;
		WebSocket ws;
		double keepalive = 15, last_msg = now_s();
		std::string err;
		if (!ws.connect(url, err)) {
			warn("Twitch: couldn't connect (%s); trying again in %.0f s", err.c_str(), retry);
			nap(retry, stop_);
			retry = std::min(120.0, retry * 2);
			continue;
		}
		while (!stop_ && gen == twitch_gen_) {
			std::string text;
			int got = ws.recv(text, 500);
			if (got < 0) {
				warn("Twitch: connection closed; reconnecting");
				break;
			}
			if (got == 0) {
				if (now_s() - last_msg > keepalive + 10) {
					warn("Twitch: no keepalive; reconnecting");
					break;
				}
				continue;
			}
			last_msg = now_s();
			Data msg = data_json(text);
			if (!msg)
				continue;
			obs_data_t *meta = obs_data_get_obj(msg.get(), "metadata");
			obs_data_t *payload = obs_data_get_obj(msg.get(), "payload");
			std::string mt = str(meta, "message_type");
			if (mt == "session_welcome") {
				obs_data_t *sess = obs_data_get_obj(payload, "session");
				keepalive = (double)std::max<long long>(10, obs_data_get_int(sess, "keepalive_timeout_seconds"));
				std::string id = str(sess, "id");
				obs_data_release(sess);
				if (!subscribed) {   // (after a session_reconnect the subscriptions carry over)
					subscribed = subscribe_all(id);
					if (subscribed) {
						retry = 2;
						std::lock_guard<std::mutex> g(m_);
						twitch_fails_ = 0;
						if (message_.rfind(CANT_LISTEN, 0) == 0)
							message_.clear();
					}
				}
				{
					std::lock_guard<std::mutex> g(m_);
					twitch_live_ = subscribed;
				}
				notify();
			} else if (mt == "notification") {
				handle_notification(payload);
			} else if (mt == "session_reconnect") {
				obs_data_t *sess = obs_data_get_obj(payload, "session");
				std::string re = str(sess, "reconnect_url");
				obs_data_release(sess);
				WebSocket next;
				if (twitch_wss(re) && next.connect(re, err)) {   // (only ever on to Twitch's own servers)
					ws.close();
					ws = std::move(next);
				}
			} else if (mt == "revocation") {
				obs_data_t *sub = obs_data_get_obj(payload, "subscription");
				warn("Twitch stopped sending %s (%s)", str(sub, "type").c_str(), str(sub, "status").c_str());
				obs_data_release(sub);
			}
			obs_data_release(meta);
			obs_data_release(payload);
		}
		ws.close();
		{
			std::lock_guard<std::mutex> g(m_);
			twitch_live_ = false;
			// Twitch closes a session nothing listens on after ~10 s: don't hammer it. One miss
			// is often a blip, so it says so only from the second in a row.
			if (!subscribed && gen == twitch_gen_ && acct_.twitch.on() && ++twitch_fails_ >= 2)
				message_ = std::string(CANT_LISTEN) + " It keeps trying by itself. If this doesn't go away, "
					   "click Sign out, then sign in again.";
		}
		notify();
		double wait = subscribed ? 1 : retry;
		if (!subscribed)
			retry = std::min(300.0, retry * 2);
		nap(wait, stop_, [&] { return gen == twitch_gen_; });
	}
}

// ------------------------------------------------------------------ Kick

// Kick's chat and events come over the same public socket (Pusher) kick.com's own page reads, with
// no sign-in: chat, subs, gifts, hosts, Kicks and channel-point redemptions. (Not follows: Kick only
// sends those to an app's webhook.) Sending (deleting spam, the reward) uses Kick's public API with
// the streamer's token.

// "[emote:123:name] hi" -> "name hi"
static std::string kick_text(const std::string &s)
{
	std::string out;
	size_t i = 0;
	while (i < s.size()) {
		if (s.compare(i, 7, "[emote:") == 0) {
			size_t a = s.find(':', i + 7), b = s.find(']', i + 7);
			if (a != std::string::npos && b != std::string::npos && a < b) {
				out += s.substr(a + 1, b - a - 1);
				i = b + 1;
				continue;
			}
		}
		out += s[i++];
	}
	return out;
}

// A number or a string from Kick's JSON, as a string (ids come both ways).
static std::string idstr(obs_data_t *d, const char *k)
{
	std::string s = str(d, k);
	if (!s.empty())
		return s;
	long long n = obs_data_get_int(d, k);
	return n ? std::to_string(n) : "";
}

// The channel's ids for the chat socket, from kick.com's own channel API (no sign-in; a plain request,
// since Kick blocks a faked browser one). Kept in account.json, for when kick.com can't be reached.
bool Hub::kick_ids()
{
	std::string slug;
	{
		std::lock_guard<std::mutex> g(m_);
		if (!acct_.kick.chatroom_id.empty())
			return true;
		slug = acct_.kick.login;
	}
	if (!safe_id(slug)) {
		warn("Kick: the signed-in name isn't a channel name");
		return false;
	}
	HttpResult r = http("GET", "https://kick.com/api/v2/channels/" + slug, {"Accept: application/json"});
	Data d = data_json(r.body);
	Data room(d ? obs_data_get_obj(d.get(), "chatroom") : nullptr);
	std::string cid = d ? idstr(d.get(), "id") : "", rid = room ? idstr(room.get(), "id") : "";
	if (!r.ok() || !safe_id(cid) || !safe_id(rid)) {
		warn("Kick: couldn't look up kick.com/%s (HTTP %ld %s)", slug.c_str(), r.status, r.error.c_str());
		return false;
	}
	{
		std::lock_guard<std::mutex> g(m_);
		if (acct_.kick.login != slug)
			return false;
		acct_.kick.channel_id = cid;
		acct_.kick.chatroom_id = rid;
	}
	save_account();
	return true;
}

// What each platform's token must be allowed to do, and what it's for, in the words the properties
// use. Keep in step with the scopes the backend requests for OBSPETS.
static const std::pair<const char *, const char *> TWITCH_SCOPES[] = {
	{"moderator:read:followers", "follows"},
	{"channel:read:subscriptions", "subs and gifts"},
	{"bits:read", "bits"},
	{"channel:read:redemptions", "channel points"},
	{"channel:manage:redemptions", "making the channel-point reward"},
	{"user:read:chat", "chat reactions"},
	{"moderator:manage:chat_messages", "Auto Mod"},
};
static const std::pair<const char *, const char *> KICK_SCOPES[] = {
	{"channel:rewards:read", "channel points"},
	{"channel:rewards:write", "making the channel-point reward"},
	{"moderation:chat_message:manage", "Auto Mod"},
};
static const std::pair<const char *, const char *> YT_SCOPES[] = {
	{"https://www.googleapis.com/auth/youtube.readonly", "alerts and chat reactions"},
	{"https://www.googleapis.com/auth/youtube.force-ssl", "Auto Mod"},
};

// A sign-in made before OBSPETS needed a permission doesn't have it, and what needs it fails
// quietly. This asks the platform what the token may do, and the properties say what signing in
// again would turn on. Anything unclear (offline, an answer it can't read) says nothing.
void Hub::check_scopes(const std::string &pf)
{
	std::string access;
	{
		std::lock_guard<std::mutex> g(m_);
		access = plat(pf).access;
	}
	if (access.empty())
		return;
	std::string granted;   // the scopes, each in quotes or spaces around it
	if (pf == "twitch") {
		HttpResult r = http("GET", "https://id.twitch.tv/oauth2/validate", {"Authorization: OAuth " + access});
		if (r.status == 401 && refresh("twitch", access)) {
			std::lock_guard<std::mutex> g(m_);
			access = acct_.twitch.access;
		}
		if (r.status == 401)
			r = http("GET", "https://id.twitch.tv/oauth2/validate", {"Authorization: OAuth " + access});
		if (!r.ok() || r.body.find("\"scopes\"") == std::string::npos)
			return;
		granted = r.body;   // {"scopes":["bits:read",...], ...}
	} else if (pf == "youtube") {
		// (Google's tokeninfo: {"scope": "https://... https://...", ...}; an expired token is a 400)
		HttpResult r = http("GET", "https://oauth2.googleapis.com/tokeninfo?access_token=" + url_escape(access));
		if (r.status == 400 && refresh("youtube", access)) {
			{
				std::lock_guard<std::mutex> g(m_);
				access = acct_.youtube.access;
			}
			r = http("GET", "https://oauth2.googleapis.com/tokeninfo?access_token=" + url_escape(access));
		}
		Data d = data_json(r.body);
		if (!r.ok() || !d || !obs_data_has_user_value(d.get(), "scope"))
			return;
		granted = " " + str(d.get(), "scope") + " ";
	} else {
		std::string out;
		if (kick_api("POST", "/token/introspect", "", &out) != 200)
			return;
		Data d = data_json(out);
		Data dd(d ? obs_data_get_obj(d.get(), "data") : nullptr);
		if (!dd || !obs_data_get_bool(dd.get(), "active"))
			return;
		granted = " " + str(dd.get(), "scope") + " ";   // "user:read channel:read ..."
	}
	std::string missing;
	auto look = [&](const std::pair<const char *, const char *> &sc) {
		std::string q = pf == "twitch" ? "\"" + std::string(sc.first) + "\"" : " " + std::string(sc.first) + " ";
		if (granted.find(q) == std::string::npos && missing.find(sc.second) == std::string::npos)
			missing += (missing.empty() ? "" : ", ") + std::string(sc.second);
	};
	if (pf == "twitch")
		for (auto &sc : TWITCH_SCOPES)
			look(sc);
	else if (pf == "youtube")
		for (auto &sc : YT_SCOPES)
			look(sc);
	else
		for (auto &sc : KICK_SCOPES)
			look(sc);
	if (!missing.empty())
		warn("%s: this sign-in can't do %s yet (sign in again to allow it)", pname(pf).c_str(), missing.c_str());
	bool changed;
	{
		std::lock_guard<std::mutex> g(m_);
		std::string &m = missing_of(pf);
		changed = m != missing;
		m = missing;
	}
	if (changed)
		notify();
}

void Hub::kick_event(const std::string &event, const std::string &data)
{
	std::string ev = event.substr(event.find_last_of('\\') == std::string::npos ? 0 : event.find_last_of('\\') + 1);
	Data d = data_json(data);
	if (!d)
		return;
	obs_data_t *o = d.get();
	HubEvent e;
	if (ev == "ChatMessageEvent") {
		Data s(obs_data_get_obj(o, "sender"));
		Data id(s ? obs_data_get_obj(s.get(), "identity") : nullptr);
		bool trusted = false;
		obs_data_array_t *badges = id ? obs_data_get_array(id.get(), "badges") : nullptr;
		for (size_t i = 0; badges && i < obs_data_array_count(badges); i++) {
			Data b(obs_data_array_item(badges, i));
			std::string t = str(b.get(), "type");
			if (t == "broadcaster" || t == "moderator" || t == "vip")
				trusted = true;
		}
		obs_data_array_release(badges);
		hear("kick", s ? str(s.get(), "username") : "", kick_text(str(o, "content")), id ? str(id.get(), "color") : "", str(o, "id"),
		     trusted);
		return;
	}
	if (ev == "MessageDeletedEvent") {
		Data m(obs_data_get_obj(o, "message"));
		std::string id = m ? str(m.get(), "id") : "";
		if (!id.empty())
			mark_gone(id, "");
		return;
	}
	if (ev == "UserBannedEvent") {   // bans and timeouts
		Data u(obs_data_get_obj(o, "user"));
		std::string who = u ? str(u.get(), "username") : "";
		if (!who.empty())
			mark_gone("", who);
		return;
	}
	if (ev == "ChatroomClearEvent") {
		mark_gone("", "");
		return;
	}
	if (ev == "SubscriptionEvent") {
		e.kind = "sub";
		e.user = str(o, "username");
	} else if (ev == "GiftedSubscriptionsEvent") {
		Data c(obs_data_get_obj(o, "chunk_details"));
		std::string cid = c ? str(c.get(), "correlation_id") : "";
		if (!cid.empty()) {
			std::lock_guard<std::mutex> g(m_);
			if (!kick_gifts_.insert(cid).second)
				return;
			if (kick_gifts_.size() > 200)
				kick_gifts_.clear();
		}
		obs_data_array_t *names = obs_data_get_array(o, "gifted_usernames");
		long long n = obs_data_get_int(o, "gifted_total");
		if (n <= 0)
			n = names ? (long long)obs_data_array_count(names) : 1;
		obs_data_array_release(names);
		e.kind = "gift";
		e.n = std::max(1, count_of(n));
		e.user = str(o, "gifter_username");
	} else if (ev == "StreamHostedEvent") {
		Data u(obs_data_get_obj(o, "user"));
		Data m(obs_data_get_obj(o, "message"));
		e.kind = "raid";
		e.user = u ? str(u.get(), "username") : str(o, "host_username");
		long long n = obs_data_get_int(o, "number_viewers");
		if (!n && m)
			n = obs_data_get_int(m.get(), "numberOfViewers");
		e.n = count_of(n);
	} else if (ev == "RewardRedeemedEvent") {
		e.t = HubEvent::T::Redeem;
		e.title = str(o, "reward_title");
		e.reward_id = str(o, "reward_id");
		e.user = str(o, "username");
		e.kind = redeem_kind("kick", e.reward_id, e.title);
	} else if (ev == "KicksGifted") {
		// Kicks are Kick's bits (a hundred to the dollar): the pet reacts the same way
		Data s(obs_data_get_obj(o, "sender"));
		Data g(obs_data_get_obj(o, "gift"));
		e.kind = "bits";
		e.n = g ? count_of(obs_data_get_int(g.get(), "amount")) : 0;
		e.user = s ? str(s.get(), "username") : "";
		e.color = s ? str(s.get(), "username_color") : "";
	} else {
		return;
	}
	info("Kick: %s%s%s", e.t == HubEvent::T::Redeem ? "redemption " : e.kind.c_str(),
	     e.t == HubEvent::T::Redeem ? e.title.c_str() : "", e.user.empty() ? "" : (" from " + e.user).c_str());
	broadcast(e);
	// (a Kick host is Sintools' "host"; Kicks are "kicks", the pet's bits)
	activity_to_chat("kick", e, ev == "StreamHostedEvent" ? "host" : ev == "KicksGifted" ? "kicks" : "");
}

void Hub::kick_loop()
{
	double retry = 2;
	std::string key = KICK_PUSHER_KEY, cluster = KICK_PUSHER_CLUSTER;
	bool asked_key = false;
	while (!stop_) {
		int gen = kick_gen_;
		bool have;
		{
			std::lock_guard<std::mutex> g(m_);
			have = acct_.valid() && acct_.kick.on();
		}
		if (!have) {
			nap(1, stop_);
			continue;
		}
		auto failed = [&](const char *why) {
			warn("Kick: %s; trying again in %.0f s", why, retry);
			{
				std::lock_guard<std::mutex> g(m_);
				kick_live_ = false;
				if (gen == kick_gen_ && acct_.kick.on() && ++kick_fails_ >= 2)
					message_ = std::string(CANT_LISTEN_KICK) + " It keeps trying by itself.";
			}
			notify();
			nap(retry, stop_, [&] { return gen == kick_gen_; });
			retry = std::min(300.0, retry * 2);
		};
		if (!kick_ids()) {
			failed("couldn't find the channel's chat");
			continue;
		}
		std::string channel, room, slug;
		{
			std::lock_guard<std::mutex> g(m_);
			channel = acct_.kick.channel_id;
			room = acct_.kick.chatroom_id;
			slug = acct_.kick.login;
			if (!safe_id(channel) || !safe_id(room)) {   // (kept in account.json: look them up again)
				acct_.kick.channel_id.clear();
				acct_.kick.chatroom_id.clear();
			}
		}
		if (!safe_id(channel) || !safe_id(room)) {
			failed("the channel's chat ids look wrong");
			continue;
		}
		// Kick's current socket key, once per run (the built-in one otherwise)
		if (!asked_key) {
			asked_key = true;
			HttpResult r = http("POST", "https://web.kick.com/api/v1/realtime/channels/" + channel + "/chat/connection",
					    {"Content-Type: application/json"},
					    "{\"client\":{\"id\":\"obspet\",\"type\":\"web\"},\"capabilities\":{\"accepted_providers\":[{\"provider\":\"pusher\"}]}}");
			Data d = data_json(r.body);
			Data dd(d ? obs_data_get_obj(d.get(), "data") : nullptr);
			obs_data_array_t *cs = dd ? obs_data_get_array(dd.get(), "connections") : nullptr;
			for (size_t i = 0; cs && i < obs_data_array_count(cs); i++) {
				Data c(obs_data_array_item(cs, i));
				Data cr(obs_data_get_obj(c.get(), "credentials"));
				if (str(c.get(), "provider") == "pusher" && cr && safe_id(str(cr.get(), "app_key"))) {
					key = str(cr.get(), "app_key");
					if (safe_id(str(cr.get(), "cluster"), 16))
						cluster = str(cr.get(), "cluster");
				}
			}
			obs_data_array_release(cs);
			std::lock_guard<std::mutex> g(m_);   // (Sintools Chat uses the same)
			kick_key_ = key;
			kick_cluster_ = cluster;
		}
		WebSocket ws;
		std::string err;
		if (!ws.connect("wss://ws-" + cluster + ".pusher.com/app/" + key + "?protocol=7&client=js&version=8.4.0&flash=false", err)) {
			failed(err.c_str());
			continue;
		}
		double activity = 120, last_msg = now_s(), pinged = 0;
		bool live = false;
		while (!stop_ && gen == kick_gen_) {
			std::string text;
			int got = ws.recv(text, 500);
			if (got < 0) {
				warn("Kick: connection closed; reconnecting");
				break;
			}
			double t = now_s();
			if (got == 0) {
				// quiet: ping after Pusher's activity timeout, give up 30 s after that
				if (!pinged && t - last_msg > activity) {
					ws.send("{\"event\":\"pusher:ping\",\"data\":{}}");
					pinged = t;
				} else if (pinged && t - pinged > 30) {
					warn("Kick: no answer; reconnecting");
					break;
				}
				continue;
			}
			last_msg = t;
			pinged = 0;
			Data msg = data_json(text);
			if (!msg)
				continue;
			std::string ev = str(msg.get(), "event"), data = str(msg.get(), "data");
			if (ev == "pusher:connection_established") {
				Data dd = data_json(data);
				if (dd && obs_data_get_int(dd.get(), "activity_timeout") > 0)
					activity = (double)obs_data_get_int(dd.get(), "activity_timeout");
				for (std::string ch : {"chatrooms." + room + ".v2", "chatroom_" + room, "chatrooms." + room, "channel_" + channel,
						       "channel." + channel})
					ws.send("{\"event\":\"pusher:subscribe\",\"data\":{\"auth\":\"\",\"channel\":\"" + ch + "\"}}");
			} else if (ev == "pusher_internal:subscription_succeeded") {
				if (!live) {
					live = true;
					retry = 2;
					info("Kick: listening to kick.com/%s", slug.c_str());
					{
						std::lock_guard<std::mutex> g(m_);
						kick_live_ = true;
						kick_fails_ = 0;
						if (message_.rfind(CANT_LISTEN_KICK, 0) == 0)
							message_.clear();
					}
					notify();
				}
			} else if (ev == "pusher:ping") {
				ws.send("{\"event\":\"pusher:pong\",\"data\":{}}");
			} else if (ev == "pusher:error") {
				warn("Kick: socket error %.200s", text.c_str());
			} else if (!ev.empty() && ev.rfind("pusher", 0) != 0) {
				kick_event(ev, data);
			}
		}
		ws.close();
		if (live) {
			{
				std::lock_guard<std::mutex> g(m_);
				kick_live_ = false;
			}
			notify();
			nap(1, stop_, [&] { return gen == kick_gen_; });
		} else if (!stop_ && gen == kick_gen_) {
			failed("couldn't listen to the channel");
		}
	}
}

// ------------------------------------------------------------------ YouTube

// YouTube's chat and events only exist while a broadcast is live, and come from the YouTube Data API
// with the streamer's token: the live broadcast (liveBroadcasts), then its chat streamed over one
// long HTTP request (liveChatMessages.streamList), which also carries Super Chats, Super Stickers,
// memberships, gifted memberships, Jewels and deletions. New subscribers (follows) come from
// subscriptions?myRecentSubscribers, looked at once a minute while live. YouTube has no raids in its
// API and no channel points.
//
// Every call counts against the Google app's daily YouTube allowance (shared by every OBSPETS), so
// it looks for a broadcast once when it starts (that checks the sign-in, and finds a stream that's
// already live), then only while OBS streams: often at first, then less and less. It keeps one chat
// stream open instead of polling, and closes it a while after OBS stops streaming.

static const double YT_LOOK_START = 15;      // s after OBS starts streaming: the first look (YouTube takes a while to show it live)
static const double YT_LOOK_MIN = 20;        // s between looks while OBS streams and nothing is live yet: at first,
static const double YT_LOOK_MAX = 300;       // ... growing to this (a quarter of the time streamed so far: OBS may stream elsewhere)
static const double YT_AFTER_STREAM = 600;   // s after OBS stops streaming that the chat closes (a broadcast can outlive the stream)
static const double YT_SUBS_EVERY = 60;      // s between looks for new subscribers while live
static const size_t YT_RECENT = 50;          // chat lines kept for an Sintools Chat that loads

// A YouTube call with the streamer's token; refreshes it once on a 401. -> HTTP status
long Hub::yt_api(const std::string &method, const std::string &path, const std::string &body, std::string *out)
{
	for (int attempt = 0; attempt < 2; attempt++) {
		std::string access;
		{
			std::lock_guard<std::mutex> g(m_);
			access = acct_.youtube.access;
		}
		if (access.empty())
			return 401;
		std::vector<std::string> hs = {"Authorization: Bearer " + access, "Accept: application/json"};
		if (!body.empty())
			hs.push_back("Content-Type: application/json");
		HttpResult r = http(method, YT_API + path, hs, body);
		if (r.status == 401 && attempt == 0 && refresh("youtube", access))
			continue;
		if (out)
			*out = r.body;
		return r.status;
	}
	return 401;
}

// "2026-12-01T18:04:05.123+00:00" (or ...Z) -> Unix time (s); 0 if it isn't one
static double iso_time(const std::string &s)
{
	int Y, M, D, h, m;
	double sec;
	if (sscanf(s.c_str(), "%d-%d-%dT%d:%d:%lf", &Y, &M, &D, &h, &m, &sec) != 6)
		return 0;
	tm t = {};
	t.tm_year = Y - 1900;
	t.tm_mon = M - 1;
	t.tm_mday = D;
	t.tm_hour = h;
	t.tm_min = m;
	t.tm_sec = (int)sec;
	double out = (double)_mkgmtime(&t) + (sec - (int)sec);
	size_t z = s.find_first_of("Z+-", 19);
	if (z != std::string::npos && s[z] != 'Z') {
		int oh = 0, om = 0;
		if (sscanf(s.c_str() + z + 1, "%d:%d", &oh, &om) >= 1)
			out -= (s[z] == '-' ? -1 : 1) * (oh * 3600.0 + om * 60.0);
	}
	return out;
}

// A Super Chat's or Sticker's worth in US cents, roughly (the pet's "bits": how big a fuss it makes).
// Rates are rough on purpose; a currency not listed counts as dollars.
static int yt_cents(long long micros, const std::string &cur)
{
	static const std::pair<const char *, double> USD_PER[] = {
		{"USD", 1},	{"EUR", 1.08},	  {"GBP", 1.27},   {"CAD", 0.73},  {"AUD", 0.66},  {"NZD", 0.6},	 {"CHF", 1.12},
		{"JPY", 0.0066}, {"KRW", 0.00073}, {"INR", 0.012},  {"IDR", 0.000063}, {"PHP", 0.017}, {"THB", 0.028}, {"VND", 0.00004},
		{"TWD", 0.031},	{"HKD", 0.128},	  {"SGD", 0.74},   {"MYR", 0.21},  {"BRL", 0.18},  {"MXN", 0.055},	 {"ARS", 0.001},
		{"CLP", 0.0011}, {"COP", 0.00025}, {"PEN", 0.27},   {"PLN", 0.25},  {"SEK", 0.095}, {"NOK", 0.093},	 {"DKK", 0.145},
		{"CZK", 0.043},	{"HUF", 0.0027},  {"TRY", 0.03},   {"RUB", 0.011}, {"UAH", 0.024}, {"ZAR", 0.054},	 {"SAR", 0.27},
		{"AED", 0.27},	{"ILS", 0.27},	  {"EGP", 0.02},   {"NGN", 0.00065},
	};
	double rate = 1;
	for (auto &[c, r] : USD_PER)
		if (cur == c)
			rate = r;
	return count_of((long long)(micros / 10000.0 * rate + 0.5));
}

// "@someone" -> "someone": YouTube shows handles with an @, the pet shows names without one
static std::string yt_name(const std::string &display)
{
	return !display.empty() && display[0] == '@' ? display.substr(1) : display;
}

// The live broadcast's chat id: "" with *status 200 when nothing is live. Upcoming broadcasts have a
// chat too, but nobody reacts there: only a live one counts. (1 unit)
std::string Hub::yt_find_chat(long *status, std::string *body)
{
	std::string &out = *body;
	*status = yt_api("GET", "/liveBroadcasts?part=snippet&broadcastStatus=active&broadcastType=all&maxResults=5", "", &out);
	if (*status != 200) {
		if (*status)
			warn("YouTube: looking for a live broadcast: HTTP %ld %.300s", *status, out.c_str());
		return "";
	}
	Data d = data_json(out);
	obs_data_array_t *items = d ? obs_data_get_array(d.get(), "items") : nullptr;
	std::string chat;
	for (size_t i = 0; items && i < obs_data_array_count(items) && chat.empty(); i++) {
		Data it(obs_data_array_item(items, i));
		Data sn(obs_data_get_obj(it.get(), "snippet"));
		std::string id = sn ? str(sn.get(), "liveChatId") : "";
		if (yt_id(id))
			chat = id;
	}
	obs_data_array_release(items);
	return chat;
}

// A message id from the chat page -> the Data API's, to delete it ("" = not found). 6 units: the
// chat's id and its recent messages' ids. A Data API id is already one.
std::string Hub::yt_api_message_id(const std::string &page_id)
{
	if (page_id.rfind("LCC.", 0) == 0)
		return page_id;
	long st = 0;
	std::string body;
	std::string chat = yt_find_chat(&st, &body);
	if (chat.empty())
		return "";
	std::string out;
	if (yt_api("GET", "/liveChat/messages?liveChatId=" + url_escape(chat) + "&part=id&maxResults=2000", "", &out) != 200)
		return "";
	Data d = data_json(out);
	obs_data_array_t *items = d ? obs_data_get_array(d.get(), "items") : nullptr;
	std::vector<std::string> ids;
	for (size_t i = 0; items && i < obs_data_array_count(items); i++) {
		Data it(obs_data_array_item(items, i));
		ids.push_back(str(it.get(), "id"));
	}
	obs_data_array_release(items);
	return ytweb::api_message_id(ids, page_id);
}

void Hub::yt_chat_state(const std::string &st)
{
	bool changed;
	{
		std::lock_guard<std::mutex> g(m_);
		changed = yt_chat_ != st;
		yt_chat_ = st;
	}
	if (changed) {
		info("YouTube: chat %s", st.empty() ? "off" : st.c_str());
		notify();
	}
}

std::string Hub::youtube_recent()
{
	std::lock_guard<std::mutex> g(m_);
	std::string o = "{\"lines\":[";
	bool first = true;
	for (auto &l : yt_recent_) {
		o += (first ? "" : ",") + l;
		first = false;
	}
	return o + "]}";
}

// New subscribers since the last look (only those who show their subscriptions: YouTube hides the
// rest). The first look only learns who's there already.
void Hub::yt_new_subscribers(bool first)
{
	std::string out;
	long st = yt_api("GET", "/subscriptions?part=subscriberSnippet&myRecentSubscribers=true&maxResults=50", "", &out);
	if (st != 200) {
		if (st)
			warn("YouTube: looking for new subscribers: HTTP %ld %.200s", st, out.c_str());
		return;
	}
	Data d = data_json(out);
	obs_data_array_t *items = d ? obs_data_get_array(d.get(), "items") : nullptr;
	std::vector<std::pair<std::string, std::string>> fresh; // name, channel id
	{
		std::lock_guard<std::mutex> g(m_);
		bool learning = first || yt_subs_.empty();
		for (size_t i = 0; items && i < obs_data_array_count(items); i++) {
			Data it(obs_data_array_item(items, i));
			Data sn(obs_data_get_obj(it.get(), "subscriberSnippet"));
			std::string cid = sn ? str(sn.get(), "channelId") : "";
			if (cid.empty() || !yt_subs_.insert(cid).second || learning)
				continue;
			fresh.emplace_back(str(sn.get(), "title"), cid);
		}
		if (yt_subs_.size() > 5000)
			yt_subs_.clear();
	}
	obs_data_array_release(items);
	// (newest first in YouTube's list: the oldest new one first here)
	for (auto it = fresh.rbegin(); it != fresh.rend(); ++it) {
		HubEvent e;
		e.kind = "follow";
		e.user = it->first;
		info("YouTube: follow (subscriber) from %s", it->first.c_str());
		broadcast(e);
		activity_to_chat("youtube", e);
		// ... and to Sintools (its Activity dock and Goals), which leaves YouTube to OBSPETS
		Data f = data_new();
		obs_data_set_string(f.get(), "user", it->first.c_str());
		obs_data_set_string(f.get(), "uid", it->second.c_str());
		obs_data_set_double(f.get(), "ts", wall() * 1000);
		ChatSource::youtube_all("obspet_yt_follow", f.get());
	}
}

// One chat item from the stream. `old`: it came before this OBS was listening (the stream starts with
// the last messages): it goes to Sintools Chat, but nothing reacts to it.
void Hub::yt_item(obs_data_t *it, bool old)
{
	std::string id = str(it, "id");
	Data sn(obs_data_get_obj(it, "snippet"));
	Data au(obs_data_get_obj(it, "authorDetails"));
	if (!sn)
		return;
	std::string type = str(sn.get(), "type");
	if (type != "tombstone") {   // (a tombstone has the id of the message it replaces)
		std::lock_guard<std::mutex> g(m_);
		if (!id.empty() && !yt_seen_.insert(id).second)
			return;   // (a reconnect sent it again, or a Jewels combo counted up: once is enough)
		if (yt_seen_.size() > 20000)
			yt_seen_.clear();
	}
	std::string who = au ? str(au.get(), "displayName") : "", uid = au ? str(au.get(), "channelId") : "";
	bool owner = au && obs_data_get_bool(au.get(), "isChatOwner"), mod = au && obs_data_get_bool(au.get(), "isChatModerator");
	bool member = au && obs_data_get_bool(au.get(), "isChatSponsor"), verified = au && obs_data_get_bool(au.get(), "isVerified");

	// to every Sintools Chat, as one line (and to the ones that load later)
	auto line = [&](const std::string &kind, const std::string &text, const std::string &amount = "", int tier = 0) {
		Data l = data_new();
		obs_data_set_string(l.get(), "id", id.c_str());
		obs_data_set_string(l.get(), "uid", uid.c_str());
		obs_data_set_string(l.get(), "user", who.c_str());
		obs_data_set_string(l.get(), "text", text.c_str());
		obs_data_set_string(l.get(), "kind", kind.c_str());
		obs_data_set_bool(l.get(), "owner", owner);
		obs_data_set_bool(l.get(), "mod", mod);
		obs_data_set_bool(l.get(), "member", member);
		obs_data_set_bool(l.get(), "verified", verified);
		if (!amount.empty())
			obs_data_set_string(l.get(), "amount", amount.c_str());
		if (tier)
			obs_data_set_int(l.get(), "tier", tier);
		double at = iso_time(str(sn.get(), "publishedAt"));
		obs_data_set_double(l.get(), "ts", (at > 0 ? at : wall()) * 1000);
		std::string json = obs_data_get_json(l.get());
		{
			std::lock_guard<std::mutex> g(m_);
			yt_recent_.push_back(json);
			while (yt_recent_.size() > YT_RECENT)
				yt_recent_.pop_front();
		}
		Data ev = data_json("{\"lines\":[" + json + "]}");
		ChatSource::youtube_all("obspet_yt", ev.get());
	};
	// gone from chat: from every Sintools Chat, and the pet never acts it out
	auto gone = [&](const std::string &mid, const std::string &user, const std::string &user_id) {
		if (!mid.empty() || !user.empty())
			mark_gone(mid, user);
		yt_strike(mid, user_id);
	};

	HubEvent e;
	if (type == "textMessageEvent") {
		Data td(obs_data_get_obj(sn.get(), "textMessageDetails"));
		std::string text = td ? str(td.get(), "messageText") : str(sn.get(), "displayMessage");
		line("chat", text);
		if (!old)
			hear("youtube", yt_name(who), text, "", id, owner || mod);
		return;
	}
	if (type == "superChatEvent" || type == "superStickerEvent") {
		bool sticker = type == "superStickerEvent";
		Data dd(obs_data_get_obj(sn.get(), sticker ? "superStickerDetails" : "superChatDetails"));
		if (!dd)
			return;
		std::string text;
		if (sticker) {
			Data md(obs_data_get_obj(dd.get(), "superStickerMetadata"));
			text = md ? str(md.get(), "altText") : "";
		} else {
			text = str(dd.get(), "userComment");
		}
		line(sticker ? "sticker" : "superchat", text, str(dd.get(), "amountDisplayString"), (int)obs_data_get_int(dd.get(), "tier"));
		if (old)
			return;
		if (!sticker && !trim(text).empty())
			hear("youtube", yt_name(who), text, "", id, owner || mod);
		e.kind = "bits";   // (a Super Chat is YouTube's bits: its worth in cents)
		e.n = std::max(1, yt_cents(obs_data_get_int(dd.get(), "amountMicros"), str(dd.get(), "currency")));
	} else if (type == "giftEvent") {   // Jewels gifts
		Data dd(obs_data_get_obj(sn.get(), "giftDetails"));
		std::string name = dd ? str(dd.get(), "altText") : "";
		if (name.empty() && dd)
			name = str(dd.get(), "giftName");
		line("gift", name.empty() ? str(sn.get(), "displayMessage") : "sent " + name);
		if (old || !dd)
			return;
		e.kind = "bits";   // (a Jewel is about a cent)
		e.n = std::max(1, count_of(obs_data_get_int(dd.get(), "jewelsAmount") * std::max<long long>(1, obs_data_get_int(dd.get(), "comboCount"))));
	} else if (type == "newSponsorEvent") {
		Data dd(obs_data_get_obj(sn.get(), "newSponsorDetails"));
		std::string level = dd ? str(dd.get(), "memberLevelName") : "";
		bool upgrade = dd && obs_data_get_bool(dd.get(), "isUpgrade");
		line("member", upgrade ? "upgraded to " + (level.empty() ? std::string("a new level") : level)
				       : "became a member" + (level.empty() ? std::string() : " (" + level + ")"));
		if (old)
			return;
		e.kind = "sub";
	} else if (type == "memberMilestoneChatEvent") {
		Data dd(obs_data_get_obj(sn.get(), "memberMilestoneChatDetails"));
		long long months = dd ? obs_data_get_int(dd.get(), "memberMonth") : 0;
		std::string text = dd ? str(dd.get(), "userComment") : "";
		line("milestone", text, months > 0 ? "Member for " + std::to_string(months) + (months == 1 ? " month" : " months") : "");
		if (old)
			return;
		if (!trim(text).empty())
			hear("youtube", yt_name(who), text, "", id, owner || mod);
		e.kind = "sub";
	} else if (type == "membershipGiftingEvent") {
		Data dd(obs_data_get_obj(sn.get(), "membershipGiftingDetails"));
		long long n = dd ? obs_data_get_int(dd.get(), "giftMembershipsCount") : 1;
		line("gifting", "gifted " + std::to_string(std::max(1LL, n)) + (n == 1 ? " membership" : " memberships"));
		if (old)
			return;
		e.kind = "gift";
		e.n = std::max(1, count_of(n));
	} else if (type == "tombstone") {   // a message that was deleted (the item has the deleted one's id)
		gone(id, "", "");
		return;
	} else if (type == "messageDeletedEvent") {
		Data dd(obs_data_get_obj(sn.get(), "messageDeletedDetails"));
		std::string mid = dd ? str(dd.get(), "deletedMessageId") : "";
		if (!mid.empty())
			gone(mid, "", "");
		return;
	} else if (type == "userBannedEvent") {   // bans and timeouts
		Data dd(obs_data_get_obj(sn.get(), "userBannedDetails"));
		Data bu(dd ? obs_data_get_obj(dd.get(), "bannedUserDetails") : nullptr);
		if (bu)
			gone("", yt_name(str(bu.get(), "displayName")), str(bu.get(), "channelId"));
		return;
	} else {
		return;   // (giftMembershipReceivedEvent: the gifting event counts it; polls; members-only mode)
	}
	e.user = yt_name(who);
	info("YouTube: %s from %s", e.kind.c_str(), e.user.c_str());
	broadcast(e);
}

void Hub::youtube_loop()
{
	double retry = 5;
	bool streaming_was = obs_frontend_streaming_active();
	double stream_since = now_s();   // when OBS last started streaming
	int looked_gen = -1;             // a look has been answered since this sign-in (youtube_gen_)
	bool flagged = false;            // ... and it failed (error): that state stays shown
	while (!stop_) {
		int gen = youtube_gen_;
		bool have;
		{
			std::lock_guard<std::mutex> g(m_);
			have = acct_.valid() && acct_.youtube.on();
			if (!have) {
				youtube_live_ = false;
				yt_chat_.clear();
			}
		}
		if (!have) {
			nap(1, stop_);
			continue;
		}
		auto same = [&] { return gen == youtube_gen_ && !stop_; };
		// whether OBS streams, noting when it starts
		auto streaming = [&] {
			bool on = obs_frontend_streaming_active();
			if (on && !streaming_was)
				stream_since = now_s();
			streaming_was = on;
			return on;
		};
		// waits `s`, or less once OBS starts streaming (the broadcast is about to go live)
		auto wait = [&](double s) {
			double until = now_s() + s;
			while (same() && now_s() < until) {
				bool was = streaming_was;
				if (streaming() && !was)
					until = std::min(until, now_s() + YT_LOOK_START);
				nap(1, stop_);
			}
		};

		// 0. looked once already and OBS isn't streaming: no calls until it does
		if (looked_gen == gen && !streaming()) {
			if (!flagged)
				yt_chat_state("idle");
			while (same() && !streaming())
				nap(1, stop_);
			if (same())
				wait(YT_LOOK_START);
			continue;
		}

		// 1. the channel's live video, from its public page (no Data API: no allowance used)
		std::string channel, video, why;
		{
			std::lock_guard<std::mutex> g(m_);
			channel = !acct_.youtube.login.empty() ? acct_.youtube.login : acct_.youtube.user_id;
		}
		ytweb::Live live = ytweb::find_live(channel, &video, &why);
		if (!same())
			continue;
		if (live == ytweb::Live::Failed) {
			// again soon, longer each time
			warn("YouTube: looking for a live stream: %s", why.c_str());
			looked_gen = gen;
			flagged = true;
			{
				std::lock_guard<std::mutex> g(m_);
				youtube_live_ = false;
				if (++youtube_fails_ >= 2)
					message_ = std::string(CANT_LISTEN_YT) + " It keeps trying by itself.";
			}
			yt_chat_state("error");
			notify();
			wait(retry);
			retry = std::min(300.0, retry * 2);
			continue;
		}
		looked_gen = gen;
		flagged = false;
		{
			std::lock_guard<std::mutex> g(m_);
			youtube_live_ = true;
			youtube_fails_ = 0;
			retry = 5;
			if (message_.rfind(CANT_LISTEN_YT, 0) == 0)
				message_.clear();
		}
		if (live == ytweb::Live::No) {
			if (streaming()) {
				yt_chat_state("looking");
				wait(std::clamp((now_s() - stream_since) / 4, YT_LOOK_MIN, YT_LOOK_MAX));
			}
			continue;   // (not streaming: step 0 waits for it)
		}

		// 2. its chat, from the public chat page
		ytweb::Chat chat;
		if (!chat.open(video, &why, &stop_)) {
			warn("YouTube: opening the live chat of %s: %s", video.c_str(), why.c_str());
			yt_chat_state("error");
			flagged = true;
			wait(30);
			continue;
		}
		info("YouTube: reading the live chat of %s", video.c_str());
		yt_chat_state("on_air");
		double subs_at = -1e9;
		bool subs_first = true, ended = false;
		int fails = 0;
		// OBS stopped streaming a while ago: close the chat. Only once OBS has streamed during it: a
		// stream that was live before OBS streamed comes from somewhere else, so it's read till it ends.
		bool obs_streamed = false;
		double obs_off_at = -1;
		auto obs_done = [&] {
			if (obs_frontend_streaming_active()) {
				obs_streamed = true;
				obs_off_at = -1;
				return false;
			}
			if (!obs_streamed)
				return false;
			if (obs_off_at < 0)
				obs_off_at = now_s();
			return now_s() - obs_off_at >= YT_AFTER_STREAM;
		};
		// The first answer is the chat's backlog (its last messages): shown in Sintools Chat, not acted on
		bool backlog = true;
		while (same() && !ended) {
			if (obs_done()) {
				info("YouTube: OBS stopped streaming %.0f min ago, so OBSPETS stopped reading the live chat", YT_AFTER_STREAM / 60);
				break;
			}
			// new subscribers: the Data API (1 unit a look, on the worker), as the page doesn't show them
			if (now_s() - subs_at >= YT_SUBS_EVERY) {
				subs_at = now_s();
				bool first = subs_first;
				subs_first = false;
				post_task([this, first] { yt_new_subscribers(first); });
			}
			std::vector<std::string> items;
			long wait_ms = 5000;
			ytweb::Chat::Got got = chat.next(&items, &wait_ms, &why, &stop_);
			if (!same())
				break;
			for (auto &json : items) {
				Data it = data_json(json);
				if (!it)
					continue;
				Data sn(obs_data_get_obj(it.get(), "snippet"));
				if (sn && str(sn.get(), "type") == "chatEndedEvent")
					ended = true;
				yt_item(it.get(), backlog);
			}
			if (got == ytweb::Chat::Got::Ended) {
				info("YouTube: the live chat ended");
				break;
			}
			if (got == ytweb::Chat::Got::Failed) {
				warn("YouTube: reading the live chat: %s", why.c_str());
				if (++fails >= 4)
					break;   // (look at the channel again: the stream may be over)
				nap(std::min(60, 2 << fails), stop_, same);
				continue;
			}
			backlog = false;
			fails = 0;
			nap(wait_ms / 1000.0, stop_, same);
		}
		{
			std::lock_guard<std::mutex> g(m_);
			yt_subs_.clear();
		}
		if (same() && streaming()) {
			yt_chat_state("looking");
			wait(10);
		}
	}
}

// The browser, back from Twitch, Kick or YouTube by way of sindruid.com: if it's the sign-in this OBS
// started, it goes on to sindruid.com with this OBS's secret, and that finishes it. Any other (a sign-in
// link someone else's OBS made, forwarded to you): nothing happens, and the page says so.
HttpResp signin_return(const HttpReq &r)
{
	Hub &h = Hub::get();
	std::string code = r.q("code"), n = r.q("n"), proof;
	{
		std::lock_guard<std::mutex> g(h.m_);
		if (!h.link_device_.empty() && !h.link_proof_.empty() && code == h.link_code_)
			proof = h.link_proof_;
	}
	bool n_ok = !n.empty() && n.size() <= 128 &&
		    std::all_of(n.begin(), n.end(), [](char c) { return isalnum((unsigned char)c) || c == '-' || c == '_'; });
	HttpResp out;
	out.type = "text/html; charset=utf-8";
	if (proof.empty() || !n_ok) {
		out.status = 400;
		out.body = "<!doctype html><meta charset=utf-8><title>OBSPETS</title>"
			   "<body style=\"font:16px system-ui;background:#0b0b0b;color:#ddd;padding:40px\">"
			   "<h1>This OBS didn't start that sign-in</h1>"
			   "<p>Nothing was signed in. If you didn't click <b>Sign in</b> in OBS yourself, someone may have sent you "
			   "their sign-in link: you can close this page.</p>";
		return out;
	}
	out.status = 302;
	out.location = Hub::backend() + "/streamtools/link/finish?code=" + url_escape(code) + "&n=" + url_escape(n) +
		       "&proof=" + url_escape(proof);
	return out;
}

} // namespace obspet
