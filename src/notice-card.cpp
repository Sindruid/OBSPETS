// The notice card (see notice-card.hpp). Its look follows OBSPETS Settings' banners
// (data/settings/settings.css: .banner.warn / .banner.err): a dark panel, square corners, a 3 px
// bar on the left in the notice's color fading into the panel, then the text and one button.
#include "notice-card.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace obspet::card {

namespace {

const wchar_t *CLASS = L"OBSPETS.NoticeCard";
const UINT_PTR TICK = 1;
const UINT TICK_MS = 200;

// (settings.css)
const COLORREF PANEL = RGB(0x16, 0x16, 0x16), LINE = RGB(0x34, 0x34, 0x34), TEXT = RGB(0xf2, 0xf2, 0xf2),
	       BODY = RGB(0xa3, 0xa3, 0xa3), FAINT = RGB(0x6f, 0x6f, 0x6f), ACCENT = RGB(0xe2, 0x4b, 0x1a),
	       ACCENT_HOVER = RGB(0xf0, 0x60, 0x2f), WARN = RGB(0xe8, 0xb4, 0x4c), DANGER = RGB(0xef, 0x6b, 0x6b),
	       GHOST_EDGE = RGB(0x4a, 0x4a, 0x4a), GHOST_EDGE_HOVER = RGB(0x6a, 0x6a, 0x6a), GHOST_HOVER = RGB(0x22, 0x22, 0x22);

// layout, in pixels at 96 dpi
const int W = 344, BAR = 3, PAD_L = 18, PAD_R = 16, PAD_T = 13, PAD_B = 15, X_SIZE = 26, BTN_H = 28, BTN_PAD = 14;
const int MARGIN_R = 16, MARGIN_T = 44;   // from the top-right of OBS's window (below its menu bar)

HWND wnd = nullptr, owner_ = nullptr;
Content content;
std::function<void(End)> done_;
int hover_ = 0;
double seen_ = 0;   // seconds OBS was in front with the card up
ULONGLONG last_ = 0;
UINT dpi_ = 96;
bool registered = false;

int px(int v, UINT dpi) { return MulDiv(v, (int)dpi, 96); }

COLORREF mix(COLORREF a, COLORREF b, double t)   // a -> b
{
	auto c = [t](int x, int y) { return (int)std::lround(x + (y - x) * t); };
	return RGB(c(GetRValue(a), GetRValue(b)), c(GetGValue(a), GetGValue(b)), c(GetBValue(a), GetBValue(b)));
}

COLORREF tone_color(Tone t) { return t == Tone::Danger ? DANGER : WARN; }

// The system's UI face (Segoe UI) at `size_px` (at 96 dpi), with ClearType.
HFONT font(UINT dpi, int size_px, int weight)
{
	NONCLIENTMETRICSW m{sizeof(m)};
	SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0);
	LOGFONTW lf = m.lfMessageFont;
	lf.lfHeight = -px(size_px, dpi);
	lf.lfWidth = 0;
	lf.lfWeight = weight;
	lf.lfItalic = FALSE;
	lf.lfQuality = CLEARTYPE_QUALITY;
	return CreateFontIndirectW(&lf);
}

struct Fonts {
	HFONT eyebrow, title, body, button, x;
	explicit Fonts(UINT dpi)
		: eyebrow(font(dpi, 10, FW_SEMIBOLD)), title(font(dpi, 14, FW_SEMIBOLD)), body(font(dpi, 12, FW_NORMAL)),
		  button(font(dpi, 12, FW_SEMIBOLD)), x(font(dpi, 17, FW_NORMAL))
	{
	}
	~Fonts()
	{
		for (HFONT f : {eyebrow, title, body, button, x})
			DeleteObject(f);
	}
};

// Where everything goes, for drawing and for clicks.
struct Layout {
	SIZE size{};
	RECT eyebrow{}, title{}, body{}, button{}, x{};
};

int text_height(HDC dc, HFONT f, const std::wstring &s, int width)
{
	if (s.empty())
		return 0;
	HGDIOBJ old = SelectObject(dc, f);
	RECT r{0, 0, width, 0};
	DrawTextW(dc, s.c_str(), (int)s.size(), &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
	SelectObject(dc, old);
	return r.bottom;
}

int text_width(HDC dc, HFONT f, const std::wstring &s)
{
	HGDIOBJ old = SelectObject(dc, f);
	SIZE sz{};
	GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &sz);
	SelectObject(dc, old);
	return sz.cx;
}

Layout lay_out(HDC dc, const Fonts &f, const Content &c, UINT dpi)
{
	Layout l;
	int w = px(W, dpi), left = px(BAR + PAD_L, dpi), right = w - px(PAD_R, dpi), xs = px(X_SIZE, dpi);
	int y = px(PAD_T, dpi);
	l.x = {w - px(8, dpi) - xs, px(7, dpi), w - px(8, dpi), px(7, dpi) + xs};
	int hw = right - left - xs + px(PAD_R - 8, dpi);   // the heading stops short of the ×
	int h = text_height(dc, f.eyebrow, c.eyebrow, hw);
	l.eyebrow = {left, y, left + hw, y + h};
	y += h + (h ? px(2, dpi) : 0);
	h = text_height(dc, f.title, c.title, hw);
	l.title = {left, y, left + hw, y + h};
	y += h + px(4, dpi);
	h = text_height(dc, f.body, c.body, right - left);
	l.body = {left, y, right, y + h};
	y += h + px(13, dpi);
	int bw = text_width(dc, f.button, c.action) + 2 * px(BTN_PAD, dpi);
	l.button = {left, y, left + bw, y + px(BTN_H, dpi)};
	y = l.button.bottom + px(PAD_B, dpi);
	l.size = {w, y};
	return l;
}

Layout lay_out(const Content &c, UINT dpi)
{
	HDC dc = CreateCompatibleDC(nullptr);
	Fonts f(dpi);
	Layout l = lay_out(dc, f, c, dpi);
	DeleteDC(dc);
	return l;
}

void fill(HDC dc, const RECT &r, COLORREF c)
{
	HBRUSH b = CreateSolidBrush(c);
	FillRect(dc, &r, b);
	DeleteObject(b);
}

void text(HDC dc, HFONT f, COLORREF color, const std::wstring &s, RECT r, UINT flags)
{
	HGDIOBJ old = SelectObject(dc, f);
	SetTextColor(dc, color);
	DrawTextW(dc, s.c_str(), (int)s.size(), &r, flags | DT_NOPREFIX);
	SelectObject(dc, old);
}

void end(End e)
{
	if (!wnd)
		return;
	HWND w = std::exchange(wnd, nullptr);
	auto cb = std::move(done_);
	done_ = nullptr;
	KillTimer(w, TICK);
	DestroyWindow(w);
	if (cb)
		cb(e);
}

// Over the top-right of OBS's window, at OBS's DPI.
void place()
{
	if (!wnd || !owner_)
		return;
	UINT dpi = GetDpiForWindow(owner_);
	if (!dpi)
		dpi = 96;
	if (dpi != dpi_) {
		dpi_ = dpi;
		InvalidateRect(wnd, nullptr, FALSE);
	}
	SIZE s = measure(content, dpi_);
	RECT r;
	GetClientRect(owner_, &r);
	POINT tr{r.right, r.top};
	ClientToScreen(owner_, &tr);
	int x = tr.x - px(MARGIN_R, dpi_) - s.cx, y = tr.y + px(MARGIN_T, dpi_);
	SetWindowPos(wnd, nullptr, x, y, s.cx, s.cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

int hit(POINT p)
{
	Layout l = lay_out(content, dpi_);
	if (PtInRect(&l.button, p))
		return 1;
	if (PtInRect(&l.x, p))
		return 2;
	return 0;
}

void tick()
{
	if (!IsWindow(owner_))
		return end(End::Closed);
	ULONGLONG now = GetTickCount64();
	double dt = (now - last_) / 1000.0;
	last_ = now;
	// minimized, Windows hides it with OBS; hidden to the tray, it doesn't, so this does
	bool up = IsWindowVisible(owner_) && !IsIconic(owner_);
	if (!up && IsWindowVisible(wnd))
		ShowWindow(wnd, SW_HIDE);
	else if (up && !IsIconic(owner_) && !IsWindowVisible(wnd))
		ShowWindow(wnd, SW_SHOWNOACTIVATE);
	place();
	// counts only while OBS (or one of its windows) is in front, and not while the mouse is on it
	HWND fg = GetForegroundWindow();
	DWORD pid = 0;
	if (fg)
		GetWindowThreadProcessId(fg, &pid);
	POINT p;
	GetCursorPos(&p);
	RECT r;
	GetWindowRect(wnd, &r);
	bool over = PtInRect(&r, p) != FALSE;
	if (pid == GetCurrentProcessId() && !IsIconic(owner_) && IsWindowVisible(owner_) && !over)
		seen_ += std::min(dt, 1.0);
	if (seen_ >= AUTO_HIDE_S)
		end(End::TimedOut);
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg) {
	case WM_MOUSEACTIVATE:
		return MA_NOACTIVATE;   // clicking it never takes focus from OBS (or a game)
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(h, &ps);
		RECT r;
		GetClientRect(h, &r);
		HDC mem = CreateCompatibleDC(dc);
		HBITMAP bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
		HGDIOBJ old = SelectObject(mem, bmp);
		paint(mem, content, dpi_, hover_);
		BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
		SelectObject(mem, old);
		DeleteObject(bmp);
		DeleteDC(mem);
		EndPaint(h, &ps);
		return 0;
	}
	case WM_MOUSEMOVE: {
		int nh = hit({(short)LOWORD(lp), (short)HIWORD(lp)});
		if (nh != hover_) {
			hover_ = nh;
			InvalidateRect(h, nullptr, FALSE);
		}
		TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
		TrackMouseEvent(&t);
		return 0;
	}
	case WM_MOUSELEAVE:
		if (hover_) {
			hover_ = 0;
			InvalidateRect(h, nullptr, FALSE);
		}
		return 0;
	case WM_SETCURSOR:
		if (LOWORD(lp) == HTCLIENT && hover_) {
			SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_HAND));
			return TRUE;
		}
		break;
	case WM_LBUTTONUP: {
		int at = hit({(short)LOWORD(lp), (short)HIWORD(lp)});
		if (at == 1)
			end(End::Action);
		else if (at == 2)
			end(End::Dismissed);
		return 0;
	}
	case WM_TIMER:
		if (wp == TICK && h == wnd)
			tick();
		return 0;
	}
	return DefWindowProcW(h, msg, wp, lp);
}

} // namespace

SIZE measure(const Content &c, UINT dpi)
{
	return lay_out(c, dpi).size;
}

void paint(HDC dc, const Content &c, UINT dpi, int hover)
{
	Fonts f(dpi);
	Layout l = lay_out(dc, f, c, dpi);
	int w = l.size.cx, h = l.size.cy;
	COLORREF tc = tone_color(c.tone);
	// the panel, tinted with the notice's color on the left (settings.css: dim at 12%, gone by 40%)
	COLORREF tint = mix(PANEL, tc, 0.12);
	int fade = (int)(w * 0.4);
	for (int x = 0; x < w; x++) {
		RECT col{x, 0, x + 1, h};
		fill(dc, col, x < fade ? mix(tint, PANEL, (double)x / fade) : PANEL);
	}
	// a hairline border, and the bar
	HBRUSH line = CreateSolidBrush(LINE);
	RECT all{0, 0, w, h};
	FrameRect(dc, &all, line);
	DeleteObject(line);
	fill(dc, {0, 0, px(BAR, dpi), h}, tc);

	SetBkMode(dc, TRANSPARENT);
	text(dc, f.eyebrow, FAINT, c.eyebrow, l.eyebrow, DT_WORDBREAK);
	text(dc, f.title, TEXT, c.title, l.title, DT_WORDBREAK);
	text(dc, f.body, BODY, c.body, l.body, DT_WORDBREAK);
	if (c.tone == Tone::Danger) {   // out: the one thing to do, filled
		fill(dc, l.button, hover == 1 ? ACCENT_HOVER : ACCENT);
		text(dc, f.button, RGB(255, 255, 255), c.action, l.button, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	} else {   // running low: only a heads-up, so a quiet outlined button
		fill(dc, l.button, hover == 1 ? GHOST_HOVER : PANEL);
		HBRUSH edge = CreateSolidBrush(hover == 1 ? GHOST_EDGE_HOVER : GHOST_EDGE);
		FrameRect(dc, &l.button, edge);
		DeleteObject(edge);
		text(dc, f.button, TEXT, c.action, l.button, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	}
	text(dc, f.x, hover == 2 ? TEXT : FAINT, L"×", l.x, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

bool show(HWND owner, const Content &c, std::function<void(End)> done, bool exclude_capture)
{
	close();
	if (!owner)
		return false;
	HINSTANCE inst = GetModuleHandleW(nullptr);
	if (!registered) {
		WNDCLASSEXW wc{sizeof(wc)};
		wc.lpfnWndProc = proc;
		wc.hInstance = inst;
		wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
		wc.lpszClassName = CLASS;
		if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			return false;
		registered = true;
	}
	owner_ = owner;
	content = c;
	hover_ = 0;
	seen_ = 0;
	last_ = GetTickCount64();
	dpi_ = GetDpiForWindow(owner);
	if (!dpi_)
		dpi_ = 96;
	// owned by OBS's window: above it, below anything else, gone with it when it's minimized
	wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, CLASS, L"OBSPETS", WS_POPUP, 0, 0, 1, 1, owner, nullptr, inst, nullptr);
	if (!wnd)
		return false;
	done_ = std::move(done);
	// left out of screen captures (a Display Capture of this screen, a stream of OBS's window). Older
	// Windows 10 can't leave it out: then it shows as black in a capture rather than as itself.
	if (exclude_capture && !SetWindowDisplayAffinity(wnd, 0x00000011 /* WDA_EXCLUDEFROMCAPTURE */))
		SetWindowDisplayAffinity(wnd, WDA_MONITOR);
	place();
	ShowWindow(wnd, SW_SHOWNOACTIVATE);
	SetTimer(wnd, TICK, TICK_MS, nullptr);
	return true;
}

void close()
{
	end(End::Closed);
}

bool showing()
{
	return wnd != nullptr;
}

Tone tone()
{
	return content.tone;
}

void shutdown()
{
	close();
	if (registered) {
		UnregisterClassW(CLASS, GetModuleHandleW(nullptr));
		registered = false;
	}
}

} // namespace obspet::card
