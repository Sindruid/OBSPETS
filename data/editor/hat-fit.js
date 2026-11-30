// Hats: finding the head in a frame, and fitting a hat picture to it. Plain functions on pixels,
// so they run in the editor and in tests alike. A frame is { w, h, data } (RGBA, like ImageData),
// one cell of the character: its feet at the bottom, facing `right` or not.
'use strict';

const SOLID = 40;   // alpha that counts as drawn
const solidIn = (f, x, y) => f.data[(y * f.w + x) * 4 + 3] > SOLID;

function box(f) {
	let minX = f.w, minY = f.h, maxX = -1, maxY = -1;
	for (let y = 0; y < f.h; y++)
		for (let x = 0; x < f.w; x++)
			if (f.data[(y * f.w + x) * 4 + 3] > SOLID) {
				if (x < minX) minX = x;
				if (x > maxX) maxX = x;
				if (y < minY) minY = y;
				if (y > maxY) maxY = y;
			}
	return maxX < 0 ? null : { minX, minY, maxX, maxY };
}

// The head: the highest part of the front of the body. Ears and all, so a hat sits over both.
// -> { x, y, w, top, l, r }: x, y where the hat goes (the middle of the head, a little under its top,
// in cell pixels), w its width, top its highest row, l..r its columns. null: nothing drawn.
export function findHead(f, right = true) {
	const b = box(f);
	if (!b) return null;
	const W = b.maxX - b.minX + 1, H = b.maxY - b.minY + 1;
	const top = new Array(f.w).fill(Infinity);
	for (let x = b.minX; x <= b.maxX; x++)
		for (let y = b.minY; y <= b.maxY; y++)
			if (f.data[(y * f.w + x) * 4 + 3] > SOLID) {
				top[x] = y;
				break;
			}
	// the front of the body: a tail held up at the back is never the head
	const cut = Math.floor(W * 0.35);
	const x0 = right ? b.minX + cut : b.minX, x1 = right ? b.maxX : b.maxX - cut;
	let peak = Infinity, px = -1;
	for (let x = x0; x <= x1; x++)
		if (top[x] < peak || (right && top[x] === peak)) {   // (a tie goes to the front: the head leads)
			peak = top[x];
			px = x;
		}
	if (px < 0) return null;
	return measureHead(f, b, peak, px);
}

// the head whose top is `peak` in column px: see findHead
function measureHead(f, b, peak, px) {
	const H = b.maxY - b.minY + 1;
	// Going down from the peak (an ear tip, or the crown), the drawn run of each row near it. The skull
	// starts at the first row that fills out (ear tips don't; a back level with the head is too far
	// to count), and the hat sits on that row, its width the skull's.
	const R = Math.max(3, Math.round(H * 0.5), Math.round(f.h * 0.18));   // (lying down, the body is short: not the head)
	const lo = Math.max(b.minX, px - R), hi = Math.min(b.maxX, px + R);
	const runAt = (y) => {   // the run on row y closest to the peak's column
		let best = null;
		for (let x = lo; x <= hi; x++) {
			if (!solidIn(f, x, y)) continue;
			let e = x;
			while (e + 1 <= hi && solidIn(f, e + 1, y)) e++;
			const d = px < x ? x - px : px > e ? px - e : 0;
			if (!best || d < best.d) best = { l: x, r: e, d };
			x = e;
		}
		return best;
	};
	const rows = [];
	for (let y = peak; y <= Math.min(b.maxY, peak + Math.max(2, Math.round(H * 0.25))); y++) rows.push({ y, run: runAt(y) });
	const widest = Math.max(...rows.map((o) => (o.run ? o.run.r - o.run.l + 1 : 0)));
	const skull = rows.find((o) => o.run && o.run.r - o.run.l + 1 >= widest * 0.6) || rows[0];
	// a tiny one is an ear held up: the head is the next rows down, until the neck or back joins in
	let { l, r } = skull.run;
	for (let y = skull.y + 1, prev = r - l + 1; r - l + 1 < 4 && y <= Math.min(b.maxY, skull.y + 3); y++) {
		const run = runAt(y);
		if (!run || run.r - run.l + 1 > prev + 2) break;
		prev = run.r - run.l + 1;
		if (prev > r - l + 1) ({ l, r } = run);
	}
	const w = r - l + 1;
	// it sits a little down over the skull, but never over the eyes: the first row under the skull's
	// top with something in it that isn't fur (an eye, a brow)
	let sink = Math.max(1, Math.round(w * 0.25));
	const eye = eyeRow(f, l, r, skull.y, skull.y + sink);
	if (eye >= 0) sink = Math.min(sink, eye - skull.y);
	return { x: (l + r + 1) / 2, y: skull.y + sink, w, top: peak, l, r };
}

const pxOf = (f, x, y) => {
	const i = (y * f.w + x) * 4;
	return f.data[i + 3] > SOLID ? [f.data[i], f.data[i + 1], f.data[i + 2]] : null;
};
const lum = (c) => 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];

// the fur of a head: the commonest colour inside rows y0..y1, columns l..r (not the outline: drawn all
// round). null: nothing inside.
function furOf(f, l, r, y0, y1) {
	const count = new Map();
	for (let y = Math.max(1, y0); y <= Math.min(f.h - 2, y1); y++)
		for (let x = l + 1; x < r; x++) {
			const c = pxOf(f, x, y);
			if (!c || !pxOf(f, x - 1, y) || !pxOf(f, x + 1, y) || !pxOf(f, x, y - 1) || !pxOf(f, x, y + 1)) continue;
			const k = c.join(',');
			count.set(k, (count.get(k) || 0) + 1);
		}
	return count.size ? [...count.entries()].sort((a, b) => b[1] - a[1])[0][0].split(',').map(Number) : null;
}

// is (x, y) a feature on the face: a pixel in the head (not its outline) that stands out from the fur
function standsOut(f, x, y, fur) {
	const c = pxOf(f, x, y);
	if (!c || !pxOf(f, x - 1, y) || !pxOf(f, x + 1, y) || (y > 0 && !pxOf(f, x, y - 1))) return false;   // (an edge: the outline)
	const d = Math.abs(c[0] - fur[0]) + Math.abs(c[1] - fur[1]) + Math.abs(c[2] - fur[2]);
	return d > 150 || Math.abs(lum(c) - lum(fur)) > 70;
}

// The first row from y0 to y1 (inclusive) with a feature on the face between columns l..r. -1: none.
function eyeRow(f, l, r, y0, y1) {
	const fur = furOf(f, l, r, y0, y1 + 2);
	if (!fur) return -1;
	for (let y = y0; y <= Math.min(f.h - 1, y1); y++)
		for (let x = l + 1; x < r; x++) if (standsOut(f, x, y, fur)) return y;
	return -1;
}

// how far (dx, dy) the head in `ref` moved to be in `f`: the head's pixels compared, the closest
// match within `reach` of `near`. -> { dx, dy, err } (err: 0 the same .. 1 nothing alike)
export function trackHead(ref, head, f, near = { dx: 0, dy: 0 }, reach = 6) {
	const x0 = Math.max(0, head.l - 1), x1 = Math.min(ref.w - 1, head.r + 1);
	const y0 = Math.max(0, head.top - 1), y1 = Math.min(ref.h - 1, head.top + head.w + 1);
	let best = { dx: 0, dy: 0, err: Infinity };
	for (let dy = near.dy - reach; dy <= near.dy + reach; dy++)
		for (let dx = near.dx - reach; dx <= near.dx + reach; dx++) {
			let sum = 0, n = 0;
			for (let y = y0; y <= y1; y++)
				for (let x = x0; x <= x1; x++) {
					const a = (y * ref.w + x) * 4, tx = x + dx, ty = y + dy;
					const ra = ref.data[a + 3] / 255;
					const inside = tx >= 0 && ty >= 0 && tx < f.w && ty < f.h;
					const b = (ty * f.w + tx) * 4, fa = inside ? f.data[b + 3] / 255 : 0;
					if (ra < 0.15 && fa < 0.15) continue;
					n++;
					let d = Math.abs(ra - fa);
					if (inside)
						for (let c = 0; c < 3; c++) d += Math.abs(ref.data[a + c] * ra - f.data[b + c] * fa) / 255 / 3;
					sum += d / 2;
				}
			// a small nudge for moving further, so equal matches stay put
			const err = (n ? sum / n : 1) + (Math.abs(dx - near.dx) + Math.abs(dy - near.dy)) * 0.002;
			if (err < best.err) best = { dx, dy, err };
		}
	return best;
}

// Where the head is in each frame of one animation: { x, y, w } per frame (null: none found).
// `refs`: heads already found elsewhere ({ f, head }, the idle's first frame first), tried before
// guessing again, so the hat sits the same way across animations and doesn't wobble along a cycle.
export function headsOf(frames, right, refs = []) {
	const MATCH = 0.15;
	const out = [];
	let own = null;   // this animation's first head
	for (const f of frames) {
		const guess = findHead(f, right);
		let pick = null, err = Infinity;
		for (const ref of own ? [...refs, own] : refs) {
			const reach = Math.max(4, Math.round(f.h * 0.25));
			const near = guess ? { dx: Math.round(guess.x - ref.head.x), dy: Math.round(guess.top - ref.head.top) } : { dx: 0, dy: 0 };
			// near the guess, and anywhere around where the head was (the guess can be a back held higher)
			let m = trackHead(ref.f, ref.head, f, { dx: 0, dy: 0 }, reach);
			if (guess) {
				const m2 = trackHead(ref.f, ref.head, f, near, Math.max(2, Math.round(reach / 2)));
				if (m2.err < m.err) m = m2;
			}
			if (m.err < MATCH && m.err < err) {
				err = m.err;
				pick = { x: ref.head.x + m.dx, y: ref.head.y + m.dy, w: ref.head.w, top: ref.head.top + m.dy, l: ref.head.l + m.dx, r: ref.head.r + m.dx };
			}
		}
		const head = pick ? refine(f, pick) : guess;
		if (head && !own) own = { f, head };
		out.push(head ? seat(f, { ...head, y: settle(f, head) }, right) : null);
	}
	return out;
}

// A head found by matching another frame's: measured again where it was found (the skull, its middle,
// the eyes), as the match is only as good as the frames are alike. Kept as matched when that finds
// something else.
function refine(f, m) {
	const b = box(f);
	if (!b) return m;
	let peak = Infinity, px = -1;
	for (let x = Math.max(0, Math.round(m.l)); x <= Math.min(f.w - 1, Math.round(m.r)); x++)
		for (let y = Math.max(0, m.top - 2); y < f.h; y++)
			if (solidIn(f, x, y)) {
				if (y < peak || (y === peak && Math.abs(x + 0.5 - m.x) < Math.abs(px + 0.5 - m.x))) {
					peak = y;
					px = x;
				}
				break;
			}
	if (px < 0) return m;
	const h = measureHead(f, b, peak, px);
	const near = Math.abs(h.w - m.w) <= Math.max(2, m.w * 0.4) && Math.abs(h.x - m.x) <= 2 && Math.abs(h.y - m.y) <= 2;
	return near ? { ...h, w: m.w } : m;
}

// a hat in the air comes down onto what's under its middle (a head lying down sits lower than the one
// it was matched with)
function settle(f, head) {
	const x0 = Math.max(0, Math.round(head.x - head.w / 2)), x1 = Math.min(f.w - 1, Math.round(head.x + head.w / 2) - 1);
	let top = Infinity;
	for (let x = x0; x <= x1; x++)
		for (let y = 0; y < f.h; y++)
			if (f.data[(y * f.w + x) * 4 + 3] > SOLID) {
				top = Math.min(top, y);
				break;
			}
	return top === Infinity || head.y > top ? head.y : top + 1;
}

// Where the brim's bottom goes on a head found in f, from the skull's top row and the eyes under it:
// - facing out (two eyes, or both shut in a line): down to the eyes, in the middle of the skull's top
// - side on (one eye): a row above the eye, the forehead showing, in the middle of the row it sits on
//   (side on, the ears lean, so the top of the head isn't its middle)
// Always on the skull (a row under its top at least) and never deeper than about a third of the head.
// -> { x, y, w } (the head as it was when no skull is found near it)
function seat(f, head, right) {
	const w = head.w, near = (l, r) => (head.x < l ? l - head.x : head.x > r + 1 ? head.x - r - 1 : 0);
	const runAt = (y) => {   // the run on row y closest to the head's middle, within a head's width of it
		let best = null;
		for (let x = Math.max(0, Math.floor(head.x - w)); x <= Math.min(f.w - 1, Math.ceil(head.x + w)); x++) {
			if (!solidIn(f, x, y)) continue;
			let e = x;
			while (e + 1 < f.w && solidIn(f, e + 1, y)) e++;
			const d = near(x, e);
			if (d <= w / 2 && (!best || d < best.d)) best = { l: x, r: e, d };
			x = e;
		}
		// joined to the back or a paw: the head is the part at the face's side
		if (best && best.r - best.l + 1 > w + 1) {
			if (right) best.l = best.r - w + 1;
			else best.r = best.l + w - 1;
		}
		return best;
	};
	const fill = Math.max(3, w * 0.6);
	let s = -1, run = null;
	for (let y = Math.max(0, Math.floor(head.y) - w - 1); y <= Math.min(f.h - 1, Math.floor(head.y) + 1); y++) {
		const r = runAt(y);
		if (r && r.r - r.l + 1 >= fill) {
			s = y;
			run = r;
			break;
		}
	}
	if (s < 0) return { x: head.x, y: head.y, w };
	const deep = s + Math.max(1, Math.round(w * 0.3));
	const eye = eyeRow(f, run.l, run.r, s + 1, deep + 1);
	const front = eye >= 0 && features(f, run.l, run.r, eye, s + 1, deep + 3) !== 1;
	const y = Math.min(deep, Math.max(s + 1, eye < 0 ? s + 1 : front ? eye : eye - 1));
	const at = front ? run : runAt(y) || run;
	return { x: (at.l + at.r + 1) / 2, y, w };
}

// how many things stand out on row y between columns l..r (fur from rows y0..y1): one alone is one
// eye, side on. A wide one (eyes shut in a line) counts as two.
function features(f, l, r, y, y0, y1) {
	const fur = furOf(f, l, r, y0, y1);
	if (!fur) return 0;
	let n = 0, wide = false, run = 0;
	for (let x = l + 1; x <= r; x++) {
		if (x < r && standsOut(f, x, y, fur)) run++;
		else if (run) {
			n++;
			if (run > 1) wide = true;
			run = 0;
		}
	}
	return wide ? Math.max(2, n) : n;
}

// A hat picture: where it sits on a head (the middle of its brim's bottom edge) and how wide the
// brim is, in its own pixels. -> { ax, ay, brim } (null: nothing drawn)
export function hatInfo(f) {
	const b = box(f);
	if (!b) return null;
	const H = b.maxY - b.minY + 1;
	const rows = Math.max(1, Math.round(H * 0.25));
	let l = Infinity, r = -1;
	for (let y = b.maxY - rows + 1; y <= b.maxY; y++)
		for (let x = b.minX; x <= b.maxX; x++)
			if (f.data[(y * f.w + x) * 4 + 3] > SOLID) {
				l = Math.min(l, x);
				r = Math.max(r, x);
			}
	// the bottom edge in the brim's middle fifth: a brim curving down round the head has its ends lower,
	// over the sides of the head, and only the middle sits on top of it
	const ax = (l + r + 1) / 2, half = Math.max(1, Math.round((r - l + 1) / 10));
	const lows = [];
	for (let x = Math.round(ax) - half; x < Math.round(ax) + half; x++) {
		let y = b.maxY;
		while (y >= b.minY && !(f.data[(y * f.w + x) * 4 + 3] > SOLID)) y--;
		if (y >= b.minY) lows.push(y + 1);
	}
	lows.sort((p, q) => p - q);
	return { ax, ay: lows.length ? lows[lows.length >> 1] : b.maxY + 1, brim: r - l + 1 };
}

// How much wider than the head a hat's brim is, worn.
export const BRIM_OVER = 1.2;
// The size a hat fits at (one hat pixel, in pet pixels): its brim a little wider than the head.
export const fitSize = (headW, brim) => (headW && brim ? (headW * BRIM_OVER) / brim : 1);
// A size as worn. A hat drawn about as coarse as the pet (pixel art) goes in whole steps, so its pixels
// are the pet's own, or 2 x 2 of them...; a finer one is scaled smoothly to any size.
export const snapSize = (v) => (v >= 0.7 ? Math.max(1, Math.round(v)) : Math.max(0.01, Math.round(v * 10000) / 10000));
export const autoSize = (headW, brim) => snapSize(fitSize(headW, brim));
// is it drawn as pixel art (hard pixels) or smooth?
export const hatPixelArt = (size) => size >= 1;

// how many screen pixels a hat pixel takes at `z` screen pixels per sprite pixel: whole pixels for
// pixel art (hat_px in the plugin's pack.hpp)
export const hatPx = (z, size) => (hatPixelArt(size) ? Math.max(1, Math.round(z * size)) : z * size);
