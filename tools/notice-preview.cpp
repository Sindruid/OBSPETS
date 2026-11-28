// Draws the credit notice cards (src/notice-card.cpp) to BMPs, to see how they look without OBS:
//   cmake --build build_x64 --config RelWithDebInfo --target notice-preview
//   build_x64/RelWithDebInfo/notice-preview.exe OUT_DIR
// Each card is drawn on a patch of OBS's dark theme, at 100% and 150% scale, plain and hovered.
//   notice-preview.exe --logic          runs the credit notice's when-to-show through its cases
//   notice-preview.exe OUT_DIR --live   also shows the real window over a stand-in for OBS, and grabs
//                                       the screen with it left in captures and left out (live*.bmp)
#include "../src/credit-notice-logic.hpp"
#include "../src/notice-card.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace obspet::card;

static void save_bmp(HDC dc, HBITMAP bmp, int w, int h, const std::wstring &path)
{
	BITMAPINFO bi{};
	bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 24, BI_RGB};
	int stride = (w * 3 + 3) & ~3;
	std::vector<unsigned char> px(stride * h);
	GetDIBits(dc, bmp, 0, h, px.data(), &bi, DIB_RGB_COLORS);
	BITMAPFILEHEADER fh{0x4D42, (DWORD)(sizeof(fh) + sizeof(BITMAPINFOHEADER) + px.size()), 0, 0, sizeof(fh) + sizeof(BITMAPINFOHEADER)};
	bi.bmiHeader.biHeight = -h;
	FILE *f = _wfopen(path.c_str(), L"wb");
	if (!f)
		return;
	fwrite(&fh, sizeof(fh), 1, f);
	fwrite(&bi.bmiHeader, sizeof(BITMAPINFOHEADER), 1, f);
	fwrite(px.data(), 1, px.size(), f);
	fclose(f);
}

static void draw(const Content &c, UINT dpi, int hover, const std::wstring &path)
{
	SIZE s = measure(c, dpi);
	int m = MulDiv(24, dpi, 96), w = s.cx + 2 * m, h = s.cy + 2 * m;
	HDC screen = GetDC(nullptr);
	HDC dc = CreateCompatibleDC(screen);
	HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
	HGDIOBJ old = SelectObject(dc, bmp);
	HBRUSH bg = CreateSolidBrush(RGB(0x1d, 0x1f, 0x26));   // OBS's Yami theme, behind the preview
	RECT all{0, 0, w, h};
	FillRect(dc, &all, bg);
	DeleteObject(bg);
	SetViewportOrgEx(dc, m, m, nullptr);
	paint(dc, c, dpi, hover);
	SetViewportOrgEx(dc, 0, 0, nullptr);
	SelectObject(dc, old);
	save_bmp(dc, bmp, w, h, path);
	DeleteObject(bmp);
	DeleteDC(dc);
	ReleaseDC(nullptr, screen);
}

// ------------------------------------------------------------------ --logic

static int logic()
{
	namespace cn = obspet::credit_notice;
	int fails = 0;
	cn::Seen seen;
	bool up = false, up_out = false;   // the card, as the tick would leave it
	// one tick: `ended` = the streamer saw the card up (timed out, × or the button)
	auto tick = [&](const char *what, cn::Now n, int want_show, bool want_close, bool ended = false) {
		n.showing = up;
		n.showing_out = up_out;
		cn::Step r = cn::step(n, seen);
		bool ok = r.show == want_show && r.close == want_close;
		wprintf(L"%-4s %S (show %d close %d, seen low %d out %d)\n", ok ? L"ok" : L"FAIL", what, r.show, (int)r.close,
			(int)seen.low, (int)seen.out);
		fails += !ok;
		if (r.close)
			up = false;
		if (r.show) {
			up = true;
			up_out = r.show == 2;
		}
		if (ended && up) {
			cn::mark(seen, up_out);
			up = false;
		}
	};
	auto now = [](const char *state) {
		cn::Now n;
		n.known = true;
		n.account = "twitch:a";
		n.state = state;
		return n;
	};
	tick("first config: ok", now("ok"), 0, false);
	tick("goes low: card", now("low"), 1, false);
	tick("still low, card up: nothing", now("low"), 0, false, true);
	tick("low, after seeing it: nothing", now("low"), 0, false);
	tick("out: card", now("out"), 2, false);
	tick("out, card up while low->out again: nothing", now("out"), 0, false, true);
	tick("out, after seeing it: nothing", now("out"), 0, false);
	tick("some added, still low: nothing (out covers low)", now("low"), 0, false);
	tick("topped up: ok, resets", now("ok"), 0, false);
	tick("low again: card again", now("low"), 1, false);
	tick("out while the low card is up: swap", now("out"), 2, true);
	tick("credit added while the out card is up: close", now("ok"), 0, true);
	tick("low", now("low"), 1, false);
	cn::Now so = now("low");
	so.known = false;
	tick("signed out with the card up: close", so, 0, true);
	tick("signed in again, low card was never seen: card", now("low"), 1, false, true);
	cn::Seen kept = seen;   // a restart: what credit-notice.json kept
	seen = kept;
	up = false;
	tick("restart, still low: nothing", now("low"), 0, false);
	cn::Now other = now("low");
	other.account = "kick:b";
	tick("another account, low: card", other, 1, false, true);
	tick("back to the first account, out: card (one account is remembered at a time)", now("out"), 2, false, true);
	seen = {"twitch:a", false, false};
	cn::Now set = now("out");
	set.settings_open = true;
	set.settings_saw = "ok";
	tick("out, settings open but showed ok: no card, not seen", set, 0, false);
	set.settings_saw = "out";
	tick("out, settings showed out: no card, seen", set, 0, false);
	tick("settings closed, out: nothing (seen there)", now("out"), 0, false);
	seen = {"twitch:a", false, false};
	tick("low: card", now("low"), 1, false);
	set = now("low");
	set.settings_open = true;
	tick("settings opened with the card up: close", set, 0, true);
	seen = {"twitch:a", false, false};
	cn::Now idle = now("low");
	idle.uses_credit = false;
	tick("low, no pet / React to chat and Auto mod off: nothing", idle, 0, false);
	tick("pet added: card", now("low"), 1, false);
	wprintf(fails ? L"%d FAILED\n" : L"all ok\n", fails);
	return fails ? 1 : 0;
}

// ------------------------------------------------------------------ --live

static void pump(DWORD ms)
{
	ULONGLONG until = GetTickCount64() + ms;
	MSG m;
	while (GetTickCount64() < until) {
		while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&m);
			DispatchMessageW(&m);
		}
		Sleep(10);
	}
}

static void grab(HWND owner, const std::wstring &path)
{
	RECT r;
	GetWindowRect(owner, &r);
	int w = r.right - r.left, h = r.bottom - r.top;
	HDC screen = GetDC(nullptr);
	HDC dc = CreateCompatibleDC(screen);
	HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
	HGDIOBJ old = SelectObject(dc, bmp);
	BitBlt(dc, 0, 0, w, h, screen, r.left, r.top, SRCCOPY | CAPTUREBLT);
	SelectObject(dc, old);
	save_bmp(dc, bmp, w, h, path);
	DeleteObject(bmp);
	DeleteDC(dc);
	ReleaseDC(nullptr, screen);
}

static int live(const std::wstring &dir, const Content &c)
{
	WNDCLASSW wc{};
	wc.lpfnWndProc = DefWindowProcW;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.hbrBackground = CreateSolidBrush(RGB(0x1d, 0x1f, 0x26));
	wc.lpszClassName = L"StandInForOBS";
	RegisterClassW(&wc);
	HWND owner = CreateWindowExW(0, wc.lpszClassName, L"stand-in for OBS", WS_OVERLAPPEDWINDOW, 80, 80, 900, 560,
				     nullptr, nullptr, wc.hInstance, nullptr);
	ShowWindow(owner, SW_SHOW);
	SetForegroundWindow(owner);
	HWND focus_before = GetFocus();
	int ended = -1;
	for (bool exclude : {false, true}) {
		show(owner, c, [&](End e) { ended = (int)e; }, exclude);
		pump(600);
		grab(owner, dir + (exclude ? L"/live-excluded.bmp" : L"/live-included.bmp"));
		wprintf(L"%s: showing=%d, owner still active=%d, focus kept=%d\n", exclude ? L"excluded" : L"included", showing(),
			GetActiveWindow() == owner || GetForegroundWindow() == owner, GetFocus() == focus_before);
	}
	HWND card = FindWindowW(L"OBSPETS.NoticeCard", nullptr);
	ShowWindow(owner, SW_HIDE);   // OBS hidden to the tray
	pump(500);
	wprintf(L"owner hidden: card visible=%d (want 0)", IsWindowVisible(card));
	ShowWindow(owner, SW_SHOW);
	pump(500);
	wprintf(L", shown again: card visible=%d (want 1)", IsWindowVisible(card));
	ShowWindow(owner, SW_MINIMIZE);
	pump(500);
	wprintf(L", minimized: %d (want 0)", IsWindowVisible(card));
	ShowWindow(owner, SW_RESTORE);
	pump(500);
	wprintf(L", restored: %d (want 1)", IsWindowVisible(card));
	puts("");
	close();
	wprintf(L"ended as %d (3 = Closed)\n", ended);
	DestroyWindow(owner);
	shutdown();
	return 0;
}

int wmain(int argc, wchar_t **argv)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	if (argc > 1 && std::wstring(argv[1]) == L"--logic")
		return logic();
	std::wstring dir = argc > 1 ? argv[1] : L".";
	Content low{Tone::Warn, L"OBSPETS", L"Credit is running low",
		    L"About 120 reactions to chat left. After that, reactions to chat and Auto mod pause.", L"Add credit"};
	Content out{Tone::Danger, L"OBSPETS", L"Out of credit",
		    L"Your pets have stopped reacting to chat, and Auto mod is paused. Alerts and everything else still work.", L"Add credit"};
	for (UINT dpi : {96u, 144u}) {
		std::wstring sfx = dpi == 96 ? L"" : L"@150";
		draw(low, dpi, 0, dir + L"/low" + sfx + L".bmp");
		draw(low, dpi, 1, dir + L"/low-hover" + sfx + L".bmp");
		draw(out, dpi, 0, dir + L"/out" + sfx + L".bmp");
		draw(out, dpi, 1, dir + L"/out-hover" + sfx + L".bmp");
	}
	if (argc > 2 && std::wstring(argv[2]) == L"--live")
		return live(dir, out);
	return 0;
}
