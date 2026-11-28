// A small notice card over OBS's window (plain Win32: OBSPETS has no Qt). It sits in the top-right
// corner of OBS's preview, never takes focus, never covers other apps (it's owned by OBS's window,
// not topmost) and is left out of screen captures, so it can't end up on stream.
//
// It hides itself after AUTO_HIDE_S seconds that OBS was in front (not while the mouse is on it),
// or when its button or × is clicked. Only one at a time. UI thread only.
//
// No libobs here, so tools/notice-preview.cpp can draw it to a picture.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <functional>
#include <string>

namespace obspet::card {

enum class Tone { Warn, Danger };

struct Content {
	Tone tone = Tone::Warn;
	std::wstring eyebrow;   // small, above the title: whose notice it is ("OBSPETS")
	std::wstring title, body, action;
};

// How a card ended: its button, its ×, or it timed out after being seen. (Closed: close() or
// shutdown(), not the streamer.)
enum class End { Action, Dismissed, TimedOut, Closed };

constexpr double AUTO_HIDE_S = 15;

// Shows `c` over `owner` (OBS's main window), replacing any card showing. `done` is called once,
// when it ends. `exclude_capture` false is for previews of the card itself.
bool show(HWND owner, const Content &c, std::function<void(End)> done, bool exclude_capture = true);
void close();          // ends the card showing, if any (End::Closed)
bool showing();
Tone tone();           // of the card showing
void shutdown();       // OBS is closing: close, and unregister the window class

// Its size and look at `dpi`, for the window and for previews (`hover`: 0 none, 1 button, 2 ×).
SIZE measure(const Content &c, UINT dpi);
void paint(HDC dc, const Content &c, UINT dpi, int hover);

} // namespace obspet::card
