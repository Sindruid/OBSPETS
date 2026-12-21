# OBSPETS

> **Download OBSPETS** and read its FAQ at [sindruid.com/streamtools/obspets](https://sindruid.com/streamtools/obspets). This repository is the source code only.

An OBS Studio plugin for Windows (OBS 32+) that adds a pet to your scene. It reacts to follows, subs, bits, raids, channel points and chat on Twitch and Kick, and to subscribers, members, Super Chats and chat on YouTube.

It adds:

- **OBSPETS** (`obspet`): the pet source.
- **Sintools Chat** (`sintools_chat`): a native Twitch, Kick and YouTube chat the pet can sit on and pull messages out of. It's the chat the Sintools plugin ships; with both installed, Sintools provides it and OBS lists it once, as **Sintools Chat (OBSPETS)**.
- **Tools → OBSPETS: Add a pet to this scene** and **Tools → OBSPETS: Settings**, whose **Sources** view has every OBSPETS and Sintools Chat source and whose **Characters** view is the character editor.

Characters are packs: a `pack.lua`, a sprite sheet and optional sounds (see [`data/packs/README.md`](data/packs/README.md)).

Sign-in and chat reactions go through the Stream Tools backend at sindruid.com, a separate service that isn't in this repository. Twitch events come over EventSub. Kick's come over its public chat socket (chat, subs, gifts, hosts, Kicks and redemptions, but not follows). YouTube's come from the YouTube Data API (see [YouTube](#youtube)).

## Layout

| Path | What |
|---|---|
| `src/` | The plugin. `plugin-main` registers everything. The pet source, its behavior and its drawing (`pet-source.cpp`, `pet.cpp`, `pet-render.cpp`). The account, Twitch EventSub, Kick's chat socket, YouTube's live chat and chat reactions (`hub.cpp`). The loopback server for the settings page (`chat-server.cpp`), the character editor's API (`editor.cpp`), the Update card (`updater.cpp`), packs (`pack.cpp`), and HTTP and WebSockets over OBS's libcurl (`net.cpp`). `dialog-tweaks.cpp` removes the Defaults button from pets' properties, because it would wipe every setting; resetting is on the settings page. |
| `src/sintools-chat/` | Sintools Chat's engine: a copy of `obs-shared/sintools-chat/` from [Sintools](https://github.com/Sindruid/Sintools), so change it there. `src/chat-source.cpp` connects it to the pet and the account. |
| `deps/lua/` | Lua 5.4.7 (MIT), built as a static library and used only to read `pack.lua` in a sandbox. Don't edit it. |
| `data/` | Installed to `obspet/data/`: locale, the chat's effect and fonts, the settings page, the character editor, the Update card, the bundled packs, and the built-in hats and sounds (`hats/SOURCES.md`, `sounds/SOURCES.md`). |
| `tools/package.py` | Builds the installer and the zip. |
| `tools/settings-dev.mjs`, `tools/editor-dev.mjs` | The settings page and the character editor without OBS. `tools/fake-updater.mjs` fakes an update (`FAKE_UPDATE=9.9.0 node tools/settings-dev.mjs`). |
| `tools/draw-hats.py` | Draws the built-in hats. |
| `tools/installer/`, `tools/zip/` | The Inno Setup installer (`obspet.iss`) and the text files in the zip. |

## The chat and the pet

| Chat | Pet sits on the newest message | Pet rips a message out |
|---|---|---|
| **Sintools Chat** | Yes | Yes: the real line comes out, in the chat's own style |
| Any other chat overlay | Off by default. It finds the text by reading the overlay's pixels 4 times a second. | Off by default. It flings a copy in the pet's font, and the real line stays. |

- **Find it by itself** prefers a visible Sintools Chat, then a source with "chat" in its name or URL.
- **Auto mod** deletes spam on the platform as soon as it's caught. Its switch and categories belong to the account (kept on sindruid.com), with a switch per source, and it runs whether or not the pet reacts to chat. **On stream** (`automod_show`) picks whether a pet rips the deleted line out of a Sintools Chat (which keeps it crossed out for up to 20 s) or the line just drops out.
- **Wait for Auto mod** (a Sintools Chat's `automod_hold`, off by default) keeps each line off stream until Auto mod has checked it. Lines it never checks show at once (the streamer, mods, VIPs, bot commands, ignored chatters, another channel's chat), as does everything while Auto mod isn't running, and a line whose check doesn't answer in time.
- **Text Sintools asks about** (`automod_check`, `Hub::check_text`): before Sintools reads a message out loud that no chat shows (a resub's, a tip's), Auto mod checks it with the next chat lines. Its verdict goes out like a chat line's. Nothing is deleted for it, no pet acts it out, and text whose check fails is never counted as left.

## The pet's box

A new pet source fills the canvas. Resize or crop its box in OBS (or give it bounds), and once you let go, the box becomes its size (`box_w`, `box_h`; `fit_box` in `pet.cpp`) and the item goes back to scale 1 with no crop. The pets keep their size, walk inside the box, and are drawn clipped to it. **Fit to screen** gives it the whole canvas again. OBS's undo doesn't restore the box.

## Sintools Chat

Each line is painted once with Qt and drawn as a texture, so it needs no browser and costs almost nothing per frame.

- Twitch (anonymous IRC) and Kick (public socket) in one list, each defaulting to the signed-in channel, plus the signed-in channel's YouTube live chat (**Show YouTube chat**, on by default).
- Paper, Ink or a custom look, readable name colors, badges, pronouns (pronouns.alejo.io), 7TV / BTTV / FFZ emotes, highlights, first-time chatters, replies, filters, history on load (recent-messages.robotty.de) and slide, fade or pop. Chatters it hides, its pet ignores too.
- **One shared look** (`plugin_config/sintools-chat/look.json`), edited from OBSPETS' or Sintools' settings page, unless a chat has its own.
- An OBSPETS Chat from 0.17 or earlier (`obspet_chat`, the browser version) still loads, hidden from the + menu, with its font and colors but not its custom CSS.
- The pet talks to a chat through its proc, `sintools_chat(call, args) -> result` (JSON): `layout`, `yank` / `yank_reply` / `yank_done`, `strike`, `status` and `test_line`. Auto mod's verdicts reach every chat on the `sintools_chat_broadcast` signal. The calls are in `src/sintools-chat/pet-link.hpp`.

## Pets and chat on your screen

Your stream's own pets and Sintools Chats over your game, where they are on stream, for your eyes only (`src/sintools-chat/mirror.cpp`). Turn them on in a pet's **Chat & Scene** page, under **On your screen too**.

- They're the very sources your live scene shows, not copies, so they do the same thing at the same moment.
- The window is see-through and click-through, and it's left out of every capture, so your stream never shows them twice. It needs Windows 10 2004 or newer, and it shows over borderless and windowed games, not exclusive fullscreen.
- **Pets frame rate** (60 a second unless you pick less) and **Chat frame rate** (30) are set apart: 60, 30, 20, 15 or 10, and never more than OBS's own. Lower is lighter on a slow PC.
- Hotkey: **OBSPETS: show or hide your pets and chat on your screen**.
- With Sintools installed, Sintools draws them, and both settings pages work the same switches (`plugin_config\sintools-chat\screen-mirror.json`).

## Pet settings

- **Sign-in status** is at the top, with the next step. A sign-in missing a newer permission is asked to sign in again (`Hub::check_scopes`).
- **Pets:** up to 6 per source, each with its own character, name, size, chance, reactions and hat. Pick who reacts (taking turns, random or all) and how many are on screen at once; the rest swap in every N minutes or after an alert. Keys: `pets`, `who`, `at_once`, `swap_min`, `swap_alert`, `next_in`. Pet 1 uses `pack`, `name`, `scale`, `weight` and `hat`, pet 2 `pack2`, `name2` and so on.
- **Movement** (its own section): how much each pet walks, jumps and flies, starting from how its character moves (Characters → **Movement**, `move`, `speed` and `fly` in `pack.lua`). Any pet can fly there, with its character's wings, which show only while it's in the air; their style (dragon, bat, feathered, fairy, the character's own drawing, or none), colors, size and where they attach are the character's alone, set in Characters. Keys for pet 1, in percent unless said, `""` or -1 being the character's own (`read_move` and `read_fly` in `src/pet-source.cpp`): `move_walk` and `move_run` (of its character's speeds), `move_jump`, `move_hops`, `move_climbs`, `move_runs`; `fly` (`""`, `on` or `off`), `fly_often`, `fly_high`, `fly_secs` (seconds) and `fly_jumps` (`""`, `on` or `off`). The built-in wings are drawn in `src/wings.hpp` (own ones: `from_frames`); `python tools/wings-preview.py` draws them on a pack's frame without OBS. The test `fly` (**Take off**) sends every pet that flies up.
- **Who hears it** (Sound & Habits): each reaction's sound goes to you, the stream, both or nobody (`sfx_<id>` for each reaction id, `automod` and `idle`, set to `both`, `me`, `stream` or `off`), at **Stream volume** and **Your volume** (`stream_vol`, `ear_vol`: 0 to 2, on top of the fader).
  - The stream gets the OBSPETS source itself, never monitored. You get a private monitored source on no track (`obspet_ears`, `src/audio.cpp`).
  - On OBS 32+, when Desktop Audio records the monitoring device, a sound set to both plays only on your side, so there's no echo, and the page warns that "only you" sounds reach the stream too. OBS 31 can't tell, so a sound set to both reaches the stream twice.
- **Sounds from chat reactions at most every** `chat_sound_every` seconds (default 20; 0 is always): the pet acts out every chat reaction, and the AI's score picks which are heard (`src/mood-pace.hpp`). Alerts, channel points, Auto mod and Try a reaction always play.
- **Channel-point rewards** on Twitch and Kick: one of each kind for all the pets. `{name}` is the pet's name, or "a pet" when pets with different names are set up (across every OBSPETS source; the same pet in several sources counts once, and raid visitors don't count). Each reward is known by its id (`rewards.json`), so renaming a pet, switching its character or changing the number of pets renames the reward a few seconds later instead of making a new one; redeems are matched by id, then by title. Without a kept id, the reward is the one with the title wanted, else the one OBSPETS-made reward that fits the kind's title; when two could be it, nothing is guessed and the settings page asks you to delete the extra. The settings page creates missing ones, and a new price applies at once (`Hub::set_reward_cost`; Twitch only lets an app change rewards it made). `REWARD_KINDS` in `hub.hpp` has each kind's keys and defaults; `reward-plan.cpp` decides which reward is which.
  - **Pet** ("Pet {name}", 100 points): hearts, a purr and the viewer's name.
  - **Ball** ("Give {name} a ball", 250 points, 60 s cooldown on Twitch): the pet plays with a ball for `toy_secs` (default 60), between everything else. A redeem while it's out adds time.
  - **Spin** ("{name} goes OIIA", 300 points, 5 s cooldown): a scan line turns the pet into a voxel model of itself (`src/model3d.hpp`, from its `spin` pose), which spins under a disco light to the OIIA chant, then the pet is dizzy. A redeem while it spins adds a cycle (3 at most), and a pet keeps up to 4 waiting. **Hide legs in 3D** (`hide_legs`, default) leaves the legs off, and the pet sits like a loaf.
- **Raids** (Twitch raids and Kick hosts; `raid_*` keys, `RaidRules` in `src/pet.hpp`): the raider is named on a banner with confetti, then Welcome party, Zoomies, Guard pet or Chill plays out. Raids under `raid_min` are ignored, and `raid_big` and `raid_huge` get a bigger welcome. One visitor per `raid_per` viewers (up to `raid_max`) comes from the installed characters, stays `raid_stay` seconds and leaves. Visitors are silent unless `raid_guest_sounds`.
- **Credit:** chat reactions and Auto mod are paid from the account's credit on sindruid.com (OBSPETS is free, and a new account starts with some).
  - Low or out, the settings page shows a banner with **Add credit**, and the source's properties say so. OBS shows a small card once when it's low and once when it's out (`src/credit-notice.cpp`). The card never takes focus, isn't topmost and is left out of captures, so it can't show on stream.
  - Out of credit, the Hub stops asking about chat for 5 minutes, or until the config shows credit again. It reads the config every 5 minutes, or every minute while the settings page is open.
- **Try a reaction** plays reactions for testing. "Someone says hi in chat" uses the real chat model and a little credit.
- With several OBSPETS sources, chat reactions go to one that's visible in the program.

## YouTube

YouTube works like Twitch and Kick for alerts, chat reactions, Auto mod and Sintools Chat. It has no channel points, so the rewards are Twitch and Kick only.

| YouTube | The pet does |
|---|---|
| New subscriber (only those who show their subscriptions) | a follow |
| New member, member milestone | a sub |
| Gifted memberships | gifted subs |
| Super Chat, Super Sticker | bits: the amount in US cents, roughly converted (`yt_cents` in `hub.cpp`) |
| Jewels | bits: one per Jewel |
| Chat (the owner and mods are trusted: Auto mod never touches them) | chat reactions and Auto mod |

How it reads them (`Hub::youtube_loop`):

1. It looks for a live stream once when OBS opens or you sign in, then only while OBS streams: 15 s in, then every 20 s, slowing to every 5 minutes. While OBS isn't streaming, it makes no YouTube calls. It looks at the signed-in channel's public `youtube.com/@handle/live` page, not the Data API.
2. It reads the live chat the way YouTube's own chat page does (`src/sintools-chat/yt-web.cpp`), every couple of seconds, with no sign-in and none of the Data API's quota. It reads only. It stops 10 minutes after OBS stops streaming. The backlog shows in Sintools Chat, and nothing reacts to it. Jewels gifts come without their value. When YouTube changes its chat page, the state is `error` until the reader is updated.
3. Once a minute while live, it looks for new subscribers (`subscriptions?myRecentSubscribers=true`).
4. Deleted messages and bans are taken out of Sintools Chat. Auto mod deletes with `DELETE /youtube/v3/liveChat/messages`, after finding the message's Data API id in `liveChatMessages.list` (the chat page's ids are different).
5. When YouTube's sign-in ends on this PC, its YouTube data here is deleted (`Hub::forget_youtube`). **Sign out** signs out only this OBS. Disconnecting YouTube on the website, deleting the account, or Google refusing the refresh also revokes the token with Google, which ends it for every OBS on that channel. Anything that couldn't reach the site or Google is kept encrypted (`signout-pending.json`) and retried at the next start. Auto mod's log keeps nothing older than 30 days.

**Quota.** Every OBSPETS shares the Google app's daily quota (10,000 units until Google raises it). Reading chat costs nothing. A subscriber check costs 1 unit, and a delete 26 (finding the chat 1, its message ids 5, the delete 20). When it runs out, the state is `quota`, the properties and settings page say so, and it tries again every 30 minutes (Google's day ends at midnight Pacific).

Status (`HubStatus::youtube_chat`): `idle`, `looking`, `on_air`, `quota`, `not_enabled` or `error`. To see the settings page signed in to YouTube without OBS: `YT=1 YT_CHAT=on_air node tools/settings-dev.mjs`.

## Updating from inside OBS

The settings page shows **Update available** when sindruid.com has a newer version. It asks soon after OBS starts and every 6 hours (`src/updater.cpp`, `data/update/update.js`). **Update and restart OBS**:

1. Saves the page, downloads the installer with this OBS's sign-in and checks its SHA-256.
2. Runs it in update mode (`/VERYSILENT /OBSPETUPDATE=<update.txt>`, see the top of `obspet.iss`). Windows asks for permission; without it, nothing changes.
3. Closes OBS the normal way so scenes are saved, installs, and opens the same OBS again. Open settings pages reconnect and say whether the update installed.

It refuses while OBS is streaming, recording or running the replay buffer or virtual camera, or while another OBS is open. A copy installed by hand gets a link to the download page. Files go to `%TEMP%\obspet-update\`.

To release: bump `buildspec.json`, rebuild, run `tools/package.py`, then deploy the backend, which serves the newest installer and its SHA-256.

## Uninstalling from inside OBS

**Uninstall OBSPETS…** at the end of the settings page's Account card can also take the pets and Sintools Chats out of every scene collection (each file keeps a `.bak`) and delete the settings and characters. It runs Windows' own uninstaller (`unins000.exe /VERYSILENT /OBSPETUNINSTALL=<uninstall.txt>`), signs this OBS out on sindruid.com, closes OBS, and opens it again once the plugin is gone. The same limits as updating apply, and a copy installed by hand is told which folder to delete. Files go to `%TEMP%\obspet-uninstall\`. `OBSPET_SETUP_DIR` makes a test install count as installed by Setup.

## Known limits

- Two OBS instances signed in to one account both get every event, so chat reactions use credit twice.
- YouTube shows only the signed-in channel's chat. OBSPETS looks for a YouTube stream only while its own OBS streams, so with a second streaming PC (the pet sent over NDI), YouTube works only if you're live before this OBS opens. YouTube's API has no raids, and subscribers who keep their subscriptions private never show.
- Extra canvases (OBS 31+ vertical setups) aren't supported. The pet uses the main canvas.
- The sign-in (`account.json`) is encrypted with DPAPI for the Windows user, so it can't be copied to another PC or user.
- Uninstalling from Windows' "Installed apps" deletes the local sign-in but doesn't sign the OBS out on the website. Uninstalling from the settings page does both.
- When Desktop Audio records the monitoring device, a recording track without Desktop Audio misses sounds set to both.

## Building (Windows x64)

You don't need to build OBSPETS to use it: the installer is at [sindruid.com/streamtools/obspets](https://sindruid.com/streamtools/obspets).

You need Visual Studio 2022 with **Desktop development with C++** and Windows SDK 10.0.22621, and CMake 3.28+ (Visual Studio ships one). The build is [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) with only its Windows parts.

```powershell
cmake --preset windows-x64          # once: downloads OBS 31.1.1 sources and obs-deps into .deps/
cmake --build --preset windows-x64  # RelWithDebInfo: build_x64/RelWithDebInfo/obspet.dll
```

Never run `cmake --install` without `--prefix`: the default is `C:\ProgramData\obs-studio\plugins`, the live OBS plugin folder.

```powershell
cmake --install build_x64 --config RelWithDebInfo --prefix <folder>
```

That gives `<folder>/obspet/obspet.dll` and `<folder>/obspet/data/`, the layout OBS 33 loads. OBS 32 only looks in `obspet/bin/64bit/`, so copy the dll there too to try it on 32 (the installer and the zip have both). To try a build, close OBS, install into `%ProgramData%\obs-studio\plugins`, start OBS and look for `[obspet]` lines in **Help → Log Files**.

`OBSPET_BACKEND` points the plugin at another backend instead of `https://sindruid.com`. Sign out before switching. The account is kept in `%APPDATA%\obs-studio\plugin_config\obspet\`.

Previews (build the target, then run it):

- `--target model3d-preview`: `python tools/model3d-preview.py data/packs/cat-ginger out.png [--turns 8] [--puff 2.2] [--hide-legs] [--mask] [--brim W] [--disco BEAT]` draws the spin's 3D model.
- `--target notice-preview`: `build_x64/RelWithDebInfo/notice-preview.exe OUT_DIR` draws the credit card to BMPs. `--live` shows the real window, and `--logic` tests when it shows. In OBS, `OBSPET_NOTICE_TEST=low` or `=out` shows the card.

## Packaging

The installer needs [Inno Setup](https://jrsoftware.org/isinfo.php) 6.7+.

```powershell
python tools/package.py                    # newest dll in build_x64 -> dist/OBSPETS-<version>-setup.exe and -windows-x64.zip
python tools/package.py --source-url URL   # override the source link in SOURCE.txt (default: github.com/Sindruid/OBSPETS)
python tools/package.py --dll path\to\obspet.dll --no-pdb
python tools/package.py --no-installer     # only the zip
python tools/package.py --sign "signtool sign /fd sha256 /tr <timestamp url> /td sha256 /a $f"
```

- The version comes from `buildspec.json`. Bump it there and rebuild, so the dll carries it too.
- The script checks the dll is an x64 build, warns if `src/` changed since it was built, and refuses packs marked private or pointing outside their own folder. Bundle only art and sounds licensed for redistribution.
- The installer never closes OBS (that could end a stream); it asks you to. Uninstalling keeps your packs and settings in `%APPDATA%\obs-studio\plugin_config\obspet`, unless the settings page's Uninstall was asked to delete them.
- The zip is for installing by hand: `README.txt`, `SOURCE.txt`, `THIRD-PARTY.txt`, `LICENSE.txt` and the `obspet/` folder.

## Licensing

- The plugin links libobs (GPLv2), so it's licensed **GPLv2 or later** (`LICENSE`). It ships as `LICENSE.txt` in the zip and the installed plugin folder, with `SOURCE.txt` saying where the source is.
- **Lua 5.4** is MIT. Its notice ships in `THIRD-PARTY.txt`.
- The backend at sindruid.com is a separate service the plugin only talks to over HTTP. Character packs are data under their own licenses (each pack's `LICENSE.txt`). The built-in hats are drawn by `tools/draw-hats.py` and are under the plugin's license (`data/hats/SOURCES.md`).
