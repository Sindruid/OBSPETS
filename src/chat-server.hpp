// A tiny HTTP server on 127.0.0.1 for OBSPETS' own pages: the settings page and the character
// editor (data/settings/, data/editor/), and the address sindruid.com sends the browser back to
// after a sign-in. (It's named for OBSPETS Chat's old browser page, which it served too; Sintools
// Chat draws natively now and needs no page.)
//
// Every request under /settings/api/ or /editor/api/ needs the per-run key the page got in its URL,
// so another web page open on this PC can't talk to it. One thread accepts; each connection gets a
// short-lived thread of its own (Chromium opens spare connections it may never use).
#pragma once

#include <map>
#include <string>

namespace obspet {

struct HttpReq {
	std::string method, path, body;
	std::string host;   // the Host header, lower case
	std::map<std::string, std::string> query;
	std::string q(const char *key) const
	{
		auto it = query.find(key);
		return it == query.end() ? std::string() : it->second;
	}
};

struct HttpResp {
	int status = 200;
	std::string type = "application/json; charset=utf-8";
	std::string body;
	std::string location;   // a redirect (302)
};

// hub.cpp: GET /streamtools/signed-in, where sindruid.com sends the browser after Twitch, Kick or
// YouTube. No key: what proves it is the sign-in this OBS started is the code, and the secret it adds.
HttpResp signin_return(const HttpReq &r);

namespace chat_server {
bool start();   // once; later calls return whether it runs
void start_if_used();   // module load: start() if a page (settings, editor) was opened here before
void stop();
bool is_stopping();
int port();
const std::string &key();
std::string base_url();   // http://127.0.0.1:<port>
} // namespace chat_server

} // namespace obspet
