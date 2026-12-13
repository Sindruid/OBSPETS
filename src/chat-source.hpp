// Sintools Chat, as OBSPETS uses it: Twitch, Kick and YouTube chat on stream, drawn natively (no
// browser) by the chat engine Sintools and OBSPETS share (sintools-chat/, a copy of the stream-tools
// repo's obs-shared/sintools-chat/; see sintools-chat/engine.hpp).
//
//  - OBSPETS registers "sintools_chat" ("Sintools Chat (OBSPETS)") only when Sintools isn't
//    installed: with Sintools there, Sintools' copy is the one in Add Source, and OBSPETS' pets use
//    it all the same. So Add Source never shows two chats.
//  - "obspet_chat", the old browser OBSPETS Chat, stays registered but hidden: the ones already in
//    scenes keep working, drawn by the engine now, their old look kept as their own.
//  - A pet talks to any of them through the source's proc (sintools-chat/pet-link.hpp), whichever
//    plugin draws it: where its messages are, ripping one out, crossing one out.
//  - What only OBSPETS knows (its sign-ins, Kick's key, YouTube's chat, Auto mod) goes to every chat
//    engine in OBS through the engine's provider and broadcasts.
#pragma once

#include "util.hpp"

#include <obs-module.h>

#include <optional>
#include <string>
#include <vector>

namespace obspet {

// What a chat answered when a Pet asked about a message it is about to yank.
struct YankReply {
	bool found = false;
	double fx = 0.5, fy = 0.9;   // its middle, as fractions of the chat
	double page_w = 0;           // the chat's width in px (the picture is in these px)
	std::string text, img;       // the line as text, and as a picture in the chat's own look (base64 PNG)
};

// A Sintools Chat in OBS (this plugin's, Sintools', or an old OBSPETS Chat), as a Pet sees it. It
// doesn't hold a reference: use it only while the source is held. Any thread.
class ChatSource {
public:
	static std::optional<ChatSource> from(obs_source_t *s);   // nothing unless it's a Sintools Chat
	obs_source_t *self() const { return s_; }

	// The top of the messages, in px up from the bottom of the chat, the chat's height, and a count
	// of messages shown so far. False until it has drawn.
	bool layout(long long &top, long long &h, long long &seq);
	void ask_yank(long long req, const std::string &msg_id, const std::string &user, bool strike = false);
	bool yank_reply(long long req, YankReply &out);   // false: no answer yet
	void yank_done(long long req, bool took);         // took: the pet has it, so the line goes
	std::string hidden();   // the chatters it hides (bots), lowercased and comma separated: its Pet ignores them too
	std::string add_test_line(const std::string &user, const std::string &text, const std::string &color);
	void strike(const std::string &msg_id, bool hide = false);   // on this chat only (the Pet's "Try a reaction")
	std::string status_text();
	std::string plugin(); // the plugin that draws it: "sintools" | "obspet"

	// To every Sintools Chat in OBS, whichever plugin draws it. Any thread.
	// Auto mod deleted this message on its platform: the line stays, crossed out, for a Pet to rip out
	// (and goes by itself if none does). hide: its text turns into a bar. keep false: no pet comes
	// for it, so it goes at once.
	static void strike_all(const std::string &msg_id, bool hide = false, bool keep = true);
	// Auto mod is done with these messages and left them (or never will check them): a chat set to
	// "Wait for Auto mod" shows them now. Empty ids are skipped.
	static void checked_all(const std::vector<std::string> &msg_ids);
	// YouTube's chat, which OBSPETS reads: "obspet_yt" {lines: [...]} or "obspet_yt_gone" {id, uid}
	static void youtube_all(const char *event, obs_data_t *payload);

private:
	explicit ChatSource(obs_source_t *s) : s_(s) {}
	std::string call(const char *what, const std::string &args);
	obs_source_t *s_;
};

extern const char *CHAT_SOURCE_ID;   // "sintools_chat"
extern const char *LEGACY_CHAT_ID;   // "obspet_chat"
bool is_chat_id(const char *id);     // any Sintools Chat id (ov::is_chat)

void register_chat_source();   // module load: the engine, and the old OBSPETS Chat (hidden)
void chat_post_load();         // after every plugin loaded: Sintools Chat, unless Sintools has it
void chat_loaded();            // OBS finished loading: the chats connect
void chat_exit();              // OBS is closing (UI thread)
void chat_unload();            // module unload
// The shared chat look, and who shares it, for the settings page: {"look": {...}, "shared": "Sintools" | ""}
std::string chat_look_state();

} // namespace obspet
