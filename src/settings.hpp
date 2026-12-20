// The settings page: a page (data/settings/) on the loopback server (chat-server.cpp) where
// streamers configure their OBSPETS and OBSPETS Chat sources, test reactions and manage their
// sign-in, instead of crowding OBS's properties dialog.
#pragma once

#include "chat-server.hpp"

#include <string>

namespace obspet {

// every /settings/api/... request with the right key (any thread)
HttpResp settings_api(const HttpReq &r);

// What OBS is doing (UI thread, from its frontend events). Except while it's Up, /settings/api/
// answers 503 with the phase ("starting", "switching", "closing"), so a page left open says so
// instead of showing no sources (they're gone, or not there yet).
enum class ObsPhase { Starting, Up, Switching, Closing };
void settings_obs_phase(ObsPhase p);
ObsPhase settings_obs_phase();

// opens the settings page in the default browser, optionally focused on one source
// (kind: "pet" or "chat", name: the OBS source's name; empty opens the first source) and section `section`
void open_settings(const std::string &kind = "", const std::string &name = "", const std::string &section = "");
// the settings page's address (with its key), on source `kind`:`name` and section `section` if given
// ("account", "automod"...); "" if the loopback server won't start
std::string settings_url(const std::string &kind, const std::string &name, const std::string &section = "");
// a link that starts signing in with `platform` and takes the browser to its sign-in page
std::string sign_in_link(const std::string &platform);

} // namespace obspet
