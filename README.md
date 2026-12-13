# OBSPETS plugin

> **Looking for OBSPETS itself?** Get the installer, see the pets in action and read the FAQ at **[sindruid.com/streamtools/obspets](https://sindruid.com/streamtools/obspets)**.
>
> This repository is only the plugin's source code. It has no downloads.

OBSPETS is an OBS Studio plugin (Windows only) that adds a pet to your scene. It reacts to follows, subs, bits, raids, channel points and chat on Twitch and Kick, and to subscribers, members, Super Chats and chat on YouTube.

It adds:

- **OBSPETS** (`obspet`): the pet source.
- **Sintools Chat** (`sintools_chat`): an on-screen Twitch, Kick and YouTube chat the pet can sit on and pull messages out of. It's native (no browser source) and is the same chat the Sintools plugin ships. It shows as **Sintools Chat (OBSPETS)**, and OBS lists it once: with both plugins installed, Sintools provides it.
- Two items in the **Tools** menu: **OBSPETS: Add a pet to this scene** and **OBSPETS: Settings**. The settings page has two views: **Sources** (each OBSPETS and Sintools Chat source) and **Characters** (the character editor).

Characters are packs of a `pack.lua`, a sprite sheet and optional sounds (see `data/packs/README.md`).

Sign-in (Twitch, Kick, YouTube or more of them) and the chat reactions go through the Stream Tools backend at sindruid.com/streamtools, which is a separate service and not part of this source. Twitch events come over EventSub. Kick events come over Kick's public chat socket (Pusher), which carries chat, subs, gifts, hosts, Kicks and channel-point redemptions but not follows. YouTube's come from the YouTube Data API (see [YouTube](#youtube)).

The build is based on [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate), with only its Windows parts kept. Two changes from the template:

- `cmake/windows/helpers.cmake` installs `obspet.dll` straight into `obspet/`, the layout OBS 33 loads. `tools/package.py` also puts a copy in `obspet/bin/64bit/`, the only place OBS 32 looks; OBS 33 skips that copy (it calls the layout legacy).
- `cmake/common/osconfig.cmake` refuses to configure on anything but Windows.

## Layout

| Path | What |
|---|---|
| `src/` | The plugin. `plugin-main` registers everything. `pet-source.cpp`, `pet.cpp` and `pet-render.cpp` are the pet source, its behavior and its drawing. `sintools-chat/` is Sintools Chat's engine (a copy of `obs-shared/sintools-chat/` in the stream-tools repo, made by `tools/sync-shared-chat.py`: change it there), and `chat-source.cpp` connects it to the pet and the account. `chat-server.cpp` is the loopback HTTP server for the settings page and the editor. `editor.cpp` is the character editor's API. `updater.cpp` is the Update card. `pack.cpp` loads packs. `hub.cpp` holds the account, Twitch EventSub, Kick's chat socket, YouTube's live chat and chat reactions. `net.cpp` does HTTP (also streamed answers) and WebSockets over OBS's libcurl. `dialog-tweaks.cpp`, the only Qt (OBS's own), takes OBS's Defaults button off OBSPETS sources' properties dialogs: it would wipe all of a pet's settings. Resetting is on the settings page, behind typing the source's name. |
| `deps/lua/` | Lua 5.4.7's library (MIT), built as a static library and used only to read `pack.lua` in a sandbox. Don't edit it. |
| `data/` | Installed to `obspet/data/`: `locale/`, the chat's drawing effect and fonts (`overlay.effect`, `fonts/`), the settings page (`settings/`), the character editor that is its Characters view (`editor/`: its script and styles, which the settings page loads), the Update card (`update/`), the bundled packs (`packs/`), the built-in hats (`hats/`, see `data/hats/SOURCES.md`) and the built-in sounds (`sounds/`, see `data/sounds/SOURCES.md`). |
| `tools/package.py` | Builds the installer and the zip. |
| `tools/fake-updater.mjs` | A pretend update for the dev servers, to work on the Update card (`data/update/`) without OBS: `FAKE_UPDATE=9.9.0 node tools/settings-dev.mjs` (see the file for failures and the other states). |
| `tools/editor-dev.mjs` | Serves the settings page's Characters view with a fake editor API, to work on `data/editor/` without OBS (`node tools/editor-dev.mjs`). |
| `tools/draw-hats.py` | Draws the built-in hats into `data/hats/` (`python tools/draw-hats.py`). |
| `tools/installer/` | The Inno Setup installer (`obspet.iss`) and its art (`make-art.py`). |
| `tools/zip/` | The text files that ship in the zip. |

## How the chat and the pet work together

| Chat | Pet sits on the newest message | Pet rips a message out |
|---|---|---|
| **Sintools Chat** | Yes | Yes: the real line comes out of the chat, in the chat's own style |
| Any other chat overlay | Off by default. "Sit on top of this chat anyway" finds the text by reading the overlay's pixels 4 times a second. A chat with a solid background reads as its top edge. | Off by default. "Rip messages out of this chat anyway" flings a copy, in the pet's font. The real line stays. |

- "Find it by itself" prefers a visible Sintools Chat, then a source with "chat" in its name or URL.
- Auto mod deletes spam on the platform (Twitch Helix or Kick's public API) as soon as it's caught, so it doesn't depend on the overlay. An Sintools Chat is told first and keeps the line crossed out for the pet to rip out, then drops it after 20 s if no pet does.
- **Auto mod** has its own page in a Pet's settings. Its on/off switch and categories belong to the account (sindruid.com keeps them; OBS saves them with `POST /streamtools/api/pet/config`), plus a per-source switch. It runs whether or not the pet reacts to chat: with chat reactions off, the model is offered only "none" and "yank", and nothing is asked when Auto mod can't delete anything. **On stream** picks whether a pet rips a deleted line out of the chat overlay (crossed out) or the line just drops out (`automod_show`). Either way the message is deleted on the platform at once. Before 0.6, "Auto mod only" hid the pet: a source with it set now has chat reactions off and quiet deletes.
- **Wait for Auto mod** (a Sintools Chat's `automod_hold`, off by default) keeps each new line off stream until Auto mod has checked it, so what it deletes never shows. After each check the hub tells every Sintools Chat which lines it left (the `checked` broadcast). Lines Auto mod never checks show at once: the streamer, mods, VIPs, bot commands, ignored chatters and another channel's chat. So does everything while Auto mod isn't running, and a line no check answers within the time between checks plus 10 s (at least 15 s).

## The pet's box

- A new Pet source is the size of the canvas. Resizing or cropping its box in OBS (or giving it bounds) makes that box its own size: once the box is let go (the same for two scene lookups, 0.25 s apart, with the mouse button up), `fit_box` in `pet.cpp` stores the size in the settings (`box_w`, `box_h`, canvas pixels; 0 is the canvas) and sets the item back to scale 1 and no crop. A flip stays a flip, and bounds stay as they are. The box stays where it was on screen, the pets keep their size, and they walk inside it. It waits for the mouse button because OBS works out a resize from the source's size on every move.
- With a box of its own, the source draws its pets into a texture of that size first (`PetSource::render`), so labels, z's and confetti don't reach outside it.
- The chat, the alert and the sources to sit on are mapped into the box (`box_moved`). The pet perches and sits only on the parts inside it. A pet left outside a box that got smaller comes back onto its floor (`back_inside`).
- **Fit to screen** (`fit_to_screen`) gives it the whole canvas again.
- OBS's undo only restores the item's transform, not the stored size: undoing a resize leaves the box as it is. Fit to screen is the way back.

Sintools Chat (`src/sintools-chat/`) draws chat natively: each line is painted once with Qt and drawn as a texture, so it needs no browser and costs almost nothing per frame.

- It reads Twitch chat anonymously over IRC and Kick chat over Kick's public socket, in one list. Each channel defaults to the signed-in account's.
- The plugin passes it the signed-in channel's YouTube live chat, with Super Chat amounts and member tags. **Show YouTube chat** (`youtube`, on by default) turns it off. With history on, a chat that loads gets the last 50 lines.
- Chatters it hides are also ignored by its pet.
- It has the usual overlay options: Paper, Ink or a custom look (font, colors, outline, shadow, a box or a panel behind the lines), readable name colors, badges, pronouns (pronouns.alejo.io), 7TV/BTTV/FFZ emotes, highlights, first-time chatters, replies, filters, history on load (recent-messages.robotty.de) and slide, fade or pop animations.
- **One look, shared.** A chat follows the shared look (`plugin_config/sintools-chat/look.json`) unless it's given its own. OBSPETS' and Sintools' settings pages both edit it, and each says "Shared with …" when the other plugin is installed.
- **Old chats:** an OBSPETS Chat from 0.17 or earlier (`obspet_chat`, the browser version) still loads, hidden from the + menu, with its font and colors carried over. Its custom CSS can't apply any more and is dropped.
- **Pet to chat:** each chat source has a proc, `sintools_chat(call, args) -> result` (JSON): `layout` (where the lines are, for perching), `yank` / `yank_reply` / `yank_done` (a picture of the line the pet pulls out), `strike`, `status` and `test_line`. Auto mod's verdicts go to every chat at once over the `sintools_chat_broadcast` signal. `src/sintools-chat/pet-link.hpp` has the calls.

## Pet properties

- **Sign-in status** at the top, with the next step. If a sign-in is missing a permission added later, it says so and offers to sign in again (`Hub::check_scopes`).
- **Who hears it** (Sound & Habits on the settings page): each reaction's sounds go to you, your stream, both or nobody. A grid has a row for everything, one per group (Alerts and Chat reactions open to a row per reaction, Auto mod, and "On its own" for landings and coming and going), and a You and a Stream switch on each row. Settings keys: `sfx_<id>` (`both`, `me`, `stream` or `off`) for each reaction id, `automod` and `idle`. An unset one uses `hear`, the one setting for every sound that older versions had. `stream_vol` and `ear_vol` are "Stream volume" and "Your volume" (0 to 2, on top of the fader).
  - **Stream:** the OBSPETS source itself, on the audio tracks, at its fader times "Stream volume". It's never monitored: the plugin turns monitoring off if it's turned on in Advanced Audio Properties.
  - **You:** a private source each OBSPETS source keeps (`obspet_ears`, `src/audio.cpp`). It's monitored, in no scene and on no track, so OBS never sends it to the stream. Its volume and mute follow the OBSPETS fader, times "Your volume".
  - On OBS 32 and newer, when an Audio Output Capture (Desktop Audio) records the monitoring device, OBS says so (`deduplication_changed`). Then the stream gets whatever you hear through that capture, so a sound set to both plays only on your side (no echo), and the page warns that sounds set to only you reach the stream too. OBS 31 doesn't say: a sound set to both then reaches the stream twice.
  - The alert overlay (`sources/alerts/`) reads the same keys to decide whether the pet's own sound stands in for an alert's.
- **Channel-point rewards** (Reactions & AI, "Alerts & channel points"): three of them, each matched by its title ({name} is the pet's name). The page says whether each is there on Twitch and Kick and offers to create it (`Hub::ensure_reward`, by kind: `pet`, `toy` or `spin`). `REWARD_KINDS` in `hub.hpp` lists each kind's settings keys, default title and price, color and Twitch cooldown; `settings.js` has the same list.
  - **Pet** (`reward`, default "Pet {name}"; `reward_cost`, default 100): hearts, a purr and the viewer's name.
  - **Ball** (`toy_reward`, default "Give {name} a ball"; `toy_secs`, default 60): a ball drops in and the pet plays with it for that long, between everything else it does (alerts and chat reactions still cut in), then knocks it away. It chases, swats, pounces on, flicks up and dribbles it, and pushes it when it walks into it. There's one ball: a redeem while it's still out gives the same pet more time. `toy_reward_cost` is its price, default 250. It has a 60 s cooldown on Twitch. The ball and its play are in `pet.cpp` ("the ball"), and it's drawn in `pet-render.cpp` (`draw_ball`). Its sound is the `bounce` foley role.
  - **Stunts** (`spin`, the one so far): a stunt takes one pet over for a while (`pet.cpp`, "stunts"). A redeem waits until the pet is on its feet and any alert it's acting out is done, then cuts in on whatever else it's doing. Alerts and chat reactions wait for the stunt in turn, and it always ends with the pet on its feet. A pet keeps up to 4 waiting (Kick has no cooldown).
    - **Spin** (`spin_reward`, default "{name} goes OIIA", 300 points, 5 s cooldown so more redeems can land while it spins): a scan line turns the pet into a 3D estimate of itself (made from its `spin` pose, the "3D spin" tile in the character editor; the first idle frame if it has none), which spins under a disco spotlight to the "OIIA" cat chant, fast on each "i" and lazily on the "o" and "a", and in its two pauses it cuts back to its flat self, legs and all, frozen and staring. Then it scans back to flat and is dizzy. A redeem while it spins adds another 10.2 s cycle (3 at most; past that it waits its turn). Sounds: `scan` and `spin` (one cycle of the chant).
    - **The 3D estimate** (`src/model3d.hpp`): the frame's silhouette blown up like a balloon. Each pixel is the centre of a sphere as big as its distance to the edge, so the body comes out fat and round while ears and tails come out thin, with each pixel's colour all the way through. Both steps are exact distance transforms, linear in the frame's size (under 1 ms to build even for a 96 px blob). It's drawn on the CPU in the pet's own pixels (a voxel per sprite pixel, with stepped light, so it stays pixel art) into a small texture, again only when its turn or scan line has changed. The hat is drawn into the frame first, so it spins with the pet. A frame over 96 px is modelled at about 96 px (bigger voxels), so even a solid 96 px blob takes under 1.6 ms a frame to draw (measured blown up 3.5 times, bigger than the spin draws it; `model3d.hpp` can still puff a model up); bundled pets take 0.01 to 0.2 ms.
    - **Legs**: everything under the belly line, which is where, going up from the feet, a row first has an unbroken run over half as long as the longest one (a sitting pet or a blob has none). It's found on the frame without the hat, so a wide brim doesn't count as body. Blown up where they're drawn, the legs would all hang from the middle of the body, one stalk seen from the front. With **Hide legs in 3D** on (`hide_legs`, the default), they're left off: the scan line takes them away, and the pet plops down onto its belly like a loaf, then stands up again before it scans back to flat. Off, each leg is drawn twice, out at the near and far side of the body over it (a tail hanging down with them stays in the middle).
    - To look at it without OBS: `cmake --build build_x64 --config RelWithDebInfo --target model3d-preview`, then `python tools/model3d-preview.py data/packs/cat-ginger out.png [--turns 8] [--puff 2.2] [--hide-legs] [--mask] [--brim W] [--disco BEAT]` (`--mask` tints the legs it found red; `--brim` puts a made-up top hat W px wide on its head; `--disco` lights it the way the spin's disco light does on beat 0–4, `m3d::disco_light`).
  - Each price can be anything from 1 point (the least Twitch takes) up. OBSPETS makes the reward at that price, and changing it in the settings page changes the reward on Twitch and Kick right away (`Hub::set_reward_cost`). Twitch only lets an app change rewards it made itself, so a reward made by hand on Twitch has to be repriced there.
- **Try a reaction** plays reactions for testing. "Someone says hi in chat" goes through the real chat model and uses a little credit.
- **Credit:** reactions to chat and Auto mod are paid from the account's credit on sindruid.com (OBSPETS itself is free, and a new account starts with a little). `/streamtools/api/pet/config` and each answer from `/streamtools/api/pet/mood` say how much is left (`credit_micro`), and the config says where "low" starts (`credit_low_micro`, about 250 reactions' worth) and where to add more (`credit_page`). The Hub keeps it (`HubStatus::credit_state()`: ok, low or out).
  - When it's low or out, the settings page has a banner on every page, with **Add credit**. Reactions & AI and Auto mod get a dot in the side rail, the Chat cards show the balance, and the source's properties say so too.
  - OBS itself shows a small card in the top-right corner of its window (`src/credit-notice.cpp`, drawn by `src/notice-card.cpp`): "Credit is running low" once, then "Out of credit" once, with **Add credit**. What's been shown is kept per account in `credit-notice.json` in the plugin's config folder, and credit coming back to "ok" resets it. The card:
    - never takes focus and isn't topmost (it's owned by OBS's window), and is left out of screen captures, so it can't show on stream;
    - hides by itself after 15 seconds of OBS being in front (not while the mouse is on it), or on its × or button;
    - doesn't show while OBSPETS Settings is open (its banner counts as seeing it), without a pet, with React to chat and Auto mod both off, or in the first seconds after OBS starts.
  - To look at the card: `cmake --build build_x64 --config RelWithDebInfo --target notice-preview`, then `build_x64/RelWithDebInfo/notice-preview.exe OUT_DIR` draws it to BMPs (`--live` also shows the real window over a stand-in for OBS), and `notice-preview.exe --logic` runs when-to-show (`src/credit-notice-logic.hpp`) through its cases. In OBS, start it with `OBSPET_NOTICE_TEST=low` or `=out` in its environment to show that card, then the other one 3 s after each ends.
  - Out of credit, the mood endpoint answers `402` with `reason: "credit"`, and the Hub stops asking about chat for 5 minutes. It asks again as soon as the config shows credit.
    - The config is read every 5 minutes as usual.
    - While the settings page is open (it asked for the state in the last 2 minutes), the config is read every minute. The page asks every 20 s while credit is out, and when it gets focus. A request from the page also makes the Hub look straight away (`Hub::settings_seen`).
    - So an idle OBS that's out of credit costs no more requests than usual, and paying in another tab shows up within about a minute.
  - Reading the config only notifies the sources when something shown changed, so an open properties window isn't rebuilt for nothing.
  - A site that doesn't send these fields leaves the credit unknown, and the cards just link to sindruid.com.
- **Moved or resized:** the pet source is meant to fill the canvas. If its box is moved or scaled, it still maps the chat and other sources into its own pixels, and offers **Fit it to the screen**.
- **Sounds from chat reactions at most every** (`chat_sound_every`, s, default 20; 0: always): the pet acts out every chat reaction, but a busy chat would make it noisy, so the AI's score decides which ones are heard (`src/mood-pace.hpp`). A big moment always is. A clear one is quiet until that long after the last chat reaction that was heard, and a small one until twice that. A quiet one makes no sound at all, voice or foley. Alerts, channel points, Auto mod's rips and "Try it" always play. (0.10's "React at most every", `react_every`, held reactions back instead; it is gone.)
- **Pets:** up to 6 in one source, each with its own character, name, size and chance, sharing the rest of the settings.
  - **Who reacts** to an alert or channel points: take turns, random, or all of them.
  - **On screen at once:** with fewer places than pets, they swap every N minutes and/or after an alert. The one leaving runs off and the next jumps on from that side.
  - **Reactions:** a per-pet list to turn individual reactions off.
  - **Hat:** shown when its character has one (set up in Characters); off takes it off that pet.
  - Settings keys: `pets`, `who`, `at_once`, `swap_min`, `swap_alert`, `next_in`. Pet 1 uses `pack`/`name`/`scale`/`weight`/`hat`, pet 2 `pack2`/`name2`/…, and so on.
- **Raids** (Twitch raids and Kick hosts; its own page in a Pet's settings, `raid_*` keys, `RaidRules` in `src/pet.hpp`):
  - The pet notices, and a moment later the raider is named on a banner over the party spot (the alert source, or the middle of the floor) with a confetti pop and the `party` sound. Then the style plays out: Welcome party, Zoomies, Guard pet or Chill. The banner stays over every head under it (`PetSource::crowd_top`).
  - Sizes: raids under `raid_min` are ignored. From `raid_big` the welcome is longer with a second pop; from `raid_huge` confetti also rains down the whole screen. Confetti is sized to the screen, not the pet.
  - Visitors: one for every `raid_per` viewers, up to `raid_max` on screen, from any installed character, the streamer's pets' or a picked list. They gather round the party, stay `raid_stay` seconds, hop a goodbye and run off. They're silent unless `raid_guest_sounds`.
  - Every pet that reacts stays awake and lively for the party and 2 minutes after it, and keeps near the visitors while they're there.
- With several OBSPETS sources, chat reactions go to one that's visible in the program.

Settings saved by versions before 0.5 are migrated when a pet loads.

## YouTube

YouTube works like Twitch and Kick for alerts, chat reactions, Auto mod and Sintools Chat. It has no channel points, so the three rewards are on Twitch and Kick only.

| YouTube | The pet does |
|---|---|
| New subscriber (only those who show their subscriptions; YouTube hides the rest) | a follow |
| New member, member milestone | a sub |
| Gifted memberships | gifted subs (the number gifted) |
| Super Chat, Super Sticker | bits: the amount in US cents, roughly converted (`yt_cents` in `hub.cpp`) |
| Jewels | bits: the number of Jewels |
| Chat (the owner and mods count as trusted: Auto mod never touches them) | chat reactions and Auto mod |

How it reads them (`Hub::youtube_loop`):

1. It looks for the channel's live broadcast (`liveBroadcasts?broadcastStatus=active`) once when OBS opens or you sign in: that checks the sign-in and finds a stream that's already live. After that it only looks while OBS streams: 15 s after it starts, then every 20 s, slowing to every 5 minutes (a quarter of the time streamed so far) in case OBS streams somewhere else. While OBS isn't streaming, it makes no YouTube calls. Upcoming broadcasts don't count.
2. While one is live, it streams its chat over one long request (`liveChatMessages.streamList`, `/youtube/v3/liveChat/messages/stream`). A dropped stream goes on from its last `nextPageToken`. It closes 10 minutes after OBS stops streaming, since a broadcast can stay live after the stream ends (a broadcast that was already live before OBS streamed is read until it ends). The first answer of a fresh stream is the chat's backlog: Sintools Chat shows it, and nothing reacts to it. If the stream endpoint isn't there (a 404 that isn't `liveChatNotFound`), it falls back to `liveChatMessages.list` every few seconds.
3. Once a minute while live, it looks for new subscribers (`subscriptions?myRecentSubscribers=true`). The first look only learns who's there.
4. Deleted messages (`tombstone`) and bans (`userBannedEvent`) are taken out of Sintools Chat, and the pet never acts them out. Auto mod deletes with `DELETE /youtube/v3/liveChat/messages`.
5. When YouTube's sign-in ends here, `Hub::forget_youtube` deletes the YouTube data on this PC: the chat lines kept for Sintools Chat and Auto mod's YouTube catches. **Sign out** (or "Sign it out" on the website) signs out this OBS only: YouTube stays on the Stream Tools account and keeps working in other OBS, so nothing is revoked. When YouTube is disconnected on the website, the account is deleted, or Google refuses the refresh, it also revokes the refresh token with Google (`oauth2.googleapis.com/revoke`, as YouTube's policies ask; that ends it for every OBS signed in with that channel). Whatever couldn't reach the site or Google (this PC offline) is kept encrypted in `signout-pending.json` and tried again at each OBS start. Auto mod's log keeps nothing older than 30 days on any platform.

**The YouTube allowance.** Every YouTube call counts against the Google app's daily quota, which all OBSPETS share (10,000 units a day until Google raises it). A look for a broadcast costs 1 unit, opening a chat stream 5, a subscriber look 1, a delete 20. The plugin keeps to as few calls as it can, but many streamers will need Google to raise the quota (an audit of the app, through the Google Cloud console). When it's used up, the YouTube state is `quota`: the properties and the settings page say so, and it tries again every 30 minutes (Google's day ends at midnight Pacific time).

The status (`HubStatus::youtube_chat`) is `idle` (OBS isn't streaming), `looking` (nothing live yet), `on_air`, `quota`, `not_enabled` (the channel can't go live yet) or `error`. To look at the settings page with YouTube signed in, without OBS: `YT=1 YT_CHAT=on_air node tools/settings-dev.mjs`.

## Updating from inside OBS

The settings page shows an **Update available** card when sindruid.com has a newer OBSPETS (`src/updater.cpp`, `data/update/update.js`). The plugin asks `GET /streamtools/api/pet/update` soon after OBS starts and every 6 hours.

Clicking the card explains what happens. **Update and restart OBS** then:

1. Saves what the page hasn't saved yet.
2. Downloads the installer with this OBS's sign-in and checks its SHA-256.
3. Starts it in update mode (`/VERYSILENT /OBSPETUPDATE=<update.txt>`, see the top of `obspet.iss`). Windows asks for permission. If it gets none, nothing changes.
4. Once the installer has permission, it writes a `ready` file. The plugin then leaves a handoff for the next OBS (`update-handoff.json`: the loopback port, the key encrypted with DPAPI, the open pages) and closes OBS the normal way, so scenes are saved.
5. The installer waits for OBS to be gone (2 minutes at most), installs, and opens the same OBS again with its own command line (without `--startstreaming` and the like), not elevated.
6. The new OBS listens on the same port with the same key, so the open pages reconnect and reload into the new version. If the port is taken, it opens them again instead. They say whether the update installed.

It refuses while OBS is streaming, recording or running the replay buffer or virtual camera, or while another OBS is open. A copy that isn't in `%ProgramData%\obs-studio\plugins\obspet` (installed by hand) gets a link to the download page instead. Files go to `%TEMP%\obspet-update\`, including `setup.log`.

To publish an update, bump `buildspec.json`, rebuild, run `tools/package.py`, then deploy the backend (`npm run deploy` copies the newest installer and its SHA-256).

## Uninstalling from inside OBS

The Account card on the settings page ends with **Uninstall OBSPETS…** (`data/update/uninstall.js`, also in `src/updater.cpp`). Its dialog offers two extras: take the pets and Sintools Chats out of every scene collection, and delete the settings and characters (the config folder). Then:

1. The plugin starts the uninstaller Windows' "Installed apps" uses (`uninstall\unins000.exe /VERYSILENT /OBSPETUNINSTALL=<uninstall.txt>`, see the top of `obspet.iss`). Windows asks for permission. If it gets none, nothing changes.
2. Once the uninstaller has permission, it writes a `ready` file. If asked, the plugin takes the sources out: live in the open collection (OBS saves it when it closes), and in the other collections' files, each keeping a `.bak`. It signs this OBS out on sindruid.com, starts a small hidden script (`reopen-obs.cmd`) and closes OBS the normal way.
3. The uninstaller waits for OBS to be gone (2 minutes at most), removes the plugin folder and `account.json`, and the config folder if asked.
4. The script waits for `obspet.dll` to be gone, then opens OBS again with its own command line. (The uninstaller runs elevated, so it can't open OBS as the user.) It gives up after about 6 minutes and deletes itself.

The same rules as updating apply: not while live, recording and so on, or while another OBS with OBSPETS is open. A copy installed by hand gets told which folder to delete. Files go to `%TEMP%\obspet-uninstall\`, including `uninstall.log`. `OBSPET_SETUP_DIR` makes a test install (the test switches in `obspet.iss`) count as installed by Setup.

## Known limits

- Two OBS instances signed in to one account both get every event, so chat reactions use credit twice.
- YouTube: only the signed-in channel's chat shows in Sintools Chat. OBSPETS only looks for a YouTube stream while its own OBS streams, so with a second streaming PC (the pet in this OBS, sent over NDI), YouTube only works if you're already live when this OBS opens. YouTube's API has no raids, and new subscribers who keep their subscriptions private never show up.
- Extra canvases (OBS 31+ vertical setups) aren't supported. The pet uses the main canvas.
- The sign-in (`account.json`) is encrypted with DPAPI for the Windows user, so it can't be copied to another PC or user.
- Uninstalling from Windows' "Installed apps" deletes the local sign-in but doesn't sign the OBS out on the website. Uninstalling from the settings page does both.
- When Desktop Audio records the monitoring device, a sound set to both plays only on your side, and the stream gets it through Desktop Audio. A recording track without Desktop Audio on it then misses that sound. (OBS's own echo fix goes track by track; one source's sound can't.)

## Building (Windows x64)

To use OBSPETS you don't need to build it: the installer is at [sindruid.com/streamtools/obspets](https://sindruid.com/streamtools/obspets).

You need Visual Studio 2022 with **Desktop development with C++** and Windows SDK 10.0.22621, and CMake 3.28 or newer (Visual Studio ships one).

```powershell
cmake --preset windows-x64          # once: downloads OBS 31.1.1 sources and obs-deps into .deps/
cmake --build --preset windows-x64  # RelWithDebInfo
```

This writes `build_x64/RelWithDebInfo/obspet.dll`, plus a copy with its data in `build_x64/rundir/RelWithDebInfo/`.

Don't run `cmake --install` without `--prefix`: the default prefix is `C:\ProgramData\obs-studio\plugins`, the live OBS plugin folder. To install, use:

```powershell
cmake --install build_x64 --config RelWithDebInfo --prefix <folder>
```

That gives `<folder>/obspet/obspet.dll` and `<folder>/obspet/data/`, the layout OBS 33 loads from `%ProgramData%\obs-studio\plugins\`. OBS 32 only looks in `obspet/bin/64bit/`: to try a build there, copy `obspet.dll` into that folder too (the installer and the zip have both).

To try it, close OBS, install into `%ProgramData%\obs-studio\plugins`, start OBS, and look for `[obspet]` lines in **Help → Log Files**.

The plugin talks to `https://sindruid.com` unless the environment variable `OBSPET_BACKEND` points elsewhere. The account is stored in `%APPDATA%\obs-studio\plugin_config\obspet\`. Sign out before switching backends.

## Packaging

The installer needs [Inno Setup](https://jrsoftware.org/isinfo.php) 6.7 or newer.

```powershell
python tools/package.py                    # newest dll in build_x64 -> dist/OBSPETS-<version>-setup.exe and -windows-x64.zip
python tools/package.py --source-url URL   # override the source link in SOURCE.txt (default: github.com/Sindruid/OBSPETS)
python tools/package.py --dll path\to\obspet.dll --no-pdb
python tools/package.py --no-installer     # only the zip
python tools/package.py --sign "signtool sign /fd sha256 /tr <timestamp url> /td sha256 /a $f"
```

- The version comes from `buildspec.json`. Bump it there and rebuild so the dll carries it too.
- The script checks the dll is an x64 build, warns if `src/` changed since it was built, and refuses packs that are marked private or point outside their own folder.
- Only bundle art and sounds whose license allows redistribution.

The installer copies `obspet/` into `%ProgramData%\obs-studio\plugins\obspet` and removes files an older version left behind. It never closes OBS itself (that could end a stream); it asks you to close it. Uninstalling signs this OBS out and removes the plugin folder, but keeps the user's packs and settings in `%APPDATA%\obs-studio\plugin_config\obspet` (unless the settings page's Uninstall was asked to delete them). The test switches at the top of `obspet.iss` install into a folder of your choice for the current user only.

The zip is for installing by hand: `README.txt`, `SOURCE.txt`, `THIRD-PARTY.txt`, `LICENSE.txt`, and the `obspet/` folder.

## Licensing

- The plugin links libobs (GPLv2), so it is licensed **GPLv2 or later** (`LICENSE`). It ships as `LICENSE.txt` in the zip and in the installed plugin folder, with `SOURCE.txt` saying where the source is.
- **Lua 5.4** is MIT. Its notice ships in `THIRD-PARTY.txt`.
- The backend at sindruid.com is a separate service that the plugin only talks to over HTTP. Character packs (art and sounds) are data the plugin loads, under their own licenses (see each pack's `LICENSE.txt`). The built-in hats are drawn from code by `tools/draw-hats.py` and are under the plugin's license (`data/hats/SOURCES.md`).
