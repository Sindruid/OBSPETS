// A copy of obs-shared/sintools-chat/kit.cpp in the stream-tools repo (tools/sync-shared-chat.py).
// Change that one and copy it again, not this.
// The overlays' drawing helpers (see kit.hpp). Sizes, colors and fonts are the old pages'
// (sources/chat/, sources/alerts/), turned from CSS into pixels.
#include "kit.hpp"
#include "images.hpp"
#include "util.hpp"

#include <obs-module.h>

#include <QDir>
#include <QFontDatabase>
#include <QHash>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ov {

namespace {

// ------------------------------------------------------------------ paper grain and the seal's blotches

uint32_t hash2(int x, int y, uint32_t seed)
{
	uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

// value noise on a lattice that wraps every (px, py) cells, so the tile repeats seamlessly
float vnoise(float x, float y, int px, int py, uint32_t seed)
{
	int xi = (int)std::floor(x), yi = (int)std::floor(y);
	float fx = x - xi, fy = y - yi;
	auto at = [&](int i, int j) {
		i = ((i % px) + px) % px;
		j = ((j % py) + py) % py;
		return (hash2(i, j, seed) & 0xFFFF) / 65535.f;
	};
	float a = at(xi, yi), b = at(xi + 1, yi), c = at(xi, yi + 1), d = at(xi + 1, yi + 1);
	float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
	return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

// like SVG's feTurbulence type="fractalNoise": 0..1, around 0.5
float fbm(int x, int y, int size, float fx, float fy, int octaves, uint32_t seed)
{
	float sum = 0, amp = 1, norm = 0;
	for (int o = 0; o < octaves; o++) {
		int cx = std::max(1, (int)std::lround(size * fx * (1 << o)));
		int cy = std::max(1, (int)std::lround(size * fy * (1 << o)));
		sum += amp * vnoise((float)x * cx / size, (float)y * cy / size, cx, cy, seed + o * 101);
		norm += amp;
		amp *= 0.5f;
	}
	return sum / norm;
}

QImage noise_tile(int size, float fx, float fy, int octaves, uint32_t seed, float r, float g, float b,
		  float (*alpha)(float))
{
	QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
	for (int y = 0; y < size; y++) {
		auto *row = reinterpret_cast<QRgb *>(img.scanLine(y));
		for (int x = 0; x < size; x++) {
			float a = std::clamp(alpha(fbm(x, y, size, fx, fy, octaves, seed)), 0.f, 1.f);
			row[x] = qRgba(qRound(r * a * 255), qRound(g * a * 255), qRound(b * a * 255), qRound(a * 255));
		}
	}
	return img;
}

QHash<QString, std::weak_ptr<Anim>> g_anims; // url@px (UI thread)

} // namespace

std::shared_ptr<const Anim> anim_of(const QString &key, const cp::Img &img)
{
	if (auto a = g_anims.value(key).lock())
		return a;
	auto a = std::make_shared<Anim>();
	a->frames = img.frames;
	a->ends_ms = img.ends_ms;
	a->loop_ms = img.loop_ms;
	g_anims.insert(key, a);
	if (g_anims.size() > 512) // (forget the ones no line holds any more)
		for (auto it = g_anims.begin(); it != g_anims.end();)
			it = it.value().expired() ? g_anims.erase(it) : std::next(it);
	return a;
}

namespace kit {

// the chips' and the strip's grain: a faint brown speckle (the pages' feTurbulence .85-.9, alpha .09-.1)
const QImage &grain()
{
	static const QImage t = noise_tile(160, 0.9f, 0.9f, 2, 7, .35f, .3f, .25f, [](float n) { return .09f * (.5f + 2.f * (n - .5f)); });
	return t;
}
// the seal's paper showing through its red: streaks (feTurbulence .06 .5, alpha -2.2 n + 1.05)
const QImage &blotch()
{
	static const QImage t = noise_tile(120, 0.06f, 0.5f, 3, 4, .93f, .9f, .84f, [](float n) { return 1.05f - 2.2f * n; });
	return t;
}

// ------------------------------------------------------------------ shapes, shadows

// a rectangle with its own radius at each corner (CSS: top-left, top-right, bottom-right, bottom-left)
QPainterPath rrect(QRectF r, qreal tl, qreal tr, qreal br, qreal bl)
{
	QPainterPath p;
	p.moveTo(r.left() + tl, r.top());
	p.lineTo(r.right() - tr, r.top());
	p.quadTo(r.right(), r.top(), r.right(), r.top() + tr);
	p.lineTo(r.right(), r.bottom() - br);
	p.quadTo(r.right(), r.bottom(), r.right() - br, r.bottom());
	p.lineTo(r.left() + bl, r.bottom());
	p.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - bl);
	p.lineTo(r.left(), r.top() + tl);
	p.quadTo(r.left(), r.top(), r.left() + tl, r.top());
	p.closeSubpath();
	return p;
}

// three box blurs of an 8-bit mask: close to a gaussian of sigma ~ radius (CSS blur radius / 2)
void blur_mask(QImage &m, int sigma)
{
	if (sigma <= 0)
		return;
	int r = std::max(1, (int)std::lround(std::sqrt(12.0 * sigma * sigma / 3 + 1) / 2));
	int w = m.width(), h = m.height();
	std::vector<uint8_t> tmp(std::max(w, h));
	auto pass = [&](uint8_t *base, int n, int stride) {
		int sum = 0, win = 2 * r + 1;
		auto px = [&](int i) { return i < 0 || i >= n ? 0 : base[i * stride]; };
		for (int i = -r; i <= r; i++)
			sum += px(i);
		for (int i = 0; i < n; i++) {
			tmp[i] = (uint8_t)(sum / win);
			sum += px(i + r + 1) - px(i - r);
		}
		for (int i = 0; i < n; i++)
			base[i * stride] = tmp[i];
	};
	for (int k = 0; k < 3; k++) {
		for (int y = 0; y < h; y++)
			pass(m.scanLine(y), w, 1);
		for (int x = 0; x < w; x++)
			pass(m.bits() + x, h, (int)m.bytesPerLine());
	}
}

// a soft shadow of `path` (CSS box-shadow: offset, blur radius, color), the size of `size`
QImage shadow(const QPainterPath &path, QSize size, QPointF off, int blur, QColor c)
{
	QImage m(size, QImage::Format_Alpha8);
	m.fill(0);
	{
		QPainter p(&m);
		p.setRenderHint(QPainter::Antialiasing);
		p.translate(off);
		p.fillPath(path, Qt::black);
	}
	blur_mask(m, blur / 2);
	QImage out(size, QImage::Format_ARGB32_Premultiplied);
	for (int y = 0; y < size.height(); y++) {
		const uint8_t *s = m.constScanLine(y);
		auto *d = reinterpret_cast<QRgb *>(out.scanLine(y));
		for (int x = 0; x < size.width(); x++) {
			float a = s[x] / 255.f * c.alphaF();
			d[x] = qRgba(qRound(c.red() * a), qRound(c.green() * a), qRound(c.blue() * a), qRound(a * 255));
		}
	}
	return out;
}

QImage shadow_of(const QImage &img, QPointF off, int blur, QColor c)
{
	QImage m(img.size(), QImage::Format_Alpha8);
	m.fill(0);
	{
		QPainter p(&m);
		p.drawImage(off, img);
	}
	blur_mask(m, std::max(1, blur / 2));
	QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
	for (int y = 0; y < img.height(); y++) {
		const uint8_t *s = m.constScanLine(y);
		auto *d = reinterpret_cast<QRgb *>(out.scanLine(y));
		for (int x = 0; x < img.width(); x++) {
			float a = s[x] / 255.f * c.alphaF();
			d[x] = qRgba(qRound(c.red() * a), qRound(c.green() * a), qRound(c.blue() * a), qRound(a * 255));
		}
	}
	return out;
}

// CSS text-shadow for a layer: its own alpha, moved and blurred, under it
QImage with_text_shadow(const QImage &img, QPointF off, int blur, QColor c)
{
	QImage m(img.size(), QImage::Format_Alpha8);
	m.fill(0);
	{
		QPainter p(&m);
		p.drawImage(off, img);
	}
	blur_mask(m, std::max(1, blur / 2));
	QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
	for (int y = 0; y < img.height(); y++) {
		const uint8_t *s = m.constScanLine(y);
		auto *d = reinterpret_cast<QRgb *>(out.scanLine(y));
		for (int x = 0; x < img.width(); x++) {
			float a = s[x] / 255.f * c.alphaF();
			d[x] = qRgba(qRound(c.red() * a), qRound(c.green() * a), qRound(c.blue() * a), qRound(a * 255));
		}
	}
	QPainter p(&out);
	p.drawImage(0, 0, img);
	return out;
}

QImage blank(int w, int h)
{
	QImage img(std::max(1, w), std::max(1, h), QImage::Format_ARGB32_Premultiplied);
	img.fill(Qt::transparent);
	return img;
}

QFont font(const QStringList &families, qreal px, int weight, bool italic, qreal spacing)
{
	QFont f;
	f.setFamilies(families);
	f.setPixelSize(std::max(1, (int)std::lround(px)));
	f.setWeight(QFont::Weight(weight));
	f.setItalic(italic);
	f.setHintingPreference(QFont::PreferNoHinting);
	f.setStyleStrategy(QFont::PreferAntialias);
	if (spacing)
		f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
	return f;
}

const QStringList BRUSH = {"Zhi Mang Xing", "Cormorant Garamond", "Georgia"};
const QStringList SERIF = {"Cormorant Garamond", "Georgia"};
const QStringList UI = {"Segoe UI", "Arial"};

QColor obs_color(uint32_t c, bool alpha)
{
	return QColor(c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, alpha ? (c >> 24) & 0xFF : 255);
}

void load_fonts()
{
	static bool done = false;
	if (done)
		return;
	done = true;
	char *dir = obs_module_file("fonts");
	if (!dir)
		return;
	QDir d(QString::fromUtf8(dir));
	bfree(dir);
	for (const QString &f : d.entryList({"*.ttf", "*.otf"}, QDir::Files))
		if (QFontDatabase::addApplicationFont(d.filePath(f)) < 0)
			st::warn("overlays: couldn't load the font %s", f.toUtf8().constData());
}

} // namespace kit
} // namespace ov
