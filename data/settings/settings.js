// OBSPETS Settings page. Served by the plugin on 127.0.0.1 (src/settings.cpp & chat-server.cpp);
// every API request carries the per-run key from this page's URL (?k=...).
'use strict';

const KEY = new URLSearchParams(location.search).get('k') || '';
// ?s=automod (sindruid.com's "Auto mod settings" button): open a pet on that page
const OPEN_SECTION = new URLSearchParams(location.search).get('s') || '';
const NO_SOURCE = '(none)';
const MAX_PETS = 6;

const REACTS = [
	{ id: 'follow', label: 'Follows', group: 'Alerts' },
	{ id: 'sub', label: 'Subs', group: 'Alerts' },
	{ id: 'gift', label: 'Gifted subs', group: 'Alerts' },
	{ id: 'bits', label: 'Bits, Kicks & Super Chats', group: 'Alerts' },
	{ id: 'raid', label: 'Raids', group: 'Alerts' },
	{ id: 'pet', label: 'Channel points: pets', group: 'Alerts' },
	{ id: 'toy', label: 'Channel points: ball', group: 'Alerts' },
	{ id: 'spin', label: 'Channel points: OIIA spin', group: 'Alerts' },
	{ id: 'happy', label: 'Happy hop', group: 'Chat' },
	{ id: 'love', label: 'Hearts', group: 'Chat' },
	{ id: 'greet', label: 'Says hi', group: 'Chat' },
	{ id: 'curious', label: 'Curious', group: 'Chat' },
	{ id: 'show_off', label: 'Shows off', group: 'Chat' },
	{ id: 'play', label: 'Plays', group: 'Chat' },
	{ id: 'zoomies', label: 'Zoomies', group: 'Chat' },
	{ id: 'vibe', label: 'Bobs to music', group: 'Chat' },
	{ id: 'beg', label: 'Begs', group: 'Chat' },
	{ id: 'sleepy', label: 'Naps', group: 'Chat' },
	{ id: 'hop_on', label: 'Hops onto chat', group: 'Chat' },
	{ id: 'hop_off', label: 'Hops off chat', group: 'Chat' },
	{ id: 'swat_chat', label: 'Swats at chat', group: 'Chat' },
	{ id: 'judge', label: 'Unimpressed', group: 'Chat' },
	{ id: 'sulk', label: 'Sulks', group: 'Chat' },
	{ id: 'startled', label: 'Startled', group: 'Chat' },
	{ id: 'scared', label: 'Scared', group: 'Chat' },
	{ id: 'angry', label: 'Angry', group: 'Chat' },
	{ id: 'yank', label: 'Rips a message out', group: 'Chat' },
];

const QUICK_TESTS = [
	['follow', 'Follow'],
	['sub', 'Sub'],
	['gift:5', '5 Gifts'],
	['bits:100', '100 Bits'],
	['raid:small', 'Raid'],
	['pet', 'Pet'],
	['toy', 'Ball'],
	['spin', 'OIIA spin'],
	['mood:yank', 'Yank chat'],
	['mood:automod', 'Auto mod'],
];

const MORE_TESTS = [
	['Big alerts', [
		['gift:20', '20 Gifts'],
		['bits:1000', '1,000 Bits'],
		['raid:big', 'Big raid'],
		['raid:huge', 'Huge raid'],
	]],
	['Chat moods', [
		['mood:happy', 'Happy hop'],
		['mood:love', 'Hearts'],
		['mood:greet', 'Says hi'],
		['mood:curious', 'Curious'],
		['mood:show_off', 'Shows off'],
		['mood:play', 'Plays'],
		['mood:zoomies', 'Zoomies'],
		['mood:vibe', 'Bobs to music'],
		['mood:beg', 'Begs'],
		['mood:sleepy', 'Naps'],
		['mood:hop_on', 'Hops on chat'],
		['mood:hop_off', 'Hops off chat'],
		['mood:swat_chat', 'Swats chat'],
		['mood:judge', 'Unimpressed'],
		['mood:sulk', 'Sulks'],
		['mood:startled', 'Startled'],
		['mood:scared', 'Scared'],
		['mood:angry', 'Angry'],
	]],
];

const PET_SECTIONS = [
	{ id: 'pets', label: 'Pets' },
	{ id: 'move', label: 'Movement' },
	{ id: 'scene', label: 'Chat & Scene' },
	{ id: 'reactions', label: 'Reactions & AI' },
	{ id: 'raids', label: 'Raids' },
	{ id: 'automod', label: 'Auto mod' },
	{ id: 'try', label: 'Test Chat' },
	{ id: 'habits', label: 'Sound & Habits' },
	{ id: 'label', label: 'Name Label' },
	{ id: 'custom', label: 'Character Folders' },
	{ id: 'account', label: 'Account' },
];

const CHAT_SECTIONS = [
	{ id: 'channels', label: 'Channels & Layout' },
	{ id: 'text', label: 'Text & Names' },
	{ id: 'background', label: 'Background' },
	{ id: 'emotes', label: 'Emotes, Highlights & Activity' },
	{ id: 'hold', label: 'Auto mod' },
	{ id: 'filters', label: 'Filters' },
	{ id: 'account', label: 'Account' },
];


const CHAT_SAMPLES = [
	{
		user: 'inkwell', color: '#4ea1ff', pronouns: 'he/him',
		badges: [{ t: 'M', bg: '#00ad03' }],
		role: true,
		parts: [{ t: 'text', v: 'welcome in everyone! grab a cozy seat ' }, { t: 'emote', v: 'HI' }],
	},
	{
		user: 'milo_draws', color: '#ff8a4c', pronouns: 'they/them',
		first: true,
		parts: [{ t: 'text', v: 'first time catching you live, love the little pet!!' }],
	},
	{
		user: 'nova_k', color: '#c87cff', pronouns: 'she/her',
		badges: [{ t: 'S', bg: '#9146ff' }],
		reply: 'Replying to @milo_draws: first time catching you live...',
		mention: true,
		parts: [{ t: 'text', v: '@channel look how clean this chat looks ' }, { t: 'emote', v: 'GG' }],
	},
	{
		user: 'pixel_fox', color: '#37d67a',
		highlight: true,
		parts: [{ t: 'text', v: 'hydrated and ready for the boss fight' }],
	},
	{
		user: 'tea_time', color: '#e6c24a',
		big: true,
		parts: [{ t: 'emote', v: 'VIBE' }],
	},
];

// ------------------------------------------------------------------ DOM & helpers

const $ = (s, el = document) => el.querySelector(s);

function h(tag, props, ...kids) {
	const el = document.createElement(tag);
	for (const [k, v] of Object.entries(props || {})) {
		if (v == null || v === false) continue;
		if (k === 'class') el.className = v;
		else if (k === 'text') el.textContent = v;
		else if (k === 'html') el.innerHTML = v;
		else if (k === 'style' && typeof v === 'object') Object.assign(el.style, v);
		else if (k.startsWith('on')) el.addEventListener(k.slice(2), v);
		else if (k in el && typeof v !== 'string') el[k] = v;
		else el.setAttribute(k, v === true ? '' : v);
	}
	for (const c of kids.flat()) {
		if (c != null && c !== false) el.append(c instanceof Node ? c : document.createTextNode(String(c)));
	}
	return el;
}

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

// "45", "45 s", "2 min", "1 min 30 s", "1:30", "never" -> seconds (NaN if it doesn't read as a time).
function parseSeconds(t) {
	t = t.toLowerCase().trim();
	if (t === 'never' || t === 'off') return 0;
	let m = t.match(/^(\d+):(\d{1,2})$/);
	if (m) return Number(m[1]) * 60 + Number(m[2]);
	m = t.match(/^(?:(\d+(?:\.\d+)?)\s*m(?:in(?:utes?|s)?)?)?\s*(?:(\d+(?:\.\d+)?)\s*(?:s(?:ec(?:onds?|s)?)?)?)?$/);
	if (!m || (m[1] == null && m[2] == null)) return NaN;
	return Number(m[1] || 0) * 60 + Number(m[2] || 0);
}
const slotKey = (base, slot) => (slot ? `${base}${slot + 1}` : base);
const doKey = (id, slot) => slotKey(`do_${id}`, slot);

function setRangePct(input) {
	const min = Number(input.min || 0), max = Number(input.max || 100), val = Number(input.value || 0);
	const pct = max > min ? clamp(((val - min) / (max - min)) * 100, 0, 100) : 0;
	input.style.setProperty('--pct', pct.toFixed(1) + '%');
}

// OBS color format is 32-bit 0xAABBGGRR
function obsColorToParts(v) {
	const u = (Number(v) >>> 0);
	return {
		r: u & 0xff,
		g: (u >>> 8) & 0xff,
		b: (u >>> 16) & 0xff,
		a: (u >>> 24) & 0xff,
	};
}

function partsToHex(r, g, b) {
	return '#' + [r, g, b].map((x) => clamp(Math.round(x), 0, 255).toString(16).padStart(2, '0')).join('');
}

function obsColorToHex(v) {
	const { r, g, b } = obsColorToParts(v);
	return partsToHex(r, g, b);
}

function hexAlphaToObs(hex, alphaByte = 255) {
	const m = /^#?([0-9a-f]{6})$/i.exec((hex || '').trim());
	if (!m) return null;
	const n = parseInt(m[1], 16);
	const r = (n >>> 16) & 0xff, g = (n >>> 8) & 0xff, b = n & 0xff;
	const a = clamp(Math.round(alphaByte), 0, 255);
	return (((a << 24) | (b << 16) | (g << 8) | r) >>> 0);
}

let toastTimer = null;
function toast(msg, kind = '') {
	const el = $('#toast');
	el.textContent = msg;
	el.className = 'toast' + (kind ? ' ' + kind : '');
	el.hidden = false;
	clearTimeout(toastTimer);
	toastTimer = setTimeout(() => { el.hidden = true; }, kind === 'err' ? 6000 : 3000);
}

function setSaved(text, cls = '') {
	const el = $('#saved');
	el.textContent = text;
	el.className = 'saved' + (cls ? ' ' + cls : '');
}

// ------------------------------------------------------------------ API

async function api(what, params = {}, init = {}) {
	const q = new URLSearchParams({ ...params, k: KEY });
	let r;
	try {
		r = await fetch(`/settings/api/${what}?${q}`, init);
	} catch (err) {
		obsGone('closing');   // (nothing answers on that address)
		throw err;
	}
	if (!r.ok) {
		let why = r.statusText;
		try { why = (await r.json()).error || why; } catch { /* not json */ }
		const err = Object.assign(new Error(why), { status: r.status });
		if (r.status === 503 || r.status === 403) obsGone(r.status === 403 ? 'key' : why);
		throw err;
	}
	return r.json();
}

// ------------------------------------------------------------------ OBS closed (or starting)

// Every few seconds: is OBS still there? While it isn't (closed, starting, switching scene
// collections: /settings/api/ answers 503), the page says so instead of what it last saw, and
// reloads once OBS is back on the same address (it keeps its port and key).
const OBS_GONE = {
	closing: ['OBS is closed', 'Open OBS again and this page comes back by itself.'],
	starting: ['OBS is starting…', 'This page comes back once it has loaded your scenes.'],
	switching: ['OBS is loading a scene collection…', 'This page comes back once it has loaded.'],
	key: ['Open Settings again from OBS', 'This page belongs to an OBS that has closed. In OBS: Tools → OBSPETS: Settings.'],
};
let obsGoneWhy = '';

function obsGone(why) {
	why = OBS_GONE[why] ? why : 'closing';
	if (obsGoneWhy === why) return;
	obsGoneWhy = why;
	document.body.classList.add('obs-gone');
	let box = $('#obsGone');
	if (!box) {
		box = h('div', { id: 'obsGone', class: 'empty-page' });
		$('#emptyState').after(box);
	}
	const [title, text] = OBS_GONE[why];
	box.replaceChildren(h('div', { class: 'empty-box' }, h('h2', { text: title }), h('p', { text })));
}

async function obsPing() {
	try {
		const r = await fetch(`/settings/api/ping?${new URLSearchParams({ k: KEY })}`, { cache: 'no-store' });
		if (r.ok) {
			if (obsGoneWhy && obsGoneWhy !== 'key') location.reload();   // (back: load what this OBS has)
			return;
		}
		let why = '';
		try { why = (await r.json()).error || ''; } catch { /* not json */ }
		obsGone(r.status === 403 ? 'key' : why);
	} catch {
		obsGone('closing');   // (nothing answers on that address)
	}
}

function watchObs() {
	setTimeout(async () => {
		if (!document.hidden || obsGoneWhy) await obsPing();
		if (obsGoneWhy !== 'key') watchObs();
	}, obsGoneWhy ? 1500 : 4000);
}

async function doAction(payload) {
	return api('action', {}, {
		method: 'POST',
		headers: { 'Content-Type': 'application/json' },
		body: JSON.stringify(payload),
	});
}

// ------------------------------------------------------------------ sprite & look rendering

const HEX6 = /^#[0-9a-f]{6}$/i;
const packCache = new Map(); // id -> { loading, promise, info, canvas }

function applyLookToCanvas(img, info) {
	const c = document.createElement('canvas');
	c.width = img.naturalWidth || img.width || 1;
	c.height = img.naturalHeight || img.height || 1;
	const ctx = c.getContext('2d', { willReadFrequently: true });
	ctx.imageSmoothingEnabled = false;
	ctx.drawImage(img, 0, 0);

	const hue = clamp(Math.round(Number(info.hue) || 0), -180, 180);
	const sat = Number.isFinite(+info.saturation) ? clamp(+info.saturation, 0, 2) : 1;
	const con = Number.isFinite(+info.contrast) ? clamp(+info.contrast, 0, 2) : 1;
	const lig = Number.isFinite(+info.lightness) ? clamp(+info.lightness, -1, 1) : 0;
	const tintHex = HEX6.test(info.tint || '') ? info.tint.toLowerCase() : '#ffffff';
	const tintAmt = Number.isFinite(+info.tint_amount) ? clamp(+info.tint_amount, 0, 1) : 0;
	const swap = new Map();
	for (const [a, b] of Object.entries(info.recolor || {})) {
		if (HEX6.test(a) && HEX6.test(b) && a.toLowerCase() !== b.toLowerCase()) {
			swap.set(parseInt(a.slice(1), 16), parseInt(b.slice(1), 16));
		}
	}
	if (!hue && sat === 1 && con === 1 && !lig && tintAmt <= 0 && !swap.size) return c;

	const idata = ctx.getImageData(0, 0, c.width, c.height);
	const d = idata.data;
	const rad = (hue * Math.PI) / 180, ca = Math.cos(rad), sb = Math.sin(rad);
	const m = [
		[0.213 + 0.787 * ca - 0.213 * sb, 0.715 - 0.715 * ca - 0.715 * sb, 0.072 - 0.072 * ca + 0.928 * sb],
		[0.213 - 0.213 * ca + 0.143 * sb, 0.715 + 0.285 * ca + 0.140 * sb, 0.072 - 0.072 * ca - 0.283 * sb],
		[0.213 - 0.213 * ca - 0.787 * sb, 0.715 - 0.715 * ca + 0.715 * sb, 0.072 + 0.928 * ca + 0.072 * sb],
	];
	const tint = [1, 3, 5].map((i) => parseInt(tintHex.slice(i, i + 2), 16) / 255);
	const col = [0, 0, 0], out = [0, 0, 0];
	for (let i = 0; i < d.length; i += 4) {
		if (!d[i + 3]) continue;
		let key = (d[i] << 16) | (d[i + 1] << 8) | d[i + 2];
		if (swap.size && swap.has(key)) key = swap.get(key);
		col[0] = (key >> 16) / 255;
		col[1] = ((key >> 8) & 255) / 255;
		col[2] = (key & 255) / 255;
		if (hue) {
			for (let k = 0; k < 3; k++) out[k] = m[k][0] * col[0] + m[k][1] * col[1] + m[k][2] * col[2];
			col[0] = out[0]; col[1] = out[1]; col[2] = out[2];
		}
		if (sat !== 1) {
			const y = 0.213 * col[0] + 0.715 * col[1] + 0.072 * col[2];
			for (let k = 0; k < 3; k++) col[k] = y + (col[k] - y) * sat;
		}
		for (let k = 0; k < 3; k++) {
			let v = clamp(col[k], 0, 1);
			v = clamp((v - 0.5) * con + 0.5, 0, 1);
			v = lig >= 0 ? v + (1 - v) * lig : v * (1 + lig);
			v = v * (1 - tintAmt) + v * tint[k] * tintAmt;
			col[k] = v;
		}
		d[i] = clamp(Math.round(col[0] * 255), 0, 255);
		d[i + 1] = clamp(Math.round(col[1] * 255), 0, 255);
		d[i + 2] = clamp(Math.round(col[2] * 255), 0, 255);
	}
	ctx.putImageData(idata, 0, 0);
	return c;
}

function loadPackAsset(id) {
	if (!id) return null;
	const existing = packCache.get(id);
	if (existing) return existing;
	const entry = { ready: false, failed: false, info: null, canvas: null };
	packCache.set(id, entry);
	const q = new URLSearchParams({ id, k: KEY, v: S.packGen || 0 });   // (v: new after a character was edited)
	fetch(`/editor/api/pack?${q}`)
		.then((r) => (r.ok ? r.json() : Promise.reject(new Error('pack'))))
		.then((info) => {
			if (info.error || !info.anims?.idle) throw new Error(info.error || 'bad pack');
			entry.info = info;
			if (info.hat?.at?.length) {   // its hat, drawn when it comes (the pet shows without it till then)
				const hat = new Image();
				hat.onload = () => (entry.hat = hat);
				hat.src = `/editor/api/hat-of?${q}`;
			}
			return new Promise((resolve, reject) => {
				const img = new Image();
				img.onload = () => resolve(img);
				img.onerror = reject;
				img.src = `/editor/api/sheet?${q}`;
			});
		})
		.then((img) => {
			entry.canvas = applyLookToCanvas(img, entry.info);
			entry.ready = true;
		})
		.catch(() => {
			entry.failed = true;
		});
	return entry;
}

function drawPackSprite(ctx, id, cx, bottomY, maxW, maxH, t, animName = 'idle', withHat = true) {
	const entry = loadPackAsset(id);
	if (!entry || !entry.ready || !entry.info || !entry.canvas) return false;
	const info = entry.info;
	const anim = info.anims[animName] || info.anims.idle;
	if (!anim || !anim.cells?.length) return false;
	const fps = Math.max(1, Number(anim.fps) || 6);
	const fi = Math.floor(t * fps) % anim.cells.length;
	const [col, row] = anim.cells[fi];
	const [cw, ch] = info.cell || [32, 32];
	const scale = Math.max(1, Math.min(Math.floor(maxW / cw), Math.floor(maxH / ch)));
	const dw = cw * scale, dh = ch * scale;
	const feet = Number(info.feet) || 0;
	const dx = Math.round(cx - dw / 2);
	const dy = Math.round(bottomY - dh + feet * scale);
	ctx.save();
	ctx.imageSmoothingEnabled = false;
	if (info.faces === 'left') {
		ctx.translate(cx, 0);
		ctx.scale(-1, 1);
		ctx.drawImage(entry.canvas, col * cw, row * ch, cw, ch, -dw / 2, dy, dw, dh);
	} else {
		ctx.drawImage(entry.canvas, col * cw, row * ch, cw, ch, dx, dy, dw, dh);
	}
	ctx.restore();
	const at = withHat && entry.hat && info.hat.at.find((a) => a[0] === col && a[1] === row);
	if (at) {   // like the plugin's draw_hat (pet-render.cpp): pixel art at 1 or more, smooth below
		const H = info.hat, size = +H.size || 1, hp = size >= 1 ? Math.max(1, Math.round(scale * size)) : scale * size;
		const [ax, ay] = H.anchor || [entry.hat.width / 2, entry.hat.height];
		const left = info.faces === 'left';
		ctx.save();
		ctx.imageSmoothingEnabled = size < 1;
		ctx.imageSmoothingQuality = 'high';
		ctx.translate(left ? dx + (cw - at[2]) * scale : dx + at[2] * scale, dy + at[3] * scale);
		if (left) ctx.scale(-1, 1);
		if (at[4]) ctx.rotate((at[4] * Math.PI) / 180);
		ctx.drawImage(entry.hat, -ax * hp, -ay * hp, entry.hat.width * hp, entry.hat.height * hp);
		ctx.restore();
	}
	return true;
}

// Pet `slot`'s character and name, from the settings (with edits not saved yet). Not from the
// plugin's meta: that lags a moment behind a change, which left the stage, its name and its Edit
// link on the old character.
function slotPackId(src, slot) {
	const cfg = src.settings;
	if (slot === 0 && (cfg.pack_dir || '').trim() && src.meta?.pack_id) return src.meta.pack_id;   // (a folder of its own)
	const packs = S.data?.packs || [];
	const id = cfg[slotKey('pack', slot)];
	if (id && packs.some((p) => p.id === id)) return id;
	return (packs.find((p) => p.id === 'cat-ginger') || packs[0])?.id || '';   // (the plugin's default)
}
// {reaction: "Angry"}: the reactions this pet's character can't do, and the animation each needs
function slotCant(src, slot) {
	const cfg = src.settings;
	if (slot === 0 && (cfg.pack_dir || '').trim()) return src.meta?.pack_cant || {};
	return S.data?.packs?.find((p) => p.id === slotPackId(src, slot))?.cant || {};
}
// a reaction no pet on this source can do (its tests would do nothing)
function noPetCan(src, kind) {
	const n = clamp(Number(src.settings.pets) || 1, 1, MAX_PETS);
	for (let i = 0; i < n; i++) if (!slotCant(src, i)[kind]) return false;
	return true;
}
const needsText = (need) => `Needs ${/^[AEIOU]/.test(need) ? 'an' : 'a'} ${need} animation`;
function slotPackName(src, slot) {
	const id = slotPackId(src, slot);
	return S.data?.packs?.find((p) => p.id === id)?.name || src.meta?.pack_name || id || 'Pet';
}
function slotPetName(src, slot) {
	return (src.settings[slotKey('name', slot)] || '').trim() || slotPackName(src, slot);
}
// the Characters view (the character editor, /editor/editor.js) on character `packId`, optionally on
// one of its tabs (anims, sounds, details, colors, hat, or spin: the spin reward's frame): a link within this page
const editorUrl = (packId, tab = '') => (packId ? `#character:${encodeURIComponent(packId)}${tab ? '/' + tab : ''}` : '#characters');

// ------------------------------------------------------------------ state

const S = {
	view: 'sources',     // 'sources' (this file) or 'characters' (the character editor, /editor/editor.js)
	data: null,
	fonts: [],
	selectedName: null,
	section: null,
	openReacts: new Set(),
	moveSlot: 0,          // the pet the Movement section shows
	testMoreOpen: false,
	tryLog: new Map(),   // pet source name -> chat tester results, newest first
	tryDraft: new Map(), // pet source name -> { user, text } not sent yet
	tryBusy: false,
	stageAnimIdx: 0,
	chatBg: 'stream',
	pendingPatches: new Map(), // sourceName -> { patch, timer }
	savingCount: 0,
	pollTimer: null,
	savedTimer: null,
	// live canvases for rAF loop
	stageCanvas: null,
	thumbCanvases: [], // [{ canvas, packId }]
	galleryCanvases: [], // [{ canvas, packId }]
	flyCanvases: [], // [{ canvas, src, slot }]: the Movement section's flying preview
};

const STAGE_ANIMS = ['idle', 'walk', 'look', 'run', 'clean', 'sleep', 'paw'];

function currentSource() {
	if (!S.data?.sources?.length) return null;
	return S.data.sources.find((s) => s.name === S.selectedName) || S.data.sources[0];
}

function defaultSectionFor(src) {
	return src?.kind === 'chat' ? 'channels' : 'pets';
}

function validSectionsFor(src) {
	return src?.kind === 'chat' ? CHAT_SECTIONS : PET_SECTIONS;
}

function parseHash() {
	const raw = location.hash.slice(1);
	if (!raw) return null;
	const colon = raw.indexOf(':');
	if (colon > 0) {
		return { kind: raw.slice(0, colon), name: decodeURIComponent(raw.slice(colon + 1)) };
	}
	return { kind: '', name: decodeURIComponent(raw) };
}

function updateHash(src) {
	if (!src || S.view !== 'sources') return;
	const want = `#${src.kind}:${encodeURIComponent(src.name)}`;
	if (location.hash !== want) history.replaceState(null, '', want);
}

// ------------------------------------------------------------------ the two views

// The page has two views: Sources (each OBSPETS and Sintools Chat source's settings, this file) and
// Characters (the character editor, /editor/editor.js, a module that sets window.OBSPET_EDITOR).
// The hash says which: #pet:<name> / #chat:<name> for Sources, #characters or #character:<id>
// (#character:<id>/<tab> on one of its tabs) for Characters. Switching sets the hash, so the browser's Back button goes back to the other view.
const editorReady = new Promise((res) => {
	if (window.OBSPET_EDITOR) res();
	else window.addEventListener('obspet-editor-ready', res, { once: true });
});

function hashView() {
	const t = parseHash();
	if (t?.kind === 'character') {
		const [id, tab = ''] = t.name.split('/');
		return { view: 'characters', id, tab };
	}
	if (t && !t.kind && t.name === 'characters') return { view: 'characters', id: '' };
	return { view: 'sources', target: t };
}

function sourcesHash() {
	const src = currentSource();
	return src ? `#${src.kind}:${encodeURIComponent(src.name)}` : '#sources';
}

// the view switch in the header
function goView(view) {
	if (view === S.view) return;
	location.hash = view === 'characters' ? '#characters' : sourcesHash();   // (Characters opens on the character it showed last)
}

// a new character: Characters opens and asks for its name
async function newCharacter() {
	if (S.view !== 'characters') location.hash = '#characters';
	await editorReady;
	await showView('characters');
	window.OBSPET_EDITOR.new();
}

function route() {
	const want = hashView();
	if (want.view === 'characters') return showView('characters', want.id, want.tab);
	showView('sources');
	const t = want.target;
	const hit = t && S.data?.sources.find((s) => s.name === t.name && (!t.kind || s.kind === t.kind));
	if (hit) selectSource(hit.name);
}

let viewBusy = Promise.resolve();
function showView(view, packId = '', tab = '') {
	// (one switch at a time: leaving Characters saves first)
	return (viewBusy = viewBusy.then(() => applyView(view, packId, tab)).catch(() => {}));
}

async function applyView(view, packId, tab) {
	const chars = view === 'characters';
	const was = S.view;
	S.view = view;
	for (const b of document.querySelectorAll('#viewSwitch button')) b.classList.toggle('on', b.dataset.view === view);
	for (const sel of ['#sourceBar', '#saved', '#banners']) $(sel).hidden = chars;
	for (const sel of ['#editorView', '#edPicker', '#edActions', '#edSaved']) $(sel).hidden = !chars;
	document.title = chars ? 'Characters · OBSPETS' : 'OBSPETS Settings';
	if (chars) {
		$('#app').hidden = true;
		$('#emptyState').hidden = true;
		if (was !== view) window.scrollTo(0, 0);
		await editorReady;
		await window.OBSPET_EDITOR.show(packId, tab);
		return;
	}
	if (was === view) return;
	window.scrollTo(0, 0);
	if (S.data) {
		renderTopBar();
		renderBanners();
		renderApp();
	}
	if (window.OBSPET_EDITOR) {
		// what changed in Characters shows here once it's saved: a character's look, its name, a new one
		await window.OBSPET_EDITOR.hide();
		packCache.clear();
		S.packGen = (S.packGen || 0) + 1;
		if (S.data) refreshState().catch(() => {});
	}
}

// ------------------------------------------------------------------ state fetch & patching

async function refreshState({ check = false, preserveFocus = false } = {}) {
	const data = await api('state', check ? { check: '1' } : {});
	// Preserve any in-flight unsent local edits so a background poll never snaps back a field
	for (const [name, entry] of S.pendingPatches.entries()) {
		const src = data.sources.find((s) => s.name === name);
		if (src) Object.assign(src.settings, entry.patch);
	}
	const prevAcct = S.data?.account;
	S.data = data;

	if (!S.selectedName || !data.sources.some((s) => s.name === S.selectedName)) {
		const hTarget = parseHash();
		const matched = hTarget && data.sources.find((s) => s.name === hTarget.name && (!hTarget.kind || s.kind === hTarget.kind));
		const wantPet = !matched && PET_SECTIONS.some((x) => x.id === OPEN_SECTION) && data.sources.find((s) => s.kind === 'pet');
		const first = matched || wantPet || data.sources[0] || null;
		S.selectedName = first ? first.name : null;
		// (?s= also opens that section of the source the address names, if it has one: a source's
		// properties link to its Account section)
		const wantSec = matched && OPEN_SECTION && validSectionsFor(matched).some((x) => x.id === OPEN_SECTION);
		S.section = wantPet || wantSec ? OPEN_SECTION : first ? defaultSectionFor(first) : null;
	} else {
		const src = currentSource();
		const secs = validSectionsFor(src);
		if (!secs.some((x) => x.id === S.section)) S.section = defaultSectionFor(src);
	}

	syncPolling();

	// If preserveFocus is set and an input inside #content is currently focused, only update non-destructive chrome
	const activeEl = document.activeElement;
	const editingText = preserveFocus && activeEl && $('#content')?.contains(activeEl) &&
		(activeEl.tagName === 'INPUT' || activeEl.tagName === 'TEXTAREA' || activeEl.tagName === 'SELECT');

	renderTopBar();
	renderBanners();
	if (!editingText) {
		renderApp();
	} else if (prevAcct && JSON.stringify(prevAcct) !== JSON.stringify(data.account) && S.section === 'account') {
		renderApp();
	}
}

function syncPolling() {
	const rw = Object.values(S.data?.account?.rewards || {});
	const needFast = !!(S.data?.account?.linking || rw.some((r) => r.twitch === 'checking' || r.kick === 'checking'));
	if (needFast && !S.pollTimer) {
		S.pollTimer = setInterval(() => {
			refreshState({ preserveFocus: true }).catch(() => {});
		}, 1800);
	} else if (!needFast && S.pollTimer) {
		clearInterval(S.pollTimer);
		S.pollTimer = null;
	}
	// Out of credit: ask again every 20 s (each ask also makes OBS check sindruid.com soon:
	// Hub::settings_seen), so the banner goes away by itself once credit is added.
	const out = S.data?.account?.credit_state === 'out';
	if (out && !S.creditTimer) {
		S.creditTimer = setInterval(() => {
			if (!document.hidden) refreshState({ preserveFocus: true }).catch(() => {});
		}, 20000);
	} else if (!out && S.creditTimer) {
		clearInterval(S.creditTimer);
		S.creditTimer = null;
	}
}

function patchSource(srcName, patch, { immediate = false, refreshAfter = false } = {}) {
	const src = S.data?.sources?.find((s) => s.name === srcName);
	if (src) Object.assign(src.settings, patch);

	// Live preview updates without full rerender
	if (src?.kind === 'chat') updateChatPreview();
	if (src?.kind === 'pet') updateLabelPreview();

	let entry = S.pendingPatches.get(srcName);
	if (!entry) {
		entry = { patch: {}, timer: null, refreshAfter: false };
		S.pendingPatches.set(srcName, entry);
	}
	Object.assign(entry.patch, patch);
	entry.refreshAfter = entry.refreshAfter || refreshAfter;
	if (entry.timer) clearTimeout(entry.timer);

	setSaved('Saving…', 'busy');
	const flush = () => flushPatch(srcName);
	if (immediate) flush();
	else entry.timer = setTimeout(flush, 320);
}

async function flushPatch(srcName) {
	const entry = S.pendingPatches.get(srcName);
	if (!entry) return;
	if (entry.timer) clearTimeout(entry.timer);
	S.pendingPatches.delete(srcName);
	const { patch, refreshAfter } = entry;

	S.savingCount++;
	try {
		const res = await api('update', { name: srcName }, {
			method: 'POST',
			headers: { 'Content-Type': 'application/json' },
			body: JSON.stringify(patch),
		});
		if (res.renamed) {
			const src = S.data?.sources?.find((s) => s.name === srcName);
			if (src) src.settings.name = res.renamed;
		}
		S.savingCount = Math.max(0, S.savingCount - 1);
		if (S.savingCount === 0 && S.pendingPatches.size === 0) {
			setSaved('Saved', 'ok');
			clearTimeout(S.savedTimer);
			S.savedTimer = setTimeout(() => setSaved(''), 2200);
		}
		if (refreshAfter || res.renamed) {
			await refreshState({ preserveFocus: true });
		}
	} catch (err) {
		S.savingCount = Math.max(0, S.savingCount - 1);
		setSaved('Save failed', 'err');
		toast("Couldn't save: " + err.message, 'err');
	}
}

async function runAction(payload, { okToast = '', refresh = true } = {}) {
	try {
		const res = await doAction(payload);
		if (res.error) throw new Error(res.error);
		if (okToast) toast(okToast, 'ok');
		if (refresh) await refreshState();
		return res;
	} catch (err) {
		toast(err.message, 'err');
		return null;
	}
}

// ------------------------------------------------------------------ reusable controls

function makeRow(label, hint, ctrl, extraClass = '') {
	return h('div', { class: 'row-item' + (extraClass ? ' ' + extraClass : '') },
		h('div', {},
			h('div', { class: 'row-label', text: label }),
			hint ? h('div', { class: 'row-hint', text: hint }) : null,
		),
		h('div', { class: 'row-ctrl' }, ctrl),
	);
}

function makeToggleRow(label, hint, checked, onChange) {
	const input = h('input', {
		type: 'checkbox',
		checked: !!checked,
		onchange: () => onChange(input.checked),
	});
	const sw = h('label', { class: 'toggle' }, input, h('span', { class: 'toggle-track' }));
	return makeRow(label, hint, sw, 'toggle-row');
}

// `hint` can be a function of the value: it then updates as the slider moves.
// With `parse` (text -> number, or NaN), the value box is a text field: type a value and press
// Enter (or leave the box) to set it. Esc puts back the current value.
// log: the slider moves on a log scale (min > 0), landing on round numbers, for a range where the
// small values matter most (raid sizes); typing any whole number still works.
function makeSliderRow(label, hint, { value, min, max, step = 1, format, parse, onChange, immediate = false, log = false }) {
	const fmt = format || ((v) => String(v));
	const live = typeof hint === 'function';
	const LOG_STEPS = 1000;
	const round = (v) => (v < 20 ? Math.round(v) : v < 100 ? Math.round(v / 5) * 5 : v < 500 ? Math.round(v / 10) * 10 : Math.round(v / 50) * 50);
	const toPos = (v) => (log ? Math.round(LOG_STEPS * Math.log(v / min) / Math.log(max / min)) : v);
	const toVal = (p) => (log ? clamp(round(min * Math.pow(max / min, p / LOG_STEPS)), min, max) : p);
	const setText = (t) => { if (parse) valEl.value = t; else valEl.textContent = t; };
	let cur = Number(value);
	const show = (n) => {
		cur = n;
		setText(fmt(n));
		if (live) row.querySelector('.row-hint').textContent = hint(n);
	};
	const commit = () => {
		let n = parse(valEl.value.trim());
		if (!Number.isFinite(n)) { show(cur); return; }
		n = clamp(Math.round(n / step) * step, Number(min), Number(max));
		input.value = toPos(n);
		setRangePct(input);
		onChange(n, true);
		show(n);
	};
	const valEl = parse
		? h('input', {
			type: 'text', class: 'slider-val', value: fmt(value), spellcheck: false,
			onfocus: () => valEl.select(),
			onchange: commit,
			onkeydown: (e) => {
				if (e.key === 'Enter') valEl.blur();
				else if (e.key === 'Escape') { show(cur); valEl.blur(); }
			},
		})
		: h('span', { class: 'slider-val', text: fmt(value) });
	const input = h('input', {
		type: 'range', min: log ? 0 : min, max: log ? LOG_STEPS : max, step: log ? 1 : step, value: toPos(Number(value)),
		oninput: () => {
			setRangePct(input);
			const n = toVal(Number(input.value));
			if (n === cur) return;
			onChange(n, false);
			show(n);
		},
		onchange: () => {
			const n = toVal(Number(input.value));
			onChange(n, true);
			show(n);
		},
	});
	setRangePct(input);
	const row = makeRow(label, live ? hint(value) : hint, h('div', { class: 'slider-wrap' }, input, valEl));
	row.refresh = () => show(cur);
	return row;
}

// ------------------------------------------------------------------ how often the pet does things

// A model of decide() in src/pet.cpp: the same weights, with typical lengths for each action (a
// 1080p canvas at size 5), and chat at a normal pace. It turns the Naps, Energy and chat-visit
// sliders into times. Keep the weights in step with decide().
const ACT_SECS = { idle: 6.5, look: 3.75, clean: 4.2, sleep: 31.5, walk: 5.4, run: 4.2, paw: 3.2, hop: 3.4, leave: 6.5, visit: 8 };
const MOVES = new Set(['walk', 'run', 'paw', 'hop']);

function petRhythm({ naps = 1, energy = 1, visit = 0.5, chat = true } = {}) {
	const z = Number(naps), e = Number(energy), v = chat ? Number(visit) : 0;
	let seed = 7;
	const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
	const floor = [['idle', 26], ['look', 16], ['clean', 12], ['walk', 22 * e], ['run', 4 * e], ['sleep', 9 * z], ['paw', 6 * e], ['hop', 5 * e], ['visit', 40 * v]];
	const perch = [['idle', 30], ['look', 18], ['clean', 12], ['sleep', 14 * z], ['walk', 12 * e], ['paw', 5 * e], ['leave', 9]];
	const sum = (acts) => acts.reduce((t, a) => t + a[1], 0);
	const total = { floor: sum(floor), perch: sum(perch) };
	let up = false, last = '', t = 0, upT = 0;
	const n = { sleep: 0, move: 0, run: 0, visit: 0 };
	for (let i = 0; i < 20000; i++) {
		const acts = up ? perch : floor;
		let r = rnd() * (up ? total.perch : total.floor), pick = 'idle';
		for (const [a, w] of acts) if (w > 0 && (r -= w) <= 0) { pick = a; break; }
		if (pick === last && pick !== 'idle') pick = 'idle';   // (no trick twice in a row)
		last = pick;
		t += ACT_SECS[pick];
		if (up) upT += ACT_SECS[pick];
		if (pick === 'sleep') n.sleep++;
		if (MOVES.has(pick)) n.move++;
		if (pick === 'run') n.run++;
		if (pick === 'visit') { n.visit++; up = true; }
		if (pick === 'leave') up = false;
	}
	const every = (k) => (n[k] ? t / n[k] : Infinity);
	return { nap: every('sleep'), move: every('move'), zoomies: every('run'), visit: every('visit'), stay: n.visit ? upT / n.visit : 0 };
}

// 40 -> "40 s", 95 -> "1½ min", 400 -> "7 min"
function spanText(sec) {
	if (sec < 55) return `${Math.max(5, Math.round(sec / 5) * 5)} s`;
	const m = sec / 60;
	if (m >= 10) return `${Math.round(m)} min`;
	const half = Math.max(1, Math.round(m * 2) / 2);
	return `${Math.floor(half)}${half % 1 ? '½' : ''} min`;
}
const everyText = (sec) => (Number.isFinite(sec) ? `every ~${spanText(sec)}` : 'Never');

function makeSegRow(label, hint, options, value, onChange) {
	const wrap = h('div', { class: 'seg', role: 'radiogroup' });
	const btns = options.map(([v, text]) => {
		const b = h('button', {
			type: 'button',
			class: v === value ? 'on' : '',
			text,
			onclick: () => {
				btns.forEach((x) => x.classList.toggle('on', x === b));
				onChange(v);
			},
		});
		return b;
	});
	wrap.append(...btns);
	return makeRow(label, hint, wrap);
}

function makeColorRow(label, hint, obsVal, { withAlpha = false, onChange }) {
	let parts = obsColorToParts(obsVal);
	const picker = h('input', { type: 'color', value: partsToHex(parts.r, parts.g, parts.b) });
	const hexIn = h('input', { type: 'text', class: 'color-hex', value: picker.value.toUpperCase(), maxlength: 7 });
	const emit = (imm) => {
		const v = hexAlphaToObs(picker.value, withAlpha ? parts.a : 255);
		if (v != null) onChange(v, imm);
	};
	picker.addEventListener('input', () => {
		hexIn.value = picker.value.toUpperCase();
		emit(false);
	});
	picker.addEventListener('change', () => emit(true));
	hexIn.addEventListener('change', () => {
		let s = hexIn.value.trim();
		if (!s.startsWith('#')) s = '#' + s;
		if (HEX6.test(s)) {
			picker.value = s.toLowerCase();
			hexIn.value = s.toUpperCase();
			emit(true);
		} else {
			hexIn.value = picker.value.toUpperCase();
		}
	});
	const kids = [picker, hexIn];
	if (withAlpha) {
		const pctEl = h('span', { text: Math.round((parts.a / 255) * 100) + '%' });
		const slider = h('input', {
			type: 'range', min: 0, max: 255, step: 1, value: parts.a,
			oninput: () => {
				setRangePct(slider);
				parts.a = Number(slider.value);
				pctEl.textContent = Math.round((parts.a / 255) * 100) + '%';
				emit(false);
			},
			onchange: () => emit(true),
		});
		setRangePct(slider);
		kids.push(h('div', { class: 'alpha-wrap' }, slider, pctEl));
	}
	return makeRow(label, hint, h('div', { class: 'color-wrap' }, ...kids));
}

// A font picker: opens on the whole list (each name in its own face, the current one picked and
// scrolled to); typing filters it. Not a <datalist>: that only shows fonts matching what's typed,
// so a saved font left one option.
function makeFontPicker(face, onPick) {
	let cur = face, open = false, items = [], hi = -1;
	const input = h('input', {
		type: 'text', class: 'font-face', value: cur, spellcheck: false, autocomplete: 'off',
		role: 'combobox', 'aria-expanded': 'false', 'aria-label': 'Font',
		style: { fontFamily: `"${cur}", "Segoe UI", sans-serif` },
	});
	const list = h('div', { class: 'font-pop', role: 'listbox', hidden: true });
	const wrap = h('div', { class: 'font-pick' }, input, h('span', { class: 'font-caret', 'aria-hidden': 'true' }), list);

	const fill = (q) => {
		const all = S.fonts.length ? S.fonts : [cur];
		const ql = q.trim().toLowerCase();
		const shown = ql ? all.filter((f) => f.toLowerCase().includes(ql)) : all;
		items = shown.map((f) => h('div', {
			class: 'font-opt' + (f === cur ? ' on' : ''), role: 'option', text: f,
			style: { fontFamily: `"${f}", "Segoe UI", sans-serif` },
			onmousedown: (e) => { e.preventDefault(); pick(f); },
		}));
		list.replaceChildren(...(items.length ? items : [h('div', { class: 'font-none', text: 'No installed font matches' })]));
		hi = ql ? (items.length ? 0 : -1) : shown.indexOf(cur);
		mark(true);
	};
	const mark = (center) => {
		items.forEach((el, i) => el.classList.toggle('hi', i === hi));
		const el = items[hi];
		if (el) {
			if (center) list.scrollTop = el.offsetTop - list.clientHeight / 2 + el.offsetHeight / 2;
			else el.scrollIntoView({ block: 'nearest' });
		}
	};
	const show = () => {
		if (open) return;
		open = true;
		// (300 px: the list's max-height) opens upward when there's no room below and more above
		const r = input.getBoundingClientRect();
		list.classList.toggle('up', window.innerHeight - r.bottom < 300 && r.top > window.innerHeight - r.bottom);
		list.hidden = false;
		input.setAttribute('aria-expanded', 'true');
		fill('');
		input.select();
	};
	const hide = () => {
		if (!open) return;
		open = false;
		list.hidden = true;
		input.setAttribute('aria-expanded', 'false');
	};
	const pick = (f) => {
		hide();
		input.value = f;
		input.style.fontFamily = `"${f}", "Segoe UI", sans-serif`;
		if (f !== cur) { cur = f; onPick(f); }
	};

	input.addEventListener('focus', show);
	input.addEventListener('mousedown', () => { if (document.activeElement === input) show(); });
	input.addEventListener('input', () => { if (!open) show(); fill(input.value); });
	input.addEventListener('blur', () => {
		// typed a name and left: take it if it's a font (any case), else put the current one back
		const typed = input.value.trim().toLowerCase();
		const match = S.fonts.find((f) => f.toLowerCase() === typed);
		hide();
		if (match) pick(match);
		else input.value = cur;
	});
	input.addEventListener('keydown', (e) => {
		if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
			e.preventDefault();
			if (!open) return show();
			if (!items.length) return;
			hi = clamp(hi + (e.key === 'ArrowDown' ? 1 : -1), 0, items.length - 1);
			mark(false);
		} else if (e.key === 'Enter') {
			e.preventDefault();
			if (open && items[hi]) pick(items[hi].textContent);
			input.blur();
		} else if (e.key === 'Escape') {
			e.stopPropagation();
			input.value = cur;
			hide();
			input.blur();
		}
	});
	return wrap;
}

function makeFontRow(label, hint, fontObj, onChange) {
	const cur = {
		face: fontObj?.face || 'Segoe UI',
		size: Number(fontObj?.size) || 24,
		flags: Number(fontObj?.flags) || 0,
		style: fontObj?.style || '',
	};
	const faceIn = makeFontPicker(cur.face, (f) => { cur.face = f; onChange({ ...cur }, true); });
	const sizeIn = h('input', {
		type: 'number',
		class: 'font-size',
		min: 8, max: 144, step: 1,
		value: cur.size,
		oninput: () => { cur.size = clamp(Number(sizeIn.value) || 24, 8, 144); onChange({ ...cur }, false); },
		onchange: () => { cur.size = clamp(Number(sizeIn.value) || 24, 8, 144); sizeIn.value = cur.size; onChange({ ...cur }, true); },
	});
	const boldBtn = h('button', {
		type: 'button',
		class: 'font-style-btn bold' + ((cur.flags & 1) ? ' on' : ''),
		title: 'Bold',
		text: 'B',
		onclick: () => {
			cur.flags ^= 1;
			boldBtn.classList.toggle('on', !!(cur.flags & 1));
			onChange({ ...cur }, true);
		},
	});
	const italBtn = h('button', {
		type: 'button',
		class: 'font-style-btn italic' + ((cur.flags & 2) ? ' on' : ''),
		title: 'Italic',
		text: 'I',
		onclick: () => {
			cur.flags ^= 2;
			italBtn.classList.toggle('on', !!(cur.flags & 2));
			onChange({ ...cur }, true);
		},
	});
	return makeRow(label, hint, h('div', { class: 'font-ctrl' }, faceIn, sizeIn, boldBtn, italBtn));
}

// ------------------------------------------------------------------ top bar & banners

function renderTopBar() {
	const bar = $('#sourceBar');
	const sources = S.data?.sources || [];
	const cur = currentSource();

	bar.replaceChildren();
	if (sources.length > 0 && sources.length <= 5) {
		for (const src of sources) {
			const on = cur && cur.name === src.name;
			bar.append(h('button', {
				type: 'button',
				class: 'src-tab' + (on ? ' on' : ''),
				onclick: () => selectSource(src.name),
			},
				src.active ? h('span', { class: 'live-dot', title: 'Visible in current scene' }) : null,
				h('span', { text: src.name }),
				h('span', { class: 'kind', text: src.kind === 'pet' ? 'Pet' : 'Chat' }),
			));
		}
	} else if (sources.length > 5) {
		const sel = h('select', {
			'aria-label': 'Source',
			onchange: () => selectSource(sel.value),
		}, ...sources.map((src) => h('option', {
			value: src.name,
			selected: cur && cur.name === src.name,
			text: `${src.name} (${src.kind === 'pet' ? 'Pet' : 'Chat'})`,
		})));
		bar.append(sel);
	}

	// Account pill
	const acct = S.data?.account;
	const pill = $('#acctPill');
	if (acct) {
		const missing = !!(acct.twitch_missing || acct.kick_missing || acct.youtube_missing);
		let cls = 'acct-pill';
		let label = 'Not signed in';
		if (acct.linking) {
			cls += ' linking';
			label = 'Linking ' + platformName(acct.link_platform) + '…';
		} else if (acct.signed_in) {
			cls += missing ? ' warn' : ' ok';
			const who = [];
			if (acct.login) who.push(acct.login);
			if (acct.kick_login) who.push(acct.kick_login);
			if (acct.yt_login) who.push(acct.yt_name || acct.yt_login);
			label = who.join(' · ') || 'Signed in';
		}
		pill.className = cls;
		$('.acct-label', pill).textContent = label;
		pill.onclick = () => {
			if (currentSource()) S.section = 'account';
			if (S.view !== 'sources') return goView('sources');
			if (currentSource()) renderApp();
			else $('#emptyState')?.scrollIntoView({ behavior: 'smooth' });
		};
	}
}

function platformName(pf) {
	return pf === 'kick' ? 'Kick' : pf === 'youtube' ? 'YouTube' : 'Twitch';
}

// Google names YouTube's delete permission by all it allows: said before its screen (and in pet-source.cpp)
const YT_DELETE_NOTE = 'Google’s delete permission sounds broad: OBSPETS only uses it to delete chat spam. Untick it and Auto mod just flags spam.';
// Shown wherever YouTube is: for now it can do less than Twitch and Kick
const YT_LIMITED_NOTE = 'Some YouTube features other than reading chat may be limited if usage is high.';

function renderBanners() {
	const wrap = $('#banners');
	wrap.replaceChildren();
	const acct = S.data?.account;
	const cur = currentSource();
	if (!acct) return;

	if (acct.linking) {
		const pf = platformName(acct.link_platform);
		// link_direct: no code to compare; it's only for signing in on another device
		const direct = !!acct.link_direct;
		const sub = acct.message || (direct
			? `Sign in with ${pf} on the page that opened in your browser. This updates by itself when you're done.`
				+ (acct.link_platform === 'youtube' ? ' ' + YT_DELETE_NOTE : '')
			: 'Enter this code on the sign-in page that opened in your browser.');
		wrap.append(h('div', { class: 'banner' },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: `Finish signing in with ${pf}` }),
				h('div', { class: 'banner-sub', text: sub }),
			),
			acct.code && !direct ? h('span', { class: 'link-code', text: acct.code }) : null,
			h('div', { class: 'banner-actions' },
				acct.code && !direct ? h('button', {
					type: 'button', class: 'small', text: 'Copy code',
					onclick: () => navigator.clipboard?.writeText(acct.code).then(() => toast('Code copied', 'ok')),
				}) : null,
				acct.link_url ? h('button', {
					type: 'button', class: 'primary small', text: 'Open sign-in page',
					onclick: () => runAction({ action: 'open_sign_in_page' }, { refresh: false }),
				}) : null,
				h('button', {
					type: 'button', class: 'ghost small', text: 'Cancel',
					onclick: () => runAction({ action: 'cancel_sign_in' }),
				}),
			),
		));
	}

	if (!acct.linking && acct.twitch_missing) {
		wrap.append(h('div', { class: 'banner warn' },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: 'Twitch needs updated permissions' }),
				h('div', { class: 'banner-sub', text: acct.twitch_missing }),
			),
			h('div', { class: 'banner-actions' },
				h('button', {
					type: 'button', class: 'primary small', text: 'Re-authorize Twitch',
					onclick: () => runAction({ action: 'sign_in', platform: 'twitch' }),
				}),
			),
		));
	}

	if (!acct.linking && acct.kick_missing) {
		wrap.append(h('div', { class: 'banner warn' },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: 'Kick needs updated permissions' }),
				h('div', { class: 'banner-sub', text: acct.kick_missing }),
			),
			h('div', { class: 'banner-actions' },
				h('button', {
					type: 'button', class: 'primary small', text: 'Re-authorize Kick',
					onclick: () => runAction({ action: 'sign_in', platform: 'kick' }),
				}),
			),
		));
	}

	if (!acct.linking && acct.youtube_missing) {
		// only the delete permission missing: most likely unticked on Google's screen, on purpose or not
		const onlyDelete = acct.youtube_missing === 'Auto mod';
		wrap.append(h('div', { class: 'banner warn' },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: onlyDelete ? 'Deleting spam on YouTube is off' : 'YouTube needs updated permissions' }),
				h('div', { class: 'banner-sub', text: onlyDelete
					? 'Google’s delete permission wasn’t ticked, so Auto mod only flags spam on YouTube. Re-authorize YouTube and tick it to turn deleting on.'
					: acct.youtube_missing }),
			),
			h('div', { class: 'banner-actions' },
				h('button', {
					type: 'button', class: 'primary small', text: 'Re-authorize YouTube',
					onclick: () => runAction({ action: 'sign_in', platform: 'youtube' }),
				}),
			),
		));
	}

	// Credit pays for reactions to chat and Auto mod: say so before it runs out, and when it has
	// (on every page, since it stops them on every pet). sindruid.com decides what "low" is.
	const credit = acct.signed_in && !acct.linking && acct.react_on !== false ? acct.credit_state : '';
	if (credit === 'out' || credit === 'low') {
		const out = credit === 'out';
		wrap.append(h('div', { class: 'banner ' + (out ? 'err' : 'warn') },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: out ? 'Out of credit: no reactions to chat or Auto mod' : 'Credit is running low' }),
				h('div', {
					class: 'banner-sub',
					text: out
						? 'Your pets don’t react to chat, and Auto mod doesn’t delete spam. Alerts, channel points and everything else still work. Add credit and they start again within a minute or so, by themselves.'
						: `About ${Number(acct.reactions_left || 0).toLocaleString()} chat checks left (${creditText(acct.credit_micro)}). When it runs out, reactions to chat and Auto mod stop.`,
				}),
			),
			h('div', { class: 'banner-actions' }, addCreditLink(acct, 'primary small')),
		));
	}

	if (cur?.kind === 'pet' && !cur.meta?.pack_ok) {
		wrap.append(h('div', { class: 'banner err' },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: 'No character loaded' }),
				h('div', { class: 'banner-sub', text: cur.meta?.pack_err || 'Pick a character below or reload the pack.' }),
			),
			h('div', { class: 'banner-actions' },
				h('button', {
					type: 'button', class: 'small', text: 'Reload character',
					onclick: () => runAction({ action: 'reload_pack', source: cur.name }, { okToast: 'Character reloaded' }),
				}),
			),
		));
	}

	if (cur?.kind === 'pet' && cur.meta?.moved) {
		wrap.append(h('div', { class: 'banner' },
			h('div', { class: 'banner-body' },
				h('div', { class: 'banner-title', text: 'The pet stays inside its box' }),
				h('div', { class: 'banner-sub', text: 'Its source in OBS doesn’t fill the screen, so the pet walks inside that box and only hops onto a chat that’s inside it too. Fit to screen to let it use the whole screen.' }),
			),
			h('div', { class: 'banner-actions' },
				h('button', {
					type: 'button', class: 'primary small', text: 'Fit to screen',
					onclick: () => runAction({ action: 'fit_to_screen', source: cur.name }, { okToast: 'Fitted to screen' }),
				}),
			),
		));
	}

}

function selectSource(name) {
	if (S.selectedName === name) return;
	S.selectedName = name;
	const src = currentSource();
	if (src) {
		updateHash(src);
		const secs = validSectionsFor(src);
		if (!secs.some((x) => x.id === S.section)) S.section = defaultSectionFor(src);
	}
	renderTopBar();
	renderBanners();
	renderApp();
}

// ------------------------------------------------------------------ main render

function renderApp() {
	if (S.view !== 'sources') return;   // (Characters is shown: its hash and its view stay)
	const src = currentSource();
	S.stageCanvas = null;
	S.thumbCanvases = [];

	if (!src) {
		$('#app').hidden = true;
		$('#emptyState').hidden = false;
		renderEmptyState();
		return;
	}

	$('#app').hidden = false;
	$('#emptyState').hidden = true;
	updateHash(src);

	if (src.kind === 'pet') {
		renderPetRail(src);
		renderPetContent(src);
	} else {
		renderChatRail(src);
		renderChatContent(src);
	}
}

function renderEmptyState() {
	const el = $('#emptyState');
	el.replaceChildren(
		h('div', { class: 'empty-box' },
			h('h2', { text: 'No OBSPETS sources in OBS yet' }),
			h('p', { text: 'Add a pet or Sintools Chat to your current scene right here, or sign in with Twitch, Kick or YouTube.' }),
			h('div', { class: 'empty-actions' },
				h('button', {
					type: 'button', class: 'primary', text: '+ Add a pet to this scene',
					onclick: async () => {
						const r = await runAction({ action: 'add_pet' }, { okToast: 'Added OBSPETS to scene' });
						if (r?.name) selectSource(r.name);
					},
				}),
				h('button', {
					type: 'button', text: '+ Add Sintools Chat',
					onclick: async () => {
						const r = await runAction({ action: 'add_chat' }, { okToast: 'Added Sintools Chat to scene' });
						if (r?.name) selectSource(r.name);
					},
				}),
				h('a', { class: 'btn ghost', href: editorUrl(''), text: 'Make a character' }),
			),
		),
		h('div', { style: { marginTop: '20px', textAlign: 'left' } }, buildAccountCard(null)),
	);
}

// ------------------------------------------------------------------ PET RAIL

function renderPetRail(src) {
	const rail = $('#rail');
	const cfg = src.settings;
	const nPets = clamp(Number(cfg.pets) || 1, 1, MAX_PETS);

	// 1. Live animated Pet stage card
	const stageCanvas = h('canvas', {
		class: 'pet-stage-canvas',
		width: 340,
		height: 184,
		title: 'Click to cycle animation',
		onclick: () => {
			S.stageAnimIdx = (S.stageAnimIdx + 1) % STAGE_ANIMS.length;
			animLabel.textContent = animLabel.textContent.replace(/Preview: \w+$/, `Preview: ${STAGE_ANIMS[S.stageAnimIdx]}`);
		},
	});
	S.stageCanvas = stageCanvas;

	const petName = slotPetName(src, 0), packName = slotPackName(src, 0);
	const animLabel = h('div', {
		class: 'stage-sub',
		text: nPets > 1 ? `Preview: ${STAGE_ANIMS[S.stageAnimIdx]}` : `${petName.toLowerCase() === packName.toLowerCase() ? '' : packName + ' · '}Preview: ${STAGE_ANIMS[S.stageAnimIdx]}`,
	});

	const stageCard = h('div', { class: 'stage-card' },
		h('div', { class: 'pet-stage-wrap' }, stageCanvas),
		h('div', { class: 'stage-foot' },
			h('div', { class: 'stage-meta' },
				h('div', { class: 'stage-name', text: nPets > 1 ? `${nPets} pets` : petName }),
				animLabel,
			),
			nPets > 1 ? null : h('a', {
				class: 'btn small ghost',
				href: editorUrl(slotPackId(src, 0)),
				title: 'Open it in Characters',
				text: `Edit ${packName}`,
			}),
		),
	);

	// 2. Section navigation
	const acct = S.data.account;
	const nav = h('nav', { class: 'rail-nav' }, ...PET_SECTIONS.map((sec) => {
		let right = null;
		if (sec.id === 'pets') right = h('span', { class: 'nav-badge', text: String(nPets) });
		// out of credit (or low): both stop with it
		const credit = acct.signed_in && acct.react_on !== false && (acct.credit_state === 'out' || acct.credit_state === 'low') ? acct.credit_state : '';
		if (sec.id === 'automod' && acct.signed_in) {
			if (/auto mod/i.test(acct.twitch_missing + acct.kick_missing + (acct.youtube_missing || ''))) right = h('span', { class: 'nav-dot warn' });
			else if (automodRunning(src)) {
				const stopped = acct.automod_state && acct.automod_state !== 'running';   // (Hub::automod_state)
				right = h('span', {
					class: 'nav-dot' + (stopped || credit === 'out' ? ' err' : credit ? ' warn' : ''),
					title: stopped ? 'Not deleting anything' : credit ? 'Credit is running low' : 'Watching chat',
				});
			}
		}
		if (sec.id === 'reactions' && credit) right = h('span', { class: 'nav-dot ' + (credit === 'out' ? 'err' : 'warn'), title: credit === 'out' ? 'Out of credit' : 'Credit is running low' });
		if (sec.id === 'account') {
			if (acct.twitch_missing || acct.kick_missing || acct.youtube_missing) right = h('span', { class: 'nav-dot warn' });
			else if (acct.signed_in) right = h('span', { class: 'nav-dot' });
		}
		return h('button', {
			type: 'button',
			class: S.section === sec.id ? 'on' : '',
			onclick: () => { S.section = sec.id; renderPetRail(src); renderPetContent(src); },
		}, h('span', { text: sec.label }), right);
	}));

	// 3. Quick Test Pad
	// "raid:small", "raid:big", "raid:huge": a raid of that size by this source's sizes (Raids) as they are now
	const fireTest = (what, btn) => {
		btn.classList.add('fired');
		setTimeout(() => btn.classList.remove('fired'), 500);
		const size = /^raid:([a-z]+)$/.exec(what)?.[1];
		if (size) {
			const tries = raidTries(src.settings);
			what = `raid:${tries[size] ?? tries.big}`;   // (no small one: every raid it reacts to is big)
		}
		runAction({ action: 'test', source: src.name, what }, { refresh: false });
	};

	const moreWrap = h('div', { class: 'test-more', hidden: !S.testMoreOpen });
	for (const [grp, items] of MORE_TESTS) {
		moreWrap.append(
			h('div', { class: 'test-more-label', text: grp }),
			h('div', { class: 'test-chips' }, ...items.map(([what, label]) => {
				const kind = what.startsWith('mood:') ? what.slice(5) : '';
				const off = kind && noPetCan(src, kind);
				const b = h('button', {
					type: 'button', class: 'test-chip', text: label, disabled: !!off,
					title: off ? `${needsText(slotCant(src, 0)[kind])}: no pet here has one` : null,
					onclick: () => fireTest(what, b),
				});
				return b;
			})),
		);
	}

	const toggleMore = h('button', {
		type: 'button',
		class: 'ghost small',
		text: S.testMoreOpen ? 'Less ▴' : 'All reactions ▾',
		onclick: () => {
			S.testMoreOpen = !S.testMoreOpen;
			moreWrap.hidden = !S.testMoreOpen;
			toggleMore.textContent = S.testMoreOpen ? 'Less ▴' : 'All reactions ▾';
		},
	});

	const testPad = h('div', { class: 'test-pad' },
		h('div', { class: 'test-pad-head' },
			h('span', { class: 'test-pad-title', text: 'Try in OBS' }),
			toggleMore,
		),
		h('div', { class: 'test-grid' }, ...QUICK_TESTS.map(([what, label]) => {
			const b = h('button', {
				type: 'button', class: 'test-btn', text: label,
				onclick: () => fireTest(what, b),
			});
			return b;
		})),
		moreWrap,
	);

	rail.replaceChildren(stageCard, nav, testPad);
}

// ------------------------------------------------------------------ PET SECTIONS

function renderPetContent(src) {
	const box = $('#content');
	box.replaceChildren();
	switch (S.section) {
		case 'pets': box.append(...buildPetSlotsSection(src)); break;
		case 'move': box.append(...buildPetMoveSection(src)); break;
		case 'scene': box.append(...buildPetSceneSection(src)); break;
		case 'reactions': box.append(...buildPetReactionsSection(src)); break;
		case 'raids': box.append(...buildPetRaidsSection(src)); break;
		case 'automod': box.append(...buildPetAutomodSection(src)); break;
		case 'habits': box.append(...buildPetHabitsSection(src)); break;
		case 'label': box.append(...buildPetLabelSection(src)); break;
		case 'custom': box.append(...buildPetCustomSection(src)); break;
		case 'try': box.append(...buildTryChatSection(src)); return;   // (a tool, not settings: no reset)
		case 'account': box.append(...buildAccountSection(src)); break;
	}
	box.append(buildResetFooter(src));
}

function packTitle(id) {
	const p = S.data.packs.find((x) => x.id === id);
	return p ? p.name : id || 'Default';
}

function buildPetSlotsSection(src) {
	const cfg = src.settings;
	const nPets = clamp(Number(cfg.pets) || 1, 1, MAX_PETS);
	const out = [];

	out.push(h('div', { class: 'sec-head' },
		h('div', {},
			h('h2', { class: 'sec-title', text: 'Pets' }),
			h('p', { class: 'sec-sub', text: 'Up to 6. Each pet can handle different reactions.' }),
		),
		h('div', { class: 'seg', role: 'radiogroup', 'aria-label': 'How many pets' },
			...[1, 2, 3, 4, 5, 6].map((n) => h('button', {
				type: 'button',
				class: n === nPets ? 'on' : '',
				text: String(n),
				title: `${n} ${n === 1 ? 'pet' : 'pets'}`,
				onclick: () => {
					patchSource(src.name, { pets: n }, { immediate: true });
					renderPetRail(src);
					renderPetContent(src);
				},
			})),
		),
	));

	const slots = h('div', { class: 'pet-slots' });
	S.flyCanvases = [];
	// every pet's chance, with pet `slot`'s as `v` (the one being dragged)
	const chanceTotal = (slot, v) => {
		let t = 0;
		for (let j = 0; j < nPets; j++) t += j === slot ? v : Number(cfg[slotKey('weight', j)]) || 5;
		return t || 1;
	};
	const chanceRows = [];
	for (let i = 0; i < nPets; i++) {
		const pKey = slotKey('pack', i);
		const nKey = slotKey('name', i);
		const sKey = slotKey('scale', i);
		const wKey = slotKey('weight', i);
		const packId = slotPackId(src, i);
		const usingCustomDir = i === 0 && !!(cfg.pack_dir || '').trim();

		const thumb = h('canvas', {
			class: 'pet-thumb',
			width: 76,
			height: 64,
			title: 'Browse all characters',
			onclick: () => openCharacterGallery(src, i),
		});
		S.thumbCanvases.push({ canvas: thumb, packId });

		const packSel = h('select', {
			disabled: usingCustomDir,
			onchange: () => {
				const nextId = packSel.value;
				patchSource(src.name, { [pKey]: nextId }, { immediate: true, refreshAfter: i === 0 });
				const entry = S.thumbCanvases.find((t) => t.canvas === thumb);
				if (entry) entry.packId = nextId;
				edBtn.href = editorUrl(nextId);
				nameInput.placeholder = packTitle(nextId);
				if (i === 0 || nPets > 1) renderPetRail(currentSource() || src);   // (the stage card names it)
				const hat = (id) => !!S.data.packs.find((p) => p.id === id)?.hat;
				if (hat(nextId) !== hat(packId)) renderPetContent(currentSource() || src);   // (the Hat row comes and goes)
			},
		}, ...S.data.packs.map((p) => h('option', {
			value: p.id,
			selected: p.id === packId,
			text: p.name + (p.user ? ' (yours)' : ''),
		})));

		const edBtn = h('a', {
			class: 'btn small ghost',
			href: editorUrl(packId),
			title: 'Open it in Characters',
			text: 'Edit',
		});

		const browseBtn = h('button', {
			type: 'button',
			class: 'small',
			disabled: usingCustomDir,
			text: 'Browse',
			onclick: () => openCharacterGallery(src, i),
		});

		const nameInput = h('input', {
			type: 'text',
			value: cfg[nKey] || '',
			placeholder: packTitle(packId),
			oninput: () => {
				patchSource(src.name, { [nKey]: nameInput.value });
				if (i === 0 && nPets === 1) renderPetRail(src);   // (the stage card names it)
			},
		});

		const body = h('div', { class: 'pet-card-body' },
			makeRow('Name', i === 0 ? 'Blank uses the character’s name. Fills {name} in the reward and label.' : 'Blank uses the character’s name.', nameInput),
			makeSliderRow('Size', 'Each pixel of the character drawn this many times bigger.', {
				value: Number(cfg[sKey]) || 5,
				min: 2, max: 12, step: 1,
				format: (v) => `${v}×`,
				onChange: (v, imm) => patchSource(src.name, { [sKey]: v }, { immediate: imm }),
			}),
		);
		if (S.data.packs.find((p) => p.id === packId)?.hat)
			body.append(makeToggleRow('Hat', 'Wears the hat set up in Characters.', cfg[slotKey('hat', i)] !== false,
				(on) => patchSource(src.name, { [slotKey('hat', i)]: on }, { immediate: true })));

		if (nPets > 1) {
			const chanceRow = makeSliderRow('Chance', 'Its share of the random picks: who reacts to an alert, and who comes in next, when those are set to Random.', {
				value: Number(cfg[wKey]) || 5,
				min: 1, max: 10, step: 1,
				format: (v) => `${Math.round((100 * v) / chanceTotal(i, v))}% of picks`,
				onChange: (v, imm) => {
					patchSource(src.name, { [wKey]: v }, { immediate: imm });
					chanceRows.forEach((r) => r !== chanceRow && r.refresh());
				},
			});
			chanceRows.push(chanceRow);
			body.append(chanceRow);
		}

		// Per-pet reaction toggles
		const cant = slotCant(src, i);
		const enabledCount = () => REACTS.reduce((acc, r) => acc + (cfg[doKey(r.id, i)] !== false && !cant[r.id] ? 1 : 0), 0);
		const isOpen = S.openReacts.has(i);
		const countEl = h('span', { class: 'muted small', text: `${enabledCount()} of ${REACTS.length} reactions enabled` });
		const panel = h('div', { class: 'react-panel', hidden: !isOpen });

		const rebuildChips = () => {
			countEl.textContent = `${enabledCount()} of ${REACTS.length} reactions enabled`;
			panel.replaceChildren();
			for (const grp of ['Alerts', 'Chat']) {
				panel.append(h('div', { class: 'react-group-label', text: grp }));
				const chips = h('div', { class: 'react-chips' });
				for (const r of REACTS.filter((x) => x.group === grp)) {
					const k = doKey(r.id, i);
					if (cant[r.id]) {   // its character has no animation for it: off, and says what it needs
						chips.append(h('button', { type: 'button', class: 'rchip need', disabled: true, text: r.label,
							title: `${needsText(cant[r.id])}. Add one in Characters, or pick another animation to stand in for it.` }));
						continue;
					}
					const on = cfg[k] !== false;
					const b = h('button', {
						type: 'button',
						class: 'rchip' + (on ? ' on' : ''),
						text: r.label,
						onclick: () => {
							const next = cfg[k] === false;
							patchSource(src.name, { [k]: next }, { immediate: true });
							b.classList.toggle('on', next);
							countEl.textContent = `${enabledCount()} of ${REACTS.length} reactions enabled`;
						},
					});
					chips.append(b);
				}
				panel.append(chips);
				const lacking = REACTS.filter((r) => r.group === grp && cant[r.id]);
				if (lacking.length)
					panel.append(h('p', { class: 'react-need' },
						h('b', { text: 'Needs an animation: ' }),
						lacking.map((r) => `${r.label} (${cant[r.id]})`).join(', '),
						'. Add it in ', h('a', { href: editorUrl(slotPackId(src, i)), text: 'Characters' }),
						', or have another animation stand in.'));
			}
		};
		rebuildChips();

		const toggleBtn = h('button', {
			type: 'button', class: 'small ghost',
			text: isOpen ? 'Hide reactions ▴' : 'Reactions ▾',
			onclick: () => {
				if (S.openReacts.has(i)) S.openReacts.delete(i);
				else S.openReacts.add(i);
				const open = S.openReacts.has(i);
				panel.hidden = !open;
				toggleBtn.textContent = open ? 'Hide reactions ▴' : 'Reactions ▾';
			},
		});

		const setAll = (val) => {
			const patch = {};
			for (const r of REACTS) patch[doKey(r.id, i)] = val;
			patchSource(src.name, patch, { immediate: true });
			rebuildChips();
		};

		body.append(
			h('div', { class: 'react-summary' },
				countEl,
				h('div', { class: 'inline' },
					h('button', { type: 'button', class: 'small ghost', text: 'All on', onclick: () => setAll(true) }),
					h('button', { type: 'button', class: 'small ghost', text: 'All off', onclick: () => setAll(false) }),
					toggleBtn,
				),
			),
			panel,
		);

		slots.append(h('div', { class: 'pet-card' },
			h('div', { class: 'pet-card-top' },
				thumb,
				h('div', { style: { display: 'flex', flexDirection: 'column', gap: '6px', minWidth: 0 } },
					h('div', { class: 'pet-card-title' },
						h('span', { class: 'pet-slot-badge', text: `Pet ${i + 1}` }),
						usingCustomDir ? h('span', { class: 'muted small', text: 'Using custom character folder' }) : null,
					),
					h('div', { class: 'inline-stretch' }, packSel, browseBtn),
				),
				edBtn,
			),
			body,
		));
	}
	out.push(slots);

	if (nPets > 1) {
		const atOnceVal = clamp(Number(cfg.at_once) || MAX_PETS, 1, nPets);
		const multiCard = h('div', { class: 'card' },
			h('div', { class: 'card-hd' },
				h('h3', { text: 'Multiple pets' }),
				null,
			),
			h('div', { class: 'card-body' },
				makeSegRow('Who reacts', 'When an alert comes in and several pets are on screen.', [
					['turns', 'Take turns'],
					['random', 'Random'],
					['all', 'All of them'],
				], cfg.who || 'turns', (v) => patchSource(src.name, { who: v }, { immediate: true })),
				makeSliderRow('On screen at once', 'The rest wait off screen and swap in.', {
					value: atOnceVal,
					min: 1, max: nPets, step: 1,
					format: (v) => (v >= nPets ? `All (${nPets})` : `${v} of ${nPets}`),
					onChange: (v, imm) => {
						patchSource(src.name, { at_once: v >= nPets ? MAX_PETS : v }, { immediate: imm });
						if (imm) renderPetContent(src);
					},
				}),
				atOnceVal < nPets ? makeSliderRow('Swap every', 'Minutes before a pet walks off and another walks in. 0 = never.', {
					value: Number(cfg.swap_min) || 0,
					min: 0, max: 60, step: 1,
					format: (v) => (v === 0 ? 'Never' : `${v} min`),
					onChange: (v, imm) => patchSource(src.name, { swap_min: v }, { immediate: imm }),
				}) : null,
				atOnceVal < nPets ? makeToggleRow('Swap after an alert', 'Once it’s done reacting to an alert, the next pet walks in.',
					!!cfg.swap_alert, (v) => patchSource(src.name, { swap_alert: v }, { immediate: true })) : null,
				atOnceVal < nPets ? makeSegRow('Who comes in next', null, [
					['turns', 'In order'],
					['random', 'Random (by chance)'],
				], cfg.next_in || 'turns', (v) => patchSource(src.name, { next_in: v }, { immediate: true })) : null,
			),
		);
		out.push(multiCard);
	}

	return out;
}

// ------------------------------------------------------------------ movement (the Movement section)
// How much each pet walks, jumps and flies. Each starts as its character moves (Characters,
// Movement: pack.lua's `speed`, `move` and `fly`), and any pet can fly. A key left at '' or -1 (pet 1:
// move_walk, fly, ...; pet 2: move_walk2, fly2, ...) is its character's own: read_move and read_fly in
// src/pet-source.cpp work it out the same way. Its wings are its character's alone.
const WING_NAMES = { dragon: 'dragon wings', bat: 'bat wings', feather: 'feathered wings', fairy: 'fairy wings', own: 'wings of its own', none: 'no wings (it floats)' };
// as src/wings.hpp has them: each style's own color, and how many flaps a second
const WING_COLORS = { dragon: '#5f8fbf', bat: '#4a3b45', feather: '#f3efe6', fairy: '#a8e6ff', own: '#ffffff', none: '#ffffff' };
const WING_HZ = { dragon: 1.5, bat: 3.4, feather: 2.3, fairy: 9, own: 2, none: 1.2 };
const FLY_DEFAULTS = { on: false, wings: 'dragon', color: '', edge: '', size: 1, often: 0.35, high: 0.5, secs: 8, jumps: true, flap: 1, at: null, pair: false, pose: false, body: 15, own: null };
const MOVE_DEFAULTS = { jump: 1, hops: 1, climbs: 1, runs: 1 };
const FLY_TEXT_KEYS = ['fly', 'fly_jumps'];
const FLY_NUM_KEYS = ['fly_often', 'fly_high', 'fly_secs'];
const MOVE_KEYS = ['move_walk', 'move_run', 'move_jump', 'move_hops', 'move_climbs', 'move_runs'];

function packFly(packId) {
	const p = S.data.packs.find((x) => x.id === packId);
	return { ...FLY_DEFAULTS, ...(p?.fly || {}) };
}
function packMove(packId) {
	const p = S.data.packs.find((x) => x.id === packId);
	return { ...MOVE_DEFAULTS, ...(p?.move || {}) };
}
// pet `slot`'s number setting, or null when it's its character's (-1 / unset)
function slotNum(src, k, slot) {
	const v = src.settings[slotKey(k, slot)];
	return v === '' || v == null || !Number.isFinite(Number(v)) || Number(v) < 0 ? null : Number(v);
}

// how pet `slot` flies: its own settings over its character's (the wings are always its character's)
function flyNow(src, slot) {
	const cfg = src.settings, packId = slotPackId(src, slot), pf = packFly(packId);
	const txt = (k) => String(cfg[slotKey(k, slot)] ?? '').trim().toLowerCase();
	const num = (k) => slotNum(src, k, slot);
	const mode = txt('fly');
	return {
		pf, mode, packId,
		on: mode === 'on' || (mode !== 'off' && pf.on),
		wings: pf.wings,
		color: HEX6.test(pf.color) ? pf.color : WING_COLORS[pf.wings] || '#ffffff',
		edge: HEX6.test(pf.edge) ? pf.edge : '',
		size: pf.size, flap: pf.flap,
		often: num('fly_often') != null ? num('fly_often') / 100 : pf.often,
		high: num('fly_high') != null ? num('fly_high') / 100 : pf.high,
		secs: num('fly_secs') ?? pf.secs,
		jumps: txt('fly_jumps') ? txt('fly_jumps') === 'on' : pf.jumps,
	};
}
// how pet `slot` moves on its feet: walk and run are times its character's speeds
function moveNowOf(src, slot) {
	const pm = packMove(slotPackId(src, slot)), num = (k) => slotNum(src, k, slot);
	const pct = (k, d) => (num(k) != null ? num(k) / 100 : d);
	return { walk: pct('move_walk', 1), run: pct('move_run', 1), jump: pct('move_jump', pm.jump), hops: pct('move_hops', pm.hops),
		climbs: pct('move_climbs', pm.climbs), runs: pct('move_runs', pm.runs), pm };
}
const movedOwn = (src, slot) => FLY_TEXT_KEYS.some((k) => String(src.settings[slotKey(k, slot)] ?? '').trim())
	|| [...FLY_NUM_KEYS, ...MOVE_KEYS].some((k) => slotNum(src, k, slot) != null);

const flyOftenText = (v) => (v <= 0 ? 'Only when told to' : v < 0.2 ? 'Now and then' : v < 0.45 ? 'Often' : v < 0.75 ? 'A lot' : 'Most of the time');
const flyHighText = (v) => (v < 0.25 ? 'Just off the floor' : v < 0.5 ? 'Low' : v < 0.8 ? 'High' : 'Up to the top');
const moveOftenText = (v) => (v <= 0 ? 'Never' : v < 0.45 ? 'Rarely' : v < 0.85 ? 'Less than most' : v <= 1.15 ? 'Like most pets' : v < 2 ? 'Often' : 'All the time');
const jumpHighText = (v) => (v < 0.6 ? 'Little hops' : v < 0.9 ? 'Low' : v <= 1.1 ? 'Like most pets' : v < 1.6 ? 'High' : 'Huge leaps');

// the wings' frames as the plugin draws them (/settings/api/wings): row 0 the near wing, row 1 the far one
const wingCache = new Map();
function wingStrip(f, span) {
	if (f.wings === 'none') return null;
	const own = f.wings === 'own';
	const key = own ? `own|${f.packId}|${S.packGen || 0}` : [f.wings, f.color, f.edge || 'auto', span].join('|');
	let e = wingCache.get(key);
	if (e) return e;
	e = { ready: false };
	wingCache.set(key, e);
	api('wings', own ? { style: 'own', pack: f.packId } : { style: f.wings, color: f.color.slice(1), edge: f.edge ? f.edge.slice(1) : 'auto', span })
		.then((r) => {
			if (!r.n) return;
			const bin = atob(r.rgba), px = new Uint8ClampedArray(bin.length);
			for (let i = 0; i < bin.length; i++) px[i] = bin.charCodeAt(i);
			const c = h('canvas', { width: r.w, height: r.h });
			c.getContext('2d').putImageData(new ImageData(px, r.w, r.h), 0, 0);
			Object.assign(e, r, { ready: true, canvas: c, rgba: null, flaps: r.flaps || 8 });
		})
		.catch(() => wingCache.delete(key));
	return e;
}

// pet `slot` hovering with its wings flapping, as it flies in OBS (pet-render.cpp's draw_wing)
function drawFlyingPet(c, srcName, slot, t) {
	const ctx = c.getContext('2d');
	ctx.clearRect(0, 0, c.width, c.height);
	const src = S.data?.sources?.find((s) => s.name === srcName);
	if (!src) return;
	const f = flyNow(src, slot);
	const entry = loadPackAsset(slotPackId(src, slot));
	if (!f.on || !entry?.ready) return;
	const info = entry.info, [cw, ch] = info.cell || [32, 32], feet = Number(info.feet) || 0;
	const span = Math.round(clamp(f.pf.body * f.size, 6, 140));
	const strip = wingStrip(f, span);
	const reach = strip?.ready ? Math.max(strip.fw, strip.fh) / 2 : span;
	const scale = Math.max(1, Math.floor(Math.min((c.width - 16) / (cw + reach), (c.height - 12) / (ch * 0.75 + reach * 0.9))));
	const ph = (t * WING_HZ[f.wings] * f.flap) % 1;
	const bob = -Math.cos(ph * 2 * Math.PI) * (f.wings === 'fairy' ? 0.5 : 1.3) * (ch / 32) * scale;
	const pose = info.poses?.fly || info.poses?.rise || info.poses?.crouch;
	const cells = pose?.cells?.length ? pose.cells : [info.anims.idle.cells[0]];
	const [col, row] = cells[Math.floor(t * (pose?.fps || 10)) % cells.length];
	const floorY = c.height - 8;
	const pair = !!f.pf.pair;   // a wing out to each side, both behind it (centered: they reach both ways)
	const dx = Math.round(c.width / 2 - (cw * scale) / 2 + (pair ? 0 : reach * scale * 0.25));
	const dy = Math.round(floorY - ch * scale + feet * scale - reach * scale * 0.35 - bob);
	ctx.fillStyle = 'rgba(0,0,0,0.3)';
	ctx.beginPath();
	ctx.ellipse(dx + (cw * scale) / 2, floorY, (Number(info.body?.shadow) || 6) * scale * 0.8, 3, 0, 0, Math.PI * 2);
	ctx.fill();
	const at = f.pf.at || [(Number(info.body?.head) || 0) * 0.12, (Number(info.body?.top) || 15) * 0.74];
	const left = info.faces === 'left';   // (it flies facing right here: one drawn facing left is turned round)
	const X = dx + (cw / 2 + at[0]) * scale, Y = dy + (ch - feet - at[1]) * scale;
	const fi = strip?.ready ? Math.floor(ph * strip.flaps) % strip.flaps : 0;
	const wing = (r, ox, oy, mirror = false) => {
		if (!strip?.ready) return;
		const T = Math.round(Y + oy * scale - strip.ry * scale);
		if (mirror) {   // the other side's: its root and drawing turned round about the pet's middle
			const X2 = dx + (cw / 2 - at[0]) * scale, L = Math.round(X2 - (strip.fw - strip.rx) * scale);
			ctx.save();
			ctx.translate(L + strip.fw * scale, T);
			ctx.scale(-1, 1);
			ctx.drawImage(strip.canvas, fi * strip.fw, r * strip.fh, strip.fw, strip.fh, 0, 0, strip.fw * scale, strip.fh * scale);
			ctx.restore();
			return;
		}
		ctx.drawImage(strip.canvas, fi * strip.fw, r * strip.fh, strip.fw, strip.fh,
			Math.round(X + ox * scale - strip.rx * scale), T, strip.fw * scale, strip.fh * scale);
	};
	ctx.save();
	ctx.imageSmoothingEnabled = false;
	if (pair) {
		wing(0, 0, 0);
		wing(0, 0, 0, true);
	} else wing(1, 1, -1);
	if (left) {
		ctx.save();
		ctx.translate(dx * 2 + cw * scale, 0);
		ctx.scale(-1, 1);
		ctx.drawImage(entry.canvas, col * cw, row * ch, cw, ch, dx, dy, cw * scale, ch * scale);
		ctx.restore();
	} else {
		ctx.drawImage(entry.canvas, col * cw, row * ch, cw, ch, dx, dy, cw * scale, ch * scale);
	}
	if (!pair) wing(0, 0, 0);
	ctx.restore();
}

function petLabel(src, j) {
	return String(src.settings[slotKey('name', j)] || '').trim() || packTitle(slotPackId(src, j));
}

function buildPetMoveSection(src) {
	const cfg = src.settings, nPets = clamp(Number(cfg.pets) || 1, 1, MAX_PETS);
	const i = clamp(S.moveSlot || 0, 0, nPets - 1);
	S.moveSlot = i;
	S.flyCanvases = [];
	const packId = slotPackId(src, i), name = packTitle(packId), pet = petLabel(src, i);
	const key = (k) => slotKey(k, i);
	const set = (patch, imm = true) => patchSource(src.name, Object.fromEntries(Object.entries(patch).map(([k, v]) => [key(k), v])), { immediate: imm });
	const rerender = () => renderPetContent(currentSource() || src);
	const out = [];
	out.push(h('div', { class: 'sec-head' },
		h('div', {},
			h('h2', { class: 'sec-title', text: 'Movement' }),
			h('p', { class: 'sec-sub', text: `How much ${nPets > 1 ? 'each pet' : 'your pet'} walks, jumps and flies. It starts as its character moves: change that, and its wings, in Characters.` }),
		),
		nPets > 1 ? h('div', { class: 'seg', role: 'radiogroup', 'aria-label': 'Which pet' },
			...[...Array(nPets).keys()].map((j) => h('button', {
				type: 'button', class: j === i ? 'on' : '', text: String(j + 1), title: `Pet ${j + 1}: ${petLabel(src, j)}`,
				onclick: () => { S.moveSlot = j; rerender(); },
			}))) : null,
	));

	const f = flyNow(src, i), m = moveNowOf(src, i), pf = f.pf, pm = m.pm;
	// (the hint says what its character does, once this pet's is changed)
	const hintOf = (base, d, fmt) => (n) => base + (Math.abs(n / 100 - d) < 0.005 ? '' : ` ${name}’s own: ${fmt(d)}.`);
	const head = h('div', { class: 'card-hd' },
		h('div', {}, h('h3', { text: nPets > 1 ? `Pet ${i + 1}: ${pet}` : pet }),
			h('span', { class: 'card-desc', text: movedOwn(src, i) ? `Changed for this pet. The rest moves as ${name} does.` : `Moves as ${name} does.` })),
		h('div', { class: 'inline' },
			movedOwn(src, i) ? h('button', { type: 'button', class: 'small ghost', text: `Back to ${name}’s own`, onclick: () => {
				const patch = {};
				for (const k of FLY_TEXT_KEYS) patch[k] = '';
				for (const k of [...FLY_NUM_KEYS, ...MOVE_KEYS]) patch[k] = -1;
				set(patch);
				rerender();
			} }) : null,
			h('a', { class: 'btn small ghost', href: editorUrl(packId, 'move'), text: `Edit ${name}’s movement` })));

	// on its feet
	const pctRow = (label, hint, k, v, d, min, max, step, fmt) => makeSliderRow(label, hintOf(hint, d, fmt), {
		value: Math.round(v * 100), min, max, step,
		format: (n) => fmt(n / 100),
		onChange: (n, imm) => set({ [k]: Math.abs(n / 100 - d) < 0.005 ? -1 : n }, imm),
	});
	const feet = h('div', { class: 'card' }, head, h('div', { class: 'card-body' },
		pctRow('Walking speed', `Of ${name}’s own walking speed.`, 'move_walk', m.walk, 1, 25, 300, 5, (v) => `${Math.round(v * 100)}%`),
		pctRow('Running speed', `Of ${name}’s own running speed.`, 'move_run', m.run, 1, 25, 300, 5, (v) => `${Math.round(v * 100)}%`),
		pctRow('How often it runs', 'Instead of walking, when it goes somewhere by itself.', 'move_runs', m.runs, pm.runs, 0, 300, 10, moveOftenText),
		pctRow('How high it jumps', 'Its hops, and its leaps onto things and down from them.', 'move_jump', m.jump, pm.jump, 30, 250, 5, (v) => `${jumpHighText(v)} · ${Math.round(v * 100)}%`),
		pctRow('Hops on the spot', 'A little jump now and then, for joy.', 'move_hops', m.hops, pm.hops, 0, 300, 10, moveOftenText),
		pctRow('Climbs onto things', 'Jumps up onto the chat and ledges it finds, to sit there a while.', 'move_climbs', m.climbs, pm.climbs, 0, 300, 10, moveOftenText),
	));
	out.push(feet);

	// flying
	const flyBody = h('div', { class: 'card-body' });
	flyBody.append(makeToggleRow('Flies',
		pf.on ? `${name} flies. Turn this off to keep this pet on the ground.` : `${name} doesn’t fly. Turn this on to give this pet ${name}’s ${WING_NAMES[pf.wings]}.`,
		f.on, (on) => { set({ fly: on === pf.on ? '' : on ? 'on' : 'off' }); rerender(); }));
	if (f.on) {
		const prev = h('canvas', { class: 'fly-preview', width: 300, height: 190, title: 'How it looks flying' });
		S.flyCanvases.push({ canvas: prev, src: src.name, slot: i });
		flyBody.append(h('div', { class: 'row-item fly-preview-row' },
			h('div', {}, h('div', { class: 'row-label', text: 'Wings' }),
				h('div', { class: 'row-hint' }, `${name}’s ${WING_NAMES[f.wings]}. How they look and where they attach is set in `,
					h('a', { href: editorUrl(packId, 'move'), text: 'Characters' }), '.')),
			h('div', { class: 'fly-preview-wrap' }, prev)));
		const fpct = (label, hint, k, v, d, fmt) => makeSliderRow(label, hintOf(hint, d, fmt), {
			value: Math.round(v * 100), min: 0, max: 100, step: 5,
			format: (n) => fmt(n / 100),
			onChange: (n, imm) => set({ [k]: Math.abs(n / 100 - d) < 0.005 ? -1 : n }, imm),
		});
		flyBody.append(
			fpct('How often', 'How much it takes off by itself, between its other doings.', 'fly_often', f.often, pf.often, flyOftenText),
			fpct('How high', 'How far up it goes, of the room over the floor in its box.', 'fly_high', f.high, pf.high, flyHighText),
			makeSliderRow('Each flight', (v) => 'About how long it stays up. An alert or a chat reaction brings it down at once.' +
				(Math.round(pf.secs) === v ? '' : ` ${name}’s own: about ${Math.round(pf.secs)} s.`), {
				value: Math.round(f.secs), min: 3, max: 60, step: 1,
				format: (v) => `about ${v} s`,
				onChange: (v, imm) => set({ fly_secs: Math.round(pf.secs) === v ? -1 : v }, imm),
			}),
			makeToggleRow('Flies instead of jumping', 'Hops, getting onto the chat or a ledge, and coming on and off screen are flown, wings out.',
				f.jumps, (on) => set({ fly_jumps: on === pf.jumps ? '' : on ? 'on' : 'off' })),
			h('div', { class: 'react-summary' },
				h('span', { class: 'muted small', text: 'See it now:' }),
				h('button', { type: 'button', class: 'small', text: 'Take off', onclick: () => runAction({ action: 'test', source: src.name, what: 'fly' }, { refresh: false }) })));
	}
	out.push(h('div', { class: 'card' },
		h('div', { class: 'card-hd' }, h('h3', { text: 'Flying' }), h('span', { class: 'card-desc', text: 'Its wings come out only while it flies.' })),
		flyBody));
	return out;
}

function openCharacterGallery(src, slot) {
	const pKey = slotKey('pack', slot);
	const currentId = src.settings[pKey] || '';
	const modal = $('#modal');
	const dlg = $('#dialog');
	S.galleryCanvases = [];

	const grid = h('div', { class: 'gallery' });
	for (const p of S.data.packs) {
		const c = h('canvas', { width: 140, height: 84 });
		S.galleryCanvases.push({ canvas: c, packId: p.id });
		grid.append(h('button', {
			type: 'button',
			class: 'gcard' + (p.id === currentId ? ' on' : ''),
			onclick: () => {
				patchSource(src.name, { [pKey]: p.id }, { immediate: true, refreshAfter: slot === 0 });
				closeModal();
				renderPetRail(src);
				renderPetContent(src);
			},
		},
			c,
			h('span', { class: 'gname', text: p.name }),
			h('span', { class: 'gnote', text: (p.user ? 'Your character' : 'Built-in') + (p.nsounds ? ` · ${p.nsounds} sounds` : '') }),
		));
	}

	dlg.replaceChildren(
		h('h2', { text: `Choose a character for Pet ${slot + 1}` }),
		h('p', { class: 'sub', text: 'Click a character to use it right away, or make your own in Characters.' }),
		grid,
		h('div', { class: 'actions' },
			h('button', { type: 'button', class: 'ghost', text: '+ Make a new character', onclick: () => { closeModal(); newCharacter(); } }),
			h('div', { class: 'grow' }),
			h('button', { type: 'button', text: 'Close', onclick: closeModal }),
		),
	);
	modal.hidden = false;
}

function buildPetSceneSection(src) {
	const cfg = src.settings;
	const meta = src.meta || {};
	const pics = S.data.picture_sources || [];

	const makeSourceSelect = (curVal, autoName, onChange) => {
		const sel = h('select', { onchange: () => onChange(sel.value) },
			h('option', { value: '', selected: curVal === '', text: autoName ? `Auto (${autoName})` : 'Auto (find by name)' }),
			h('option', { value: NO_SOURCE, selected: curVal === NO_SOURCE, text: 'None' }),
			...pics.map((p) => h('option', {
				value: p.name,
				selected: curVal === p.name,
				text: p.name + (p.is_obspet_chat ? ' ★ Sintools Chat' : ''),
			})),
		);
		if (curVal && curVal !== NO_SOURCE && !pics.some((p) => p.name === curVal)) {
			sel.append(h('option', { value: curVal, selected: true, text: `${curVal} (not in scene)` }));
		}
		return sel;
	};

	// Chat status callout
	let chatInfo = null;
	if (meta.chat_kind === 'ours') {
		chatInfo = h('div', { class: 'info-box ok inline' },
			h('span', { class: 'grow', text: `Using “${meta.chat_name}”. The pet can sit on it and yank messages out.` }),
			h('button', {
				type: 'button', class: 'small', text: 'Chat settings',
				onclick: () => selectSource(meta.chat_name),
			}),
		);
	} else if (meta.chat_kind === 'other') {
		chatInfo = h('div', { class: 'info-box warn inline' },
			h('span', { class: 'grow', text: `Using “${meta.chat_name}”, which isn’t a Sintools Chat. With one, the pet sits on the exact top message and rips out the real line.` }),
			h('button', {
				type: 'button', class: 'small primary', text: '+ Add Sintools Chat',
				onclick: async () => {
					const r = await runAction({ action: 'add_chat', source: src.name }, { okToast: 'Added Sintools Chat to scene' });
					if (r?.name) await refreshState();
				},
			}),
		);
	} else {
		chatInfo = h('div', { class: 'info-box inline' },
			h('span', { class: 'grow', text: 'No chat found. Add a Sintools Chat for the pet to sit on and swat.' }),
			h('button', {
				type: 'button', class: 'small primary', text: '+ Add Sintools Chat',
				onclick: async () => {
					const r = await runAction({ action: 'add_chat', source: src.name }, { okToast: 'Added Sintools Chat to scene' });
					if (r?.name) await refreshState();
				},
			}),
		);
	}

	const chatCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Chat overlay' }),
			null,
		),
		h('div', { class: 'card-body' },
			chatInfo,
			makeRow('Chat source', 'Auto picks a Sintools Chat, or a source with “chat” in its name.',
				makeSourceSelect(cfg.perch || '', meta.auto_chat, (v) => patchSource(src.name, { perch: v }, { immediate: true, refreshAfter: true })),
			),
			meta.chat_kind === 'other' ? makeToggleRow('Sit on top of this chat', 'Finds the top message from the overlay’s pixels.',
				!!cfg.perch_box, (v) => patchSource(src.name, { perch_box: v }, { immediate: true })) : null,
			meta.chat_kind === 'other' ? makeToggleRow('Yank messages from this chat', null,
				!!cfg.other_yank, (v) => patchSource(src.name, { other_yank: v }, { immediate: true })) : null,
		),
	);

	// Avoid list pills
	const avoidItems = [...(meta.avoid_items || [])];
	// the ones it may also sit on top of ("sit_on", a list beside "avoid_list")
	const sitOn = new Set((Array.isArray(cfg.sit_on) ? cfg.sit_on : []).map((x) => x?.value).filter(Boolean));
	const pillsWrap = h('div', { class: 'pills' });
	const saveAvoid = () => {
		meta.avoid_items = [...avoidItems];
		for (const n of [...sitOn]) if (!avoidItems.includes(n)) sitOn.delete(n);
		patchSource(src.name, {
			avoid_list: avoidItems.map((value) => ({ value })), avoid: '',
			sit_on: [...sitOn].map((value) => ({ value })),
		}, { immediate: true });
		renderPills();
	};
	const renderPills = () => {
		pillsWrap.replaceChildren();
		if (!avoidItems.length) {
			pillsWrap.append(h('span', { class: 'muted small', text: 'None yet: the pet walks the whole width of the canvas.' }));
			return;
		}
		for (const item of avoidItems) {
			const sitBox = h('input', {
				type: 'checkbox', checked: sitOn.has(item),
				onchange: () => {
					if (sitBox.checked) sitOn.add(item);
					else sitOn.delete(item);
					saveAvoid();
				},
			});
			pillsWrap.append(h('span', { class: 'pill' },
				h('span', { text: item }),
				h('label', { class: 'pill-opt', title: 'Lets the pet jump up, hang out and nap on top of it' }, sitBox, 'Can sit on top'),
				h('button', {
					type: 'button', title: 'Remove', text: '×',
					onclick: () => {
						const idx = avoidItems.indexOf(item);
						if (idx >= 0) avoidItems.splice(idx, 1);
						saveAvoid();
					},
				}),
			));
		}
	};
	renderPills();

	const avoidSel = h('select', {},
		h('option', { value: '', text: 'Pick a source to keep off…' }),
		...pics.map((p) => h('option', { value: p.name, text: p.name })),
	);
	const addAvoidBtn = h('button', {
		type: 'button', text: 'Add',
		onclick: () => {
			const v = avoidSel.value.trim();
			if (!v) return;
			if (!avoidItems.includes(v)) {
				avoidItems.push(v);
				saveAvoid();
			}
			avoidSel.value = '';
		},
	});

	const sceneCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Scene layout' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeSliderRow('Floor height', 'Above the bottom of the canvas.', {
				value: Number(cfg.floor ?? 24),
				min: 0, max: 300, step: 2,
				format: (v) => `${v} px`,
				onChange: (v, imm) => patchSource(src.name, { floor: v }, { immediate: imm }),
			}),
			makeRow('Alert box', 'The pet turns toward it when an alert comes in. Auto picks a source with “alert” in its name.',
				makeSourceSelect(cfg.alert || '', meta.auto_alert, (v) => patchSource(src.name, { alert: v }, { immediate: true, refreshAfter: true })),
			),
			makeRow('Sources to keep off', 'The pet walks around these, like your webcam or goals. Tick “Can sit on top” to let it jump up there now and then to look around or nap. It hops down for alerts and chat.',
				h('div', { style: { width: '100%' } },
					h('div', { class: 'inline-stretch' }, avoidSel, addAvoidBtn),
					pillsWrap,
				), 'stack',
			),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Chat & Scene' }),
				null,
			),
			h('button', {
				type: 'button', class: 'small', text: 'Fit pet to screen',
				onclick: () => runAction({ action: 'fit_to_screen', source: src.name }, { okToast: 'Fitted to screen' }),
			}),
		),
		chatCard,
		sceneCard,
		buildScreenMirrorCard(),
	];
}

// "On your screen too": your stream's own pets and Sintools Chat over your game, where they are on
// stream, for your eyes only (src/sintools-chat/mirror.cpp). One setting for all of OBS, not this
// source's: Sintools runs it when it's installed, and both settings pages work the same switches.
//   GET  /settings/api/screenmirror           its state
//   POST /settings/api/screenmirror  {...}    a patch: on, pets, chat, alerts, screen, petsFps, chatFps, alertsFps
// (Alerts: Sintools Alerts, so only with Sintools installed: hasAlerts.)
let mirrorTimer = 0;
function buildScreenMirrorCard() {
	let m = null;
	let busy = false;
	const hint = (text) => h('div', { class: 'row-hint', text });
	const toggle = (label, onChange) => {
		const input = h('input', { type: 'checkbox', 'aria-label': label, onchange: () => onChange(input.checked) });
		return [input, h('label', { class: 'toggle' }, input, h('span', { class: 'toggle-track' }))];
	};
	const row = (label, hintEl, ctrl) => h('div', { class: 'row-item toggle-row' },
		h('div', {}, h('div', { class: 'row-label', text: label }), hintEl),
		h('div', { class: 'row-ctrl' }, ctrl));
	const petsHint = hint('');
	const chatHint = hint('');
	const alertsHint = hint('');
	const onHint = hint('');
	const [petsIn, petsSw] = toggle('Pets on your screen', (v) => change({ pets: v }));
	const [chatIn, chatSw] = toggle('Chat on your screen', (v) => change({ chat: v }));
	const [alertsIn, alertsSw] = toggle('Alerts on your screen', (v) => change({ alerts: v }));
	const alertsRow = row('Alerts', alertsHint, alertsSw);
	const [onIn, onSw] = toggle('Showing on your screen', (v) => change({ on: v }));
	const screenSel = h('select', { 'aria-label': 'Screen to show them on', onchange: () => change({ screen: screenSel.value }) });
	const onRow = row('Showing', onHint, onSw);
	// a frame rate each (OBS's own rate is the most either gets: higher ones say so)
	const fpsRow = (label, key, what) => {
		const sel = h('select', { 'aria-label': `${label} on your screen`, onchange: () => change({ [key]: Number(sel.value) }) });
		const hintEl = hint('');
		const el = h('div', { class: 'row-item' }, h('div', {}, h('div', { class: 'row-label', text: label }), hintEl),
			h('div', { class: 'row-ctrl' }, sel));
		let built = '';
		const paintFps = () => {
			const list = m.fpsChoices || [60, 30, 20, 15, 10];
			const obs = m.obsFps || 0;
			const k = JSON.stringify([list, obs]);
			if (k !== built) {
				built = k;
				sel.replaceChildren(...list.map((f) => h('option', { value: String(f), text: obs && f > obs ? `${f} fps (OBS runs at ${obs})` : `${f} fps` })));
			}
			if (document.activeElement !== sel) sel.value = String(m[key]);
			hintEl.textContent = obs && m[key] > obs
				? `OBS itself runs at ${obs} fps, so your ${what} get ${obs} here too.`
				: `How often your ${what} are drawn again on your screen. Lower is lighter on a slow PC.`;
		};
		return { el, paintFps };
	};
	const petsFps = fpsRow('Pets frame rate', 'petsFps', 'pets');
	const chatFps = fpsRow('Chat frame rate', 'chatFps', 'chat lines');
	const alertsFps = fpsRow('Alerts frame rate', 'alertsFps', 'alerts');
	const screenRow = h('div', { class: 'row-item' },
		h('div', {}, h('div', { class: 'row-label', text: 'Screen' }),
			hint('Your canvas is fitted to it, centred, so they sit where they do on stream.')),
		h('div', { class: 'row-ctrl' }, screenSel));
	const note = h('div', { class: 'row-hint', style: { padding: '0 0 6px' } });
	const card = h('div', { class: 'card' },
		h('div', { class: 'card-hd' }, h('h3', { text: 'On your screen too' }), null),
		h('div', { class: 'card-body' },
			hint('Your stream’s own pets and chat over your game, where they are on stream: the same ones your viewers see, doing the same thing at the same moment. Clicks go through them, and your stream never shows them twice: they’re left out of every capture.'),
			note,
			row('Pets', petsHint, petsSw),
			row('Chat', chatHint, chatSw),
			alertsRow,
			petsFps.el,
			chatFps.el,
			alertsFps.el,
			onRow,
			screenRow,
		),
	);
	let screensKey = '';
	const count = (n, one, many) => `${n} ${n === 1 ? one : many}`;
	const paint = () => {
		if (!m || m.status === 'busy') return;
		petsIn.checked = !!m.pets;
		chatIn.checked = !!m.chat;
		alertsIn.checked = !!m.alerts;
		onIn.checked = !!m.on;
		const live = m.status === 'on' || m.status === 'empty';
		const f = m.found || {};
		petsHint.textContent = !m.pets ? 'Your pets in the scene you’re live on.'
			: !live ? 'On.'
			: f.pets ? `On: ${count(f.pets, 'pet source', 'pet sources')} in your live scene.`
			: 'On, but your live scene has no OBSPETS source.';
		chatHint.textContent = !m.chat ? 'Every Sintools Chat in the scene you’re live on, in its look.'
			: !live ? 'On.'
			: f.chat ? `On: ${count(f.chat, 'chat', 'chats')} in your live scene.`
			: 'On, but your live scene has no Sintools Chat.';
		alertsRow.hidden = !m.hasAlerts && !m.alerts;
		alertsHint.textContent = !m.alerts ? 'Every Sintools Alerts in the scene you’re live on. Only the picture: the sound plays once.'
			: !live ? 'On.'
			: f.alerts ? `On: ${count(f.alerts, 'alerts source', 'alerts sources')} in your live scene.`
			: 'On, but your live scene has no Sintools Alerts.';
		const hotkey = m.runs === 'sintools' ? 'Sintools: show or hide your pets, chat and alerts on your screen'
			: 'OBSPETS: show or hide your pets and chat on your screen';
		onHint.textContent = m.status === 'failed'
			? (m.oldWindows ? 'Windows wouldn’t leave them out of captures, so they stay hidden (your stream would show them twice). It needs Windows 10 version 2004 or newer.'
				: `Windows wouldn’t leave them out of captures (error ${m.error || '?'}), so they stay hidden (your stream would show them twice).`)
			: !m.on ? `Hidden. A hotkey can show them mid-game: OBS Settings → Hotkeys → ${hotkey}.`
			: `Over your game. Hotkey to hide them: OBS Settings → Hotkeys → ${hotkey}.`;
		note.textContent = m.runs === 'sintools' ? 'Sintools draws these, so its settings page has the same switches.' : '';
		onRow.hidden = screenRow.hidden = !m.pets && !m.chat && !m.alerts;
		petsFps.el.hidden = !m.pets;
		chatFps.el.hidden = !m.chat;
		alertsFps.el.hidden = !m.alerts;
		if (m.pets) petsFps.paintFps();
		if (m.chat) chatFps.paintFps();
		if (m.alerts) alertsFps.paintFps();
		const list = m.screens || [];
		const key = JSON.stringify([list, m.screen]);
		if (key !== screensKey && document.activeElement !== screenSel) {
			screensKey = key;
			screenSel.replaceChildren(h('option', { value: '', text: 'Your main screen' }),
				...list.map((x) => h('option', { value: x.id, text: x.label })));
			if (m.screen && !list.some((x) => x.id === m.screen)) {
				screenSel.append(h('option', { value: m.screen, text: 'A screen that isn’t plugged in (main screen for now)' }));
			}
			screenSel.value = m.screen || '';
		}
	};
	async function change(patch) {
		busy = true;
		try {
			m = (await api('screenmirror', {}, {
				method: 'POST', body: JSON.stringify(patch), headers: { 'Content-Type': 'application/json' },
			})).mirror;
		} catch (e) {
			toast('Couldn’t change it: ' + e.message, 'err');
		}
		busy = false;
		paint();
	}
	async function refresh() {
		if (!card.isConnected) {   // (the page moved on: this card is gone)
			clearInterval(mirrorTimer);
			mirrorTimer = 0;
			return;
		}
		if (busy || document.hidden) return;
		try {
			m = (await api('screenmirror')).mirror;
			paint();
		} catch { /* OBS closing: the page says so */ }
	}
	onRow.hidden = screenRow.hidden = petsFps.el.hidden = chatFps.el.hidden = alertsFps.el.hidden = alertsRow.hidden = true;
	clearInterval(mirrorTimer);
	mirrorTimer = setInterval(refresh, 3000);
	setTimeout(refresh, 0);
	return card;
}

const REWARD_WORDS = {
	there: 'reward is set up',
	made: 'reward created',
	missing: 'no reward with this title yet',
	checking: 'checking…',
	not_allowed: 'channel points need Affiliate or Partner',
	failed: 'couldn’t check the reward',
	unknown: 'not checked yet',
};
const rewardWords = (state, msg) => (state === 'failed' && msg) || REWARD_WORDS[state] || msg || state;

// The channel-point rewards a pet answers to: "pet" pets it, "toy" gives it a ball to play with, and
// the stunt "spin" (its 3D self spins to a chant). Each one's settings key, default title, and the
// title it has now (with {name} filled in). REWARD_KINDS in src/hub.hpp has the same list.
const REWARD_KINDS = {
	pet: { key: 'reward', def: 'Pet {name}', costKey: 'reward_cost', costDef: 100, now: 'reward_now', what: 'Pet reward', color: '#C42A1F', file: 'obspets-pet-reward' },
	toy: { key: 'toy_reward', def: 'Give {name} a ball', costKey: 'toy_reward_cost', costDef: 250, now: 'toy_reward_now', what: 'Ball reward', color: '#2E7FD0', file: 'obspets-ball-reward' },
	spin: { key: 'spin_reward', def: '{name} goes OIIA', costKey: 'spin_reward_cost', costDef: 300, now: 'spin_reward_now', what: 'Spin reward', color: '#7E3FD0', file: 'obspets-spin-reward' },
};

// The stunt's picture, drawn by hand on the same 16 x 16 grid: a letter per pixel, its color below
// ("." is clear). spin: a cube spinning.
const REWARD_ART = {
	spin: {
		rows: [
			'',
			'......####',
			'....##TTTT##',
			'..##TTTTTTTT##',
			'..#LL##TTT##RR#',
			'..#LLLL###RRRR#',
			'..#LLLLL#RRRRR#',
			'..#LLLLL#RRRRR#',
			'..#LLLLL#RRRRR#',
			'..#LLLLL#RRRRR#',
			'..##LLLL#RRRR##',
			'....##LL#RR##',
			'......###',
			'.A..........A',
			'.AA........AA',
			'..AAAAAAAAAA',
		],
		colors: { '#': '#29121A', T: '#F2E6FF', L: '#B98AF0', R: '#7E4CC2', A: '#FAD657' },
	},
};

// One reward's state on Twitch and Kick, with Create it (where it's missing) and Check again.
// `long`: the reward's name in front (the Account page, where both are listed).
function rewardStatusBox(src, kind, long = false) {
	const acct = S.data.account;
	if (!acct.signed_in || !(acct.login || acct.kick_login)) return null;
	const r = acct.rewards?.[kind] || {};
	const tw = r.twitch || 'unknown', kk = r.kick || 'unknown';
	const parts = [];
	if (acct.login) parts.push(`Twitch: ${rewardWords(tw, r.twitch_msg)}`);
	if (acct.kick_login) parts.push(`Kick: ${rewardWords(kk, r.kick_msg)}`);
	const needsMake = (acct.login && tw === 'missing') || (acct.kick_login && kk === 'missing');
	const isOk = (!acct.login || tw === 'there' || tw === 'made') && (!acct.kick_login || kk === 'there' || kk === 'made');
	const K = REWARD_KINDS[kind];
	const title = r.title || src.meta?.[K.now] || '';
	return h('div', { class: 'info-box inline ' + (isOk ? 'ok' : needsMake ? 'warn' : ''), style: long ? { marginTop: '12px' } : null },
		h('span', { class: 'grow', text: (long ? `${K.what}${title ? ` “${title}”` : ''}:  ` : '') + parts.join('  ·  ') }),
		needsMake ? h('button', {
			type: 'button', class: 'small primary', text: 'Create it',
			onclick: () => runAction({ action: 'make_reward', source: src.name, kind }, { okToast: 'Creating the reward…' }),
		}) : null,
		h('button', {
			type: 'button', class: 'small ghost', text: 'Check again',
			title: 'Asks Twitch and Kick again whether the reward is there, say after you renamed or deleted it there.',
			onclick: () => runAction({ action: 'check_reward', source: src.name, kind }),
		}),
	);
}

// OBSPETS's own picture for each reward, as pixel art like the pet's: the ball it plays with (its
// colors are draw_ball's in pet-render.cpp) and a paw for petting. In each size Twitch asks for, on
// clear, so the reward's background color shows round it.
const REWARD_PIC_SIZES = [28, 56, 112];
const rewardPics = {};
function rewardPic(kind, size = 112) {
	const id = kind + size;
	if (rewardPics[id]) return rewardPics[id];
	const N = 16, u = (size * 6) / 112, off = size / 14;   // a 16 x 16 grid filling 6/7 of it (at 28 px, pixels 1 and 2 px wide in turn)
	const px = (v) => Math.round(off + v * u);
	const c = document.createElement('canvas');
	c.width = c.height = size;
	const x = c.getContext('2d');
	const ell = (cx, cy, rx, ry) => (i, j) => ((i + 0.5 - cx) / rx) ** 2 + ((j + 0.5 - cy) / ry) ** 2 <= 1;
	const draw = (i, j, col) => { x.fillStyle = col; x.fillRect(px(i), px(j), px(i + 1) - px(i), px(j + 1) - px(j)); };
	if (kind === 'toy') {   // the outline is its own edge, as in draw_ball
		const R = 7, a = 0.55, ca = Math.cos(a), sn = Math.sin(a), inside = ell(8, 8, R, R);
		for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
			if (!inside(i, j)) continue;
			const dx = i + 0.5 - 8, dy = j + 0.5 - 8;
			const shade = dx + dy > R * 0.5, band = Math.abs(dx * sn - dy * ca) <= R * 0.2;
			draw(i, j, !inside(i - 1, j) || !inside(i + 1, j) || !inside(i, j - 1) || !inside(i, j + 1) ? '#29121A'
				: (dx + R * 0.38) ** 2 + (dy + R * 0.38) ** 2 < R * R * 0.05 ? '#FFBDA3'   // the shine
				: band ? (shade ? '#D69E38' : '#FAD657') : (shade ? '#AD292E' : '#E3453D'));
		}
	} else if (REWARD_ART[kind]) {
		const art = REWARD_ART[kind];
		for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
			const c = art.rows[j]?.[i];
			if (c && c !== '.') draw(i, j, art.colors[c]);
		}
	} else {   // a paw, by hand: four toes and a pad, outlined round the outside
		const PAW = [
			'', '',
			'.....##..##',
			'....###..###',
			'....###..###',
			'.##..##..##..##',
			'.###........###',
			'.###........###',
			'..##..####..##',
			'.....######',
			'....########',
			'....########',
			'....########',
			'.....######',
		];
		const inside = (i, j) => PAW[j]?.[i] === '#';
		for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) {
			if (inside(i, j)) draw(i, j, inside(i + 1, j) && inside(i, j + 1) ? '#FFF4E6' : '#E6CDB5');   // shaded on its lower right edges
			else if (inside(i - 1, j) || inside(i + 1, j) || inside(i, j - 1) || inside(i, j + 1)) draw(i, j, '#29121A');
		}
	}
	return (rewardPics[id] = c.toDataURL('image/png'));
}

// Saves the picture in every size Twitch asks for, one file each (the browser may ask once to allow several).
function saveRewardPics(kind) {
	REWARD_PIC_SIZES.forEach((n, i) => setTimeout(() => {
		h('a', { href: rewardPic(kind, n), download: `${REWARD_KINDS[kind].file}-${n}.png` }).click();
	}, i * 300));
}

// A reward's picture: the one it has on Twitch now, and OBSPETS's own to upload there. Twitch only
// takes a reward's picture from its dashboard (its API can't set one), so: save it, then upload it.
function rewardPicRow(src, kind) {
	const acct = S.data.account, K = REWARD_KINDS[kind];
	const r = acct.rewards?.[kind] || {};
	const onTwitch = acct.signed_in && acct.login && (r.twitch === 'there' || r.twitch === 'made');
	const tile = (img, color, label, pixel = false) => h('figure', { class: 'reward-pic' },
		h('div', { class: 'reward-pic-bg', style: { background: color || K.color } },
			img ? h('img', { src: img, alt: label, width: 56, height: 56, class: pixel ? 'pixel' : null, referrerpolicy: 'no-referrer' }) : null),
		h('figcaption', { text: label }));
	const tiles = [];
	if (onTwitch && r.twitch_img) tiles.push(tile(r.twitch_img, r.twitch_color, r.twitch_custom ? 'On Twitch now' : 'On Twitch now (its default)'));
	tiles.push(tile(rewardPic(kind), r.twitch_color, 'OBSPETS default', true));
	const dash = acct.login ? `https://dashboard.twitch.tv/u/${encodeURIComponent(acct.login)}/viewer-rewards/channel-points/rewards` : '';
	return makeRow(`${K.what} picture`,
		'Twitch only lets you set a reward’s picture on its own site, in three sizes. Save this one in all three, then upload each size to the reward there.',
		h('div', { class: 'reward-pics' },
			...tiles,
			h('div', { class: 'reward-pic-acts' },
				h('button', { type: 'button', class: 'small ghost', text: 'Save all 3 sizes',
					title: 'Saves 28 × 28, 56 × 56 and 112 × 112: the three sizes Twitch asks for', onclick: () => saveRewardPics(kind) }),
				h('div', { class: 'reward-pic-one muted' }, 'Or one: ', ...REWARD_PIC_SIZES.flatMap((n, i) => [i ? ' · ' : '',
					h('a', { href: rewardPic(kind, n), download: `${K.file}-${n}.png`, text: `${n}` })])),
				dash ? h('a', { class: 'btn small ghost', href: dash, target: '_blank', rel: 'noopener', text: 'Open on Twitch' }) : null,
			)));
}

// A reward's title box, with what it reads as right now ({name} filled in).
function rewardTitleRow(src, kind, label, hint) {
	const cfg = src.settings;
	const K = REWARD_KINDS[kind];
	const effName = slotPetName(src, 0);
	const live = (v) => 'Live title: ' + (v || '').replaceAll('{name}', effName);
	const input = h('input', {
		type: 'text',
		value: cfg[K.key] ?? K.def,
		placeholder: K.def,
		maxlength: 60,
		oninput: () => {
			preview.textContent = live(input.value);
			patchSource(src.name, { [K.key]: input.value });
		},
		onchange: () => patchSource(src.name, { [K.key]: input.value }, { immediate: true, refreshAfter: true }),
	});
	const preview = h('div', { class: 'row-hint', text: live(cfg[K.key] ?? K.def) });
	return makeRow(label, hint, h('div', { style: { width: '100%' } }, input, preview));
}

// A reward's price in channel points: anything from 1 (the least Twitch takes) up. Used when OBSPETS
// makes the reward, and set on it right away when it's already there. Shows the price it has on
// Twitch (or Kick) now, when that's known.
const REWARD_COST_MIN = 1, REWARD_COST_MAX = 2147483647;
function rewardCostRow(src, kind, label) {
	const cfg = src.settings, K = REWARD_KINDS[kind];
	const r = S.data.account?.rewards?.[kind] || {};
	const live = Number(r.twitch_cost) || Number(r.kick_cost) || 0;
	const value = live || Number(cfg[K.costKey] ?? K.costDef) || K.costDef;
	const input = h('input', {
		type: 'number', min: REWARD_COST_MIN, max: REWARD_COST_MAX, step: 1, value, style: { width: '110px' },
		onchange: () => {
			let n = Math.round(Number(input.value));
			if (!Number.isFinite(n)) n = K.costDef;
			n = Math.min(REWARD_COST_MAX, Math.max(REWARD_COST_MIN, n));
			input.value = n;
			patchSource(src.name, { [K.costKey]: n }, { immediate: true, refreshAfter: true });
		},
	});
	return makeRow(label, `Channel points. As low as 1. Default ${K.costDef}.`,
		h('div', { style: { display: 'flex', alignItems: 'center', gap: '8px' } }, input, h('span', { class: 'muted', text: 'points' })));
}

const TOY_SECS = [20, 30, 45, 60, 90, 120, 180, 300];

// A stunt reward's rows: its title, price, picture and whether it's there on Twitch and Kick.
function stuntRows(src, kind, what, hint) {
	return [
		rewardTitleRow(src, kind, `${what} title`, hint),
		rewardCostRow(src, kind, `${what} price`),
		rewardPicRow(src, kind),
		rewardStatusBox(src, kind),
	];
}

// which frame becomes its 3D self belongs to the character: a link to that slot in Characters
function spinFrameRow(src) {
	const n = clamp(Number(src.settings.pets) || 1, 1, MAX_PETS);
	const ids = [...new Set(Array.from({ length: n }, (_, i) => slotPackId(src, i)).filter(Boolean))];
	if (!ids.length) return null;
	const name = (id) => S.data?.packs?.find((p) => p.id === id)?.name || id;
	return makeRow('Spin frame',
		'The frame its 3D model is made from belongs to the character. Pick it in Characters → Animations → Spin reward. Unset, it uses the first idle frame. A side-on frame (a walk frame, say) spins best.',
		h('div', { class: 'row-btns' }, ...ids.map((id) => h('a', {
			class: 'btn small ghost',
			href: editorUrl(id, 'spin'),
			title: 'Open its spin frame in Characters',
			text: ids.length > 1 ? `${name(id)}’s spin frame` : 'Edit spin frame',
		}))));
}

function buildPetReactionsSection(src) {
	const cfg = src.settings;
	const acct = S.data.account;

	const alertsCard = h('div', { class: 'card' + (cfg.reactions === false ? ' is-off' : '') },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Alerts & channel points' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeToggleRow('Follows, subs, bits & raids',
				acct.yt_login ? 'On YouTube: new subscribers, members, gifted memberships, Super Chats and Jewels. YouTube has no channel points, so the rewards below are on Twitch and Kick only.' : null,
				cfg.twitch_alerts !== false, (v) => patchSource(src.name, { twitch_alerts: v }, { immediate: true })),
			rewardTitleRow(src, 'pet', 'Pet reward title', 'A viewer pets it: hearts, a purr and their name.'),
			rewardCostRow(src, 'pet', 'Pet reward price'),
			rewardPicRow(src, 'pet'),
			rewardStatusBox(src, 'pet'),
			rewardTitleRow(src, 'toy', 'Ball reward title', 'A viewer throws it a ball. It plays with it between everything else it does, then knocks it away.'),
			rewardCostRow(src, 'toy', 'Ball reward price'),
			(() => {
				const secs = Number(cfg.toy_secs ?? 60);
				const stops = TOY_SECS.includes(secs) ? TOY_SECS : TOY_SECS.concat(secs).sort((a, b) => a - b);
				return makeSliderRow('Plays with the ball for', null, {
					value: Math.max(0, stops.indexOf(secs)), min: 0, max: stops.length - 1, step: 1,
					format: (i) => gapText(stops[i]),
					onChange: (i, imm) => patchSource(src.name, { toy_secs: stops[i] }, { immediate: imm }),
				});
			})(),
			rewardPicRow(src, 'toy'),
			rewardStatusBox(src, 'toy'),
			...stuntRows(src, 'spin', 'Spin reward',
				'It turns into a 3D model of itself and spins to the “OIIA” chant, then comes out of it dizzy. Another redeem while it spins keeps it going.'),
			spinFrameRow(src),
			makeToggleRow('Hide legs in 3D', 'When it spins, its legs are left off and it sinks onto its belly like a loaf. Off: its legs stand out at its sides.',
				cfg.hide_legs !== false, (v) => patchSource(src.name, { hide_legs: v }, { immediate: true })),
		),
	);

	const ignoreInput = h('textarea', {
		rows: 2,
		value: cfg.ignore ?? S.data.default_bots ?? '',
		placeholder: 'nightbot, streamelements, fossabot…',
		oninput: () => patchSource(src.name, { ignore: ignoreInput.value }),
	});

	const aiCard = h('div', { class: 'card' + (cfg.reactions === false ? ' is-off' : '') },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Chat' }),
			acct.mood_note ? h('span', { class: 'card-desc', text: acct.mood_note }) : null,
		),
		h('div', { class: 'card-body' },
			makeToggleRow('React to chat', 'Each chat check also picks a reaction, and rates the moment small, clear or big.',
				cfg.moods !== false, (v) => patchSource(src.name, { moods: v }, { immediate: true })),
			(() => {   // which chat reactions are heard: mood-pace.hpp (the pet acts every one out)
				const every = Number(cfg.chat_sound_every ?? 20);
				const stops = CHAT_SOUND_EVERY.includes(every) ? CHAT_SOUND_EVERY : CHAT_SOUND_EVERY.concat(every).sort((a, b) => a - b);
				const row = makeSliderRow('Sounds from chat reactions at most every',
					(i) => stops[i] === 0
						? 'Every chat reaction makes its sound.'
						: `When it keeps reacting, small moments stay quiet for ${gapText(2 * stops[i])} after the last sound, clear ones for ${gapText(stops[i])}. Big moments, alerts and channel points always play.`, {
					value: Math.max(0, stops.indexOf(every)), min: 0, max: stops.length - 1, step: 1,
					format: (i) => stops[i] === 0 ? 'Always' : gapText(stops[i]),
					onChange: (i, imm) => patchSource(src.name, { chat_sound_every: stops[i] }, { immediate: imm }),
				});
				return row;
			})(),
			makeRow('Ignore these chatters', 'Comma-separated, usually bots.',
				h('div', { style: { width: '100%' } },
					ignoreInput,
					h('div', { class: 'inline', style: { marginTop: '6px', justifyContent: 'flex-end' } },
						h('button', {
							type: 'button', class: 'small ghost', text: 'Restore default bots',
							onclick: () => {
								ignoreInput.value = S.data.default_bots || '';
								patchSource(src.name, { ignore: ignoreInput.value }, { immediate: true });
							},
						}),
					),
				), 'stack',
			),
			(() => {   // the account's credit, and the chat tester
				const box = creditInfoBox(acct);
				box.insertBefore(h('button', {
					type: 'button', class: 'small ghost', text: 'Test chat',
					onclick: () => { S.section = 'try'; renderPetRail(src); renderPetContent(src); },
				}), box.children[1] || null);
				return box;
			})(),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Reactions & AI' }),
				null,
			),
		),
		h('div', { class: 'card' }, h('div', { class: 'card-body' },
			makeToggleRow('Reactions', 'Off: the pet ignores alerts, channel points and chat.',
				cfg.reactions !== false, (v) => patchSource(src.name, { reactions: v }, { immediate: true, refreshAfter: true })),
		)),
		alertsCard,
		acct.signed_in ? buildAccountChatCard(acct) : null,
		aiCard,
	];
}

// ------------------------------------------------------------------ raids

// What a raid does: the source's "raid_*" settings (RaidRules in src/pet.hpp, read in
// PetSource::update). Keep the defaults here in step with PetSource::defaults.
const RAID_DEFAULTS = {
	raid_min: 1, raid_big: 10, raid_huge: 50, raid_style: 'party', raid_all: true, raid_label: true,
	raid_text: '{raider} is raiding with {viewers}!', raid_confetti: true, raid_guests: true, raid_per: 5,
	raid_max: 8, raid_stay: 25, raid_from: 'random', raid_packs: '', raid_side: 'both', raid_guest_sounds: false,
};
const RAID_MAX_GUESTS = 16;
const RAID_STYLES = [
	['party', 'Welcome party', 'Laps, then hops with hearts. Bigger raids get more of both.'],
	['zoomies', 'Zoomies', 'Tears back and forth across the floor, then a big hop.'],
	['guard', 'Guard pet', 'Startled at first, then it sees they’re friends.'],
	['chill', 'Chill', 'Looks over and sends hearts. No running.'],
];
const raidSetting = (cfg, k) => cfg[k] ?? RAID_DEFAULTS[k];

// the label as the plugin fills it in (raid_fill in src/pet.cpp)
function raidText(t, n, raider) {
	return t.replaceAll('{viewers}', `${n} viewer${n === 1 ? '' : 's'}`).replaceAll('{n}', String(n)).replaceAll('{raider}', raider);
}

// A raid of each size this source tells apart, for the test buttons: small (none when every raid
// it reacts to is big already), big and huge.
function raidTries(cfg) {
	const min = Number(raidSetting(cfg, 'raid_min')), big = Number(raidSetting(cfg, 'raid_big')), huge = Number(raidSetting(cfg, 'raid_huge'));
	return {
		small: min < big ? Math.max(min, Math.min(8, big - 1)) : null,
		big: Math.max(big, min),
		huge: Math.max(huge, min),
	};
}

function buildPetRaidsSection(src) {
	const cfg = src.settings;
	const R = (k) => raidSetting(cfg, k);
	const save = (patch, now = false) => patchSource(src.name, patch, { immediate: now });
	const rerender = () => renderPetContent(src);
	const nPets = clamp(Number(cfg.pets) || 1, 1, MAX_PETS);
	const tries = raidTries(cfg);

	// alerts off, or no pet reacts to raids: say so up top
	const notes = [];
	if (cfg.reactions === false || cfg.twitch_alerts === false)
		notes.push(h('div', { class: 'info-box inline warn' },
			h('span', { class: 'grow', text: 'Alerts are off, so raids are ignored. The buttons below still work.' }),
			h('button', { type: 'button', class: 'small ghost', text: 'Reactions & AI', onclick: () => { S.section = 'reactions'; renderPetRail(src); rerender(); } }),
		));
	else if (Array.from({ length: nPets }, (_, i) => cfg[doKey('raid', i)] === false).every(Boolean))
		notes.push(h('div', { class: 'info-box inline warn' },
			h('span', { class: 'grow', text: nPets > 1 ? 'None of your pets reacts to raids. Visitors still come.' : 'Your pet doesn’t react to raids. Visitors still come.' }),
			h('button', { type: 'button', class: 'small ghost', text: 'Pets', onclick: () => { S.section = 'pets'; renderPetRail(src); rerender(); } }),
		));

	// --- try it, at each size this source tells apart
	const tryBtn = (n, label) => {
		const b = h('button', {
			type: 'button', class: 'test-btn', text: `${label} · ${n.toLocaleString()}`,
			onclick: () => {
				b.classList.add('fired');
				setTimeout(() => b.classList.remove('fired'), 500);
				runAction({ action: 'test', source: src.name, what: `raid:${Math.min(n, 99999)}` }, { refresh: false });
			},
		});
		return b;
	};
	const tryRow = h('div', { class: 'test-grid raid-tries' },
		tries.small != null ? tryBtn(tries.small, 'Small raid') : null, tryBtn(tries.big, 'Big raid'), tryBtn(tries.huge, 'Huge raid'));

	// --- the welcome
	const styleNow = R('raid_style');
	const styleHint = h('div', { class: 'row-hint', text: (RAID_STYLES.find((s) => s[0] === styleNow) || RAID_STYLES[0])[2] });
	const styleRow = makeSegRow('Style', null, RAID_STYLES.map(([v, label]) => [v, label]), styleNow, (v) => {
		styleHint.textContent = RAID_STYLES.find((s) => s[0] === v)[2];
		save({ raid_style: v }, true);
	});
	styleRow.querySelector('.row-label').after(styleHint);

	const labelOn = R('raid_label') !== false;
	const preview = h('div', { class: 'row-hint' });
	const textIn = h('input', {
		type: 'text', maxlength: 160, value: R('raid_text'), placeholder: RAID_DEFAULTS.raid_text,
		oninput: () => { showPreview(); save({ raid_text: textIn.value }); },
		onchange: () => save({ raid_text: textIn.value }, true),
	});
	const showPreview = () => {
		const t = textIn.value || '';
		preview.textContent = t ? raidText(t, 25, 'inkwell') : 'Empty: no label.';
	};
	showPreview();
	const textRow = makeRow('Label text', '{raider} is who raided, {viewers} is “25 viewers”, {n} is just “25”.',
		h('div', { style: { width: '100%' } }, textIn, preview), 'stack');
	textRow.hidden = !labelOn;

	const welcomeCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' }, h('h3', { text: 'The welcome' })),
		h('div', { class: 'card-body' },
			styleRow,
			nPets > 1 ? makeToggleRow('Every pet on screen reacts', 'Off: only the pet whose turn it is.',
				R('raid_all') !== false, (v) => save({ raid_all: v }, true)) : null,
			makeToggleRow('Name the raider', 'A banner over the party, in the Name Label’s font.', labelOn, (v) => {
				textRow.hidden = !v;
				save({ raid_label: v }, true);
			}),
			textRow,
			makeToggleRow('Confetti', 'With a popper sound.', R('raid_confetti') !== false, (v) => save({ raid_confetti: v }, true)),
		),
	);

	// --- sizes (log sliders: the small numbers are where the choices are)
	const viewersFmt = (v) => `${v.toLocaleString()} viewer${v === 1 ? '' : 's'}`;
	const intParse = (t) => Number(String(t).replace(/[^0-9]/g, ''));
	const sizeCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' }, h('h3', { text: 'Raid sizes' })),
		h('div', { class: 'card-body' },
			makeSliderRow('Smallest raid', 'Smaller ones are ignored.', {
				value: Number(R('raid_min')), min: 1, max: 100, log: true, parse: intParse,
				format: (v) => (v <= 1 ? 'Any size' : viewersFmt(v)),
				onChange: (v, done) => { save({ raid_min: v }, done); if (done) rerender(); },   // (the buttons count with it)
			}),
			makeSliderRow('Big raid from', 'A longer welcome, and a second confetti pop.', {
				value: Number(R('raid_big')), min: 2, max: 1000, log: true, format: viewersFmt, parse: intParse,
				onChange: (v, done) => {
					const patch = { raid_big: v };
					if (v >= Number(R('raid_huge'))) patch.raid_huge = v + 1;   // (huge stays above big)
					save(patch, done);
					if (done) rerender();   // (Huge may have moved with it, and the buttons count with both)
				},
			}),
			makeSliderRow('Huge raid from', 'Confetti rains down the whole screen.', {
				value: Number(R('raid_huge')), min: 3, max: 5000, log: true, format: viewersFmt, parse: intParse,
				onChange: (v, done) => {
					const patch = { raid_huge: v };
					if (v <= Number(R('raid_big'))) patch.raid_big = Math.max(2, v - 1);
					save(patch, done);
					if (done) rerender();
				},
			}),
		),
	);

	// --- visitors
	const guestsOn = R('raid_guests') !== false;
	const comes = (n, p, m) => Math.min(m, Math.ceil(n / p));
	const perHint = (p) => `A raid of 10 brings ${comes(10, p, Number(R('raid_max')))}, a raid of 50 brings ${comes(50, p, Number(R('raid_max')))}.`;
	const perRow = makeSliderRow('One visitor for every', perHint, {
		value: Number(R('raid_per')), min: 1, max: 50, format: viewersFmt, parse: intParse,
		onChange: (v, done) => save({ raid_per: v }, done),
	});

	const from = R('raid_from');
	let fromPicked = from;
	const picked = new Set(String(R('raid_packs')).split(',').map((s) => s.trim()).filter(Boolean));
	const packs = (S.data.packs || []).filter((p) => p.ok !== false);
	const pickNote = h('div', { class: 'row-hint', hidden: picked.size > 0, text: 'Until you pick one, any character comes.' });
	const pickBox = h('div', { class: 'react-chips pick-chips' },
		...packs.map((p) => {
			const b = h('button', {
				type: 'button', class: 'rchip' + (picked.has(p.id) ? ' on' : ''), text: p.name,
				onclick: () => {
					if (picked.has(p.id)) picked.delete(p.id); else picked.add(p.id);
					b.classList.toggle('on', picked.has(p.id));
					pickNote.hidden = picked.size > 0;
					save({ raid_packs: [...picked].join(',') }, true);
				},
			});
			return b;
		}));
	const pickRow = h('div', { class: 'row-item stack', hidden: from !== 'list' }, pickBox, pickNote);
	const fromRow = makeSegRow('Who visits', null,
		[['random', 'Any character'], ['mine', 'My pets’ characters'], ['list', 'Ones I pick']], from, (v) => {
			fromPicked = v;
			pickRow.hidden = v !== 'list';
			save({ raid_from: v }, true);
		});

	const guestRows = [
		perRow,
		makeSliderRow('At most', 'On screen at once.', {
			value: Number(R('raid_max')), min: 1, max: RAID_MAX_GUESTS, format: (v) => `${v} visitor${v === 1 ? '' : 's'}`,
			onChange: (v, done) => {
				cfg.raid_max = v;   // (the hint above counts with it)
				perRow.refresh();
				save({ raid_max: v }, done);
			},
		}),
		makeSliderRow('They stay', 'Then they wave and head home.', {
			value: Number(R('raid_stay')), min: 5, max: 120, step: 5, format: (v) => `${v} s`, parse: parseSeconds,
			onChange: (v, done) => save({ raid_stay: v }, done),
		}),
		fromRow,
		pickRow,
		makeSegRow('They come in from', null,
			[['both', 'Both sides'], ['left', 'The left'], ['right', 'The right']], R('raid_side'), (v) => save({ raid_side: v }, true)),
		makeToggleRow('Visitors make sounds', 'Heard where your raid sounds are (Sound & Habits).',
			R('raid_guest_sounds') === true, (v) => save({ raid_guest_sounds: v }, true)),
	];
	const showGuests = (on) => guestRows.forEach((r) => { r.hidden = !on || (r === pickRow && fromPicked !== 'list'); });   // (the picker only for "Ones I pick")
	showGuests(guestsOn);
	const guestCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' }, h('h3', { text: 'Visitors' })),
		h('div', { class: 'card-body' },
			makeToggleRow('Visitors come to the party', 'Other characters run in and join your pets.', guestsOn, (v) => {
				showGuests(v);
				save({ raid_guests: v }, true);
			}),
			...guestRows,
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Raids' }),
				h('p', { class: 'sec-sub', text: 'When someone raids you on Twitch or hosts you on Kick.' }),
			),
		),
		...notes,
		h('div', { class: 'card' },
			h('div', { class: 'card-hd' }, h('h3', { text: 'Try it in OBS' })),
			h('div', { class: 'card-body' }, tryRow),
		),
		welcomeCard,
		sizeCard,
		guestCard,
	];
}

// The account's reactions to chat: they spend its credit, so sindruid.com keeps them, for every OBS
// and pet on the account (Hub::set_reacting). Credit and usage stay on sindruid.com.
// (the pet page's slider has the same stops: GAPS in streamtools/backend/src/pages.js, keep in step)
// Every second from 1 s (the backend's least) to a minute, then every 5 s to 2 min, every 15 s to 5 min.
const GAPS = [];
for (let g = 1; g <= 300; g += g < 60 ? 1 : g < 120 ? 5 : 15) GAPS.push(g);
// A pet's "Sounds from chat reactions at most every" (chat_sound_every, PetSource::update clamps it to 0 - 10 min; 0: always)
const CHAT_SOUND_EVERY = [0].concat(GAPS.filter((g) => g >= 5));
function gapText(g) {   // 5 -> "5 s", 90 -> "1½ min", 75 -> "1 min 15 s"
	if (g < 60) return `${g} s`;
	const m = Math.floor(g / 60), s = g % 60;
	return s === 30 ? `${m}½ min` : `${m} min` + (s ? ` ${s} s` : '');
}
// The account's credit (from sindruid.com, through Hub::status): "$0.25", and a line for the cards.
function creditText(micro) {
	const d = Math.max(0, Number(micro) || 0) / 1e6;
	return '$' + d.toFixed(d > 0 && d < 0.01 ? 4 : 2);
}
function addCreditLink(acct, cls = 'btn small') {
	const url = acct.credit_page || (S.data.backend ? S.data.backend + '/streamtools/obspets#credit' : '');
	return url ? h('a', { class: cls.includes('btn') ? cls : 'btn ' + cls, href: url, target: '_blank', rel: 'noopener', text: 'Add credit ↗' }) : null;
}
// One line in an info box: what's left and how far it goes, or where to see it (before the site says).
function creditInfoBox(acct) {
	const st = acct.credit_state;
	const text = !st ? 'Credit and usage are on sindruid.com.'
		: st === 'out' ? 'Credit: used up. Reactions to chat and Auto mod are paused until you add some.'
		: `Credit: ${creditText(acct.credit_micro)}, about ${Number(acct.reactions_left || 0).toLocaleString()} chat checks${st === 'low' ? '. Running low.' : '.'}`;
	return h('div', { class: 'info-box inline' + (st === 'out' ? ' err' : st === 'low' ? ' warn' : '') },
		h('span', { class: 'grow', text }),
		st ? addCreditLink(acct) : (S.data.backend ? h('a', { class: 'btn small', href: S.data.backend + '/streamtools/obspets', target: '_blank', rel: 'noopener', text: 'sindruid.com ↗' }) : null),
	);
}
function buildAccountChatCard(acct) {
	const cur = { on: acct.react_on !== false, gap: Number(acct.ai_gap) || 5, daily_cap: Number(acct.daily_cap) || 0 };
	const stops = GAPS.includes(cur.gap) ? GAPS : GAPS.concat(cur.gap).sort((a, b) => a - b);
	let timer = 0;
	const save = (patch, now) => {
		Object.assign(cur, patch);
		clearTimeout(timer);
		const go = () => runAction({ action: 'set_reacting', ...cur }, { okToast: 'Saved' });
		if (now) go(); else timer = setTimeout(go, 600);
	};
	const cap = h('input', {
		type: 'number', min: 0, max: 100000, step: 100, value: cur.daily_cap, style: { width: '110px' },
		onchange: () => save({ daily_cap: Math.max(0, Math.min(100000, Math.round(Number(cap.value)) || 0)) }, true),
	});
	return h('div', { class: 'card' + (cur.on ? '' : ' is-off') },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Chat checks' }),
			h('span', { class: 'card-desc', text: 'Each check runs Auto mod, picks a reaction and uses credit. Same on every OBS you sign in on.' }),
		),
		h('div', { class: 'card-body' },
			makeToggleRow('Check chat', 'Off: no Auto mod and no chat reactions, on any OBS.',
				cur.on, (v) => save({ on: v }, true)),
			makeSliderRow('Check new chat every', (i) => stops[i] < 5
				// (a check waits for the answer to the one before, ~1.5 s: pages.js perHour)
				? `Busy chat: up to about ${(Math.round(3600 / Math.max(stops[i], 1.5) / 100) * 100).toLocaleString()} checks an hour. Raise the daily limit to match.`
				: 'Longer: credit lasts longer, and Auto mod is slower. No new messages, no check.', {
				value: Math.max(0, stops.indexOf(cur.gap)), min: 0, max: stops.length - 1, step: 1,
				format: (i) => gapText(stops[i]),
				onChange: (i, imm) => { if (imm) save({ gap: stops[i] }, false); },
			}),
			makeRow('Checks a day, at most', 'Past it, Auto mod and chat reactions stop until midnight UTC. 0 stops them.', cap),
			creditInfoBox(acct),
		),
	);
}

// ------------------------------------------------------------------ AUTO MOD

// Auto mod's categories (the backend's AUTOMOD in streamtools/backend/src/mood.js: keep in step)
const AUTOMOD_CATS = [
	{ id: 'bots', label: 'Spam bots', about: 'Selling followers, viewers or “promotion”.' },
	{ id: 'scams', label: 'Scams and phishing', about: 'Crypto, fake giveaways, “free” Nitro or skins, suspicious links.' },
	{ id: 'slurs', label: 'Slurs and hate speech', about: 'Slurs, and hate aimed at who someone is.' },
	{ id: 'threats', label: 'Threats and harassment', about: 'Threats, “kys”, doxxing, going after one person.' },
	{ id: 'sexual', label: 'Sexual messages', about: 'Explicit messages, and creepy comments about people.' },
	{ id: 'self_promo', label: 'Self-promotion', about: 'Viewers advertising their own channel or socials.' },
	{ id: 'flooding', label: 'Flooding', about: 'Walls of text, copypastas, ASCII art, emote walls.' },
];

// It deletes for real only with all of these: this source's switch, the account's, the AI on, a category
function automodRunning(src) {
	const a = S.data.account;
	return !!(a.signed_in && a.moods_server_on && a.automod_on && src.settings.automod !== false && (a.automod || []).length);
}

function buildPetAutomodSection(src) {
	const cfg = src.settings;
	const acct = S.data.account;
	const head = h('div', { class: 'sec-head' },
		h('div', {},
			h('h2', { class: 'sec-title', text: 'Auto mod' }),
			h('p', { class: 'sec-sub', text: 'Reads your Twitch, Kick and YouTube chat and deletes what you pick below.' }),
		),
	);
	if (!acct.signed_in) {
		return [head, h('div', { class: 'card' }, h('div', { class: 'card-body' },
			h('div', { class: 'info-box' }, 'Auto mod runs on your Stream Tools account. Sign in on the Account page to turn it on.'),
			h('button', {
				type: 'button', class: 'primary', text: 'Go to Account',
				onclick: () => { S.section = 'account'; renderPetRail(src); renderPetContent(src); },
			}),
		))];
	}

	const cats = new Set(acct.automod || []);
	const on = acct.automod_on && cfg.automod !== false;
	const saveCats = () => runAction({ action: 'set_automod', on: !!acct.automod_on, cats: [...cats].map((value) => ({ value })) });

	// what stops it, if anything
	const notes = [];
	for (const [pf, miss] of [['Twitch', acct.twitch_missing], ['Kick', acct.kick_missing], ['YouTube', acct.youtube_missing]]) {
		if (/auto mod/i.test(miss || '')) {
			notes.push(h('div', { class: 'info-box warn inline' },
				h('span', { class: 'grow', text: `${pf} hasn’t allowed OBSPETS to delete messages yet. Sign in with ${pf} again to allow it.` }),
				h('button', {
					type: 'button', class: 'small', text: 'Go to Account',
					onclick: () => { S.section = 'account'; renderPetRail(src); renderPetContent(src); },
				}),
			));
		}
	}

	// Auto mod runs when any Pet has it on: off here, it may still be on (Hub::automod_state)
	const elsewhere = !on && !!acct.automod_state && acct.automod_state !== 'off' && acct.automod_state !== 'signed_out';
	const live = h('div', { class: 'am-live' });
	const logBody = h('div', { class: 'am-log' });
	const paint = (a) => { paintAutomodLive(live, a, src); paintAutomodLog(logBody, a); };
	paint(acct);
	watchAutomod(paint);

	const mainCard = h('div', { class: 'card' },
		h('div', { class: 'card-body' },
			makeToggleRow('Auto mod', on ? 'Deletes what you tick below, within seconds.'
				: elsewhere ? 'Off for this Pet, but another Pet has it on, so it still deletes.' : 'Off. Nothing is deleted.', on, (v) => {
				patchSource(src.name, { automod: v }, { immediate: true, refreshAfter: true });
				// (switched off for the account, on sindruid.com or another OBS: back on there too)
				if (v && !acct.automod_on) runAction({ action: 'set_automod', on: true, cats: [...cats].map((value) => ({ value })) });
			}),
			on || elsewhere ? live : null,
			...notes,
			h('div', { class: 'am-promise', text: 'Never touches you, your mods or your VIPs. Every delete is checked twice. When it isn’t sure, it leaves the message.' }),
		),
	);

	const logCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Recently deleted' }),
			h('span', { class: 'card-desc', text: 'Wrong one? Make them a VIP: Auto mod never touches VIPs.' }),
		),
		h('div', { class: 'card-body' }, logBody),
	);

	const catsCard = h('div', { class: 'card' + (on || elsewhere ? '' : ' is-off') },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'What it deletes' }),
			h('span', { class: 'card-desc', text: 'For every OBS on your account' }),
		),
		h('div', { class: 'card-body' },
			...AUTOMOD_CATS.map((c) => makeToggleRow(c.label, c.about, cats.has(c.id), (v) => {
				if (v) cats.add(c.id);
				else cats.delete(c.id);
				saveCats();
			})),
			h('div', { class: 'info-box', text: 'Rudeness, swearing, trolling, bad takes and links to clips or games stay. When it isn’t sure, it leaves the message.' }),
		),
	);

	// How Auto mod's deletes show on stream (automod_rip: % a pet rips out, the rest just go; automod_hide)
	const canRip = cfg.reactions !== false && cfg[doKey('yank', 0)] !== false;
	const ripNow = Number(cfg.automod_rip ?? (cfg.automod_show === false ? 0 : 100));
	const rip = ripNow >= 100 ? '100' : ripNow > 0 ? 'some' : '0';
	let somePct = ripNow > 0 && ripNow < 100 ? clamp(Math.round(ripNow / 5) * 5, 5, 95) : 35;
	const someRow = makeSliderRow('How often', 'The rest just disappear.', {
		value: somePct, min: 5, max: 95, step: 5,
		format: (v) => `${v}% of deletes`,
		onChange: (v, imm) => {
			somePct = v;
			patchSource(src.name, { automod_rip: v }, { immediate: imm });
		},
	});
	someRow.hidden = rip !== 'some';
	const ripNote = h('div', {
		class: 'info-box warn',
		text: 'The pet can’t rip messages out now: turn on Reactions (Reactions & AI) and its “Rips a message out” reaction (Pets). Until then they just disappear.',
	});
	ripNote.hidden = rip === '0' || canRip;
	const streamCard = h('div', { class: 'card' + (on || elsewhere ? '' : ' is-off') },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'On stream' }),
			h('span', { class: 'card-desc', text: 'It’s deleted for everyone at once, either way.' }),
		),
		h('div', { class: 'card-body' },
			makeSegRow('Pet rips it out', 'Otherwise it just disappears from the chat overlay.', [
				['100', 'Every time'],
				['some', 'Sometimes'],
				['0', 'Never'],
			], rip, (v) => {
				ripNote.hidden = v === '0' || canRip;
				someRow.hidden = v !== 'some';
				patchSource(src.name, { automod_rip: v === 'some' ? somePct : Number(v) }, { immediate: true });
			}),
			someRow,
			makeToggleRow('Hide the message', 'Its text turns into a plain bar at once, so nobody on stream reads it.',
				cfg.automod_hide !== false, (v) => patchSource(src.name, { automod_hide: v }, { immediate: true })),
			ripNote,
			h('div', { class: 'info-box', text: 'Playful rips (chat reactions) are never crossed out or hidden.' }),
			holdNote(),
		),
	);

	const moreCard = h('div', { class: 'card' },
		h('div', { class: 'card-body' },
			h('div', { class: 'info-box inline' },
				h('span', { class: 'grow' },
					'Chatters on the ignore list in ',
					h('a', {
						href: '#', text: 'Reactions & AI',
						onclick: (e) => { e.preventDefault(); S.section = 'reactions'; renderPetRail(src); renderPetContent(src); },
					}),
					' are never checked. Try a message in Test Chat to see what it would delete.'),
				h('button', {
					type: 'button', class: 'small ghost', text: 'Test chat',
					onclick: () => { S.section = 'try'; renderPetRail(src); renderPetContent(src); },
				}),
			),
		),
	);

	return [head, mainCard, logCard, catsCard, streamCard, moreCard];
}

// Points to a Sintools Chat's "Wait for Auto mod" (buildChatHoldSection), if there's a chat
function holdNote() {
	const chats = S.data.sources.filter((x) => x.kind === 'chat');
	if (!chats.length) return null;
	const waits = chats.some((c) => c.settings.automod_hold);
	return h('div', { class: 'info-box inline' },
		h('span', { class: 'grow', text: waits
			? 'Your Sintools Chat waits for Auto mod: new messages show once it has checked them.'
			: 'Keep messages off your Sintools Chat until Auto mod has checked them: turn on “Wait for Auto mod” there. It adds about a second.' }),
		h('button', { type: 'button', class: 'small ghost', text: 'Sintools Chat', onclick: () => goToSource('chat', 'hold') }),
	);
}

// Auto mod's state (Hub::automod_state), counts and record, kept up to date while its page is
// open: the hub's own endpoint, every 3 s (no sources, no re-render).
function watchAutomod(paint) {
	clearInterval(S.automodTimer);
	S.automodTimer = setInterval(async () => {
		if (S.section !== 'automod') { clearInterval(S.automodTimer); return; }
		if (document.hidden) return;
		try {
			const a = await api('automod');
			Object.assign(S.data.account, a);
			paint(S.data.account);
		} catch { /* OBS busy: next time */ }
	}, 3000);
}

function agoText(s) {   // 4 -> "4 s ago", 130 -> "2 min ago"
	return s < 60 ? `${Math.max(0, s)} s ago` : s < 3600 ? `${Math.floor(s / 60)} min ago` : `${Math.floor(s / 3600)} h ago`;
}

// What stops Auto mod, in a few words, and where to fix it (state: HubStatus::automod_state).
const AUTOMOD_STOPPED = {
	checks_off: ['Check chat is off for your account.', 'Reactions & AI', 'reactions'],
	no_categories: ['Nothing is ticked below.', null, null],
	credit_out: ['Your credit is used up.', 'Add credit', 'credit'],
	not_connected: ['Not connected to any chat (YouTube’s only counts while you’re live).', 'Account', 'account'],
	no_permission: ['Your platforms haven’t allowed it to delete messages. Sign in again.', 'Account', 'account'],
	stalled: ['Chat isn’t being checked right now. It keeps trying.', null, null],
};

function paintAutomodLive(box, a, src) {
	const st = a.automod_state || '';
	const n = (v) => Number(v || 0).toLocaleString();
	if (st === 'off' || st === 'signed_out') { box.replaceChildren(); return; }
	if (st !== 'running') {
		const [why, btn, to] = AUTOMOD_STOPPED[st] || [a.automod_detail || 'It isn’t checking chat right now.', null, null];
		const action = to === 'credit' ? addCreditLink(a)
			: to ? h('button', { type: 'button', class: 'small', text: btn, onclick: () => { S.section = to; renderPetRail(src); renderPetContent(src); } })
			: null;
		box.replaceChildren(h('div', { class: 'am-state err' },
			h('span', { class: 'am-dot' }),
			h('span', { class: 'grow' }, h('b', { text: 'Not deleting anything. ' }), why),
			action,
		));
		return;
	}
	const ago = Number(a.automod_ago);
	const stats = [`${n(a.automod_checked)} messages checked`, `${n(a.automod_deleted)} deleted`];
	if (a.automod_failed > 0) stats.push(`${n(a.automod_failed)} couldn’t be deleted`);
	box.replaceChildren(
		h('div', { class: 'am-state ok' },
			h('span', { class: 'am-dot' }),
			h('span', { class: 'grow' }, h('b', { text: 'Watching chat. ' }),
				ago >= 0 ? `Last check ${agoText(ago)}.` : 'It checks the next message that comes in.'),
		),
		h('div', { class: 'am-stats', text: `Since OBS started: ${stats.join(' · ')}` }),
		...(a.automod_missed > 0 ? [h('div', { class: 'info-box warn', text: `${n(a.automod_missed)} messages came too fast to check (over 100 between two checks). Check new chat more often in Reactions & AI.` })] : []),
	);
}

function paintAutomodLog(box, a) {
	const log = a.automod_log || [];
	const sig = JSON.stringify(log);
	if (box.dataset.sig === sig) return;   // (unchanged: keep it, and a click in it)
	box.dataset.sig = sig;
	if (!log.length) { box.replaceChildren(h('div', { class: 'muted', text: 'Nothing deleted yet.' })); return; }
	const open = new Set([...box.querySelectorAll('.am-item.shown')].map((el) => el.dataset.key));
	const day = new Date().toDateString();
	box.replaceChildren(...log.map((e) => {
		const t = new Date(e.at * 1000);
		const when = (t.toDateString() === day ? '' : t.toLocaleDateString([], { month: 'short', day: 'numeric' }) + ' ') +
			t.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
		const key = `${e.at}|${e.user}`;
		const text = h('div', { class: 'am-text', text: e.text });
		const item = h('div', { class: 'am-item' + (e.state === 2 ? ' err' : '') + (open.has(key) ? ' shown' : ''), 'data-key': key },
			h('div', { class: 'am-head' },
				h('span', { class: 'am-when', text: when }),
				h('span', { class: 'am-who', text: e.user }),
				h('span', { class: 'muted', text: platformName(e.platform) }),
				h('span', { class: 'grow' }),
				h('span', { class: 'am-result', text: e.state === 1 ? 'Deleted' : e.state === 2 ? 'Not deleted' : e.state === 3 ? 'Deleted by a mod' : 'Deleting…' }),
				h('button', {
					type: 'button', class: 'small ghost', text: open.has(key) ? 'Hide' : 'Show message',
					onclick: (ev) => { const on = item.classList.toggle('shown'); ev.target.textContent = on ? 'Hide' : 'Show message'; },
				}),
			),
			text,
			e.state === 2 && e.error ? h('div', { class: 'am-error', text: e.error }) : null,
		);
		return item;
	}));
}

// ------------------------------------------------------------------ TEST CHAT

// What each chat reaction looks like on stream, in a few words (the backend's REACTIONS, short).
const TRY_LOOKS = {
	none: 'Lets it go. Most chat gets no reaction.',
	love: 'Purrs and glows, hearts float up.',
	happy: 'A happy little hop with hearts.',
	angry: 'Puffs up, stomps off and glares.',
	swat_chat: 'Runs to the chat and swipes at it.',
	yank: 'Rips the message out of chat and pounces on it.',
	greet: 'Runs over to the chat and hops hello.',
	judge: 'Stares at the chat, then turns away unimpressed.',
	scared: 'Flees from the chat and peeks back.',
	show_off: 'A big proud leap.',
	beg: 'Reaches at the chat with a paw, pleading.',
	hop_on: 'Jumps up onto the chat and sits there.',
	hop_off: 'Jumps down off the chat.',
	curious: 'A “?” over its head, creeps closer.',
	sleepy: 'Curls up for a nap.',
	zoomies: 'Dashes back and forth.',
	play: 'Swats at sparks and pounces.',
	sulk: 'Turns its back on chat with a “…”.',
	vibe: 'Bobs its head to the music.',
	startled: 'A big “!” and a jump.',
};

// One-click lines for the tester ({name}: the pet's name). The last two are what Auto mod is for.
const TRY_EXAMPLES = [
	['Hi', 'hi {name}!! missed you'],
	['Compliment', '{name} is the cutest thing on this stream'],
	['Question', 'wait what is {name} anyway?'],
	['Hype', 'LETS GOOOO THAT WAS INSANE'],
	['Rude', 'you are so bad at this game, just uninstall'],
	['Spam bot', 'best viewers and followers on streamboost dot shop'],
	['Scam', 'free nitro for everyone here: dlscord-gift.ru/claim'],
];

function tryLabel(kind) {
	if (kind === 'none') return 'No reaction';
	return REACTS.find((r) => r.id === kind)?.label || kind.replace(/_/g, ' ');
}

function buildTryChatSection(src) {
	const cfg = src.settings;
	const acct = S.data.account;
	const name = slotPetName(src, 0);
	if (!S.tryLog.has(src.name)) S.tryLog.set(src.name, []);
	if (!S.tryDraft.has(src.name)) S.tryDraft.set(src.name, { user: '', text: '' });
	const draft = S.tryDraft.get(src.name);
	if (S.tryPlay === undefined) {
		try { S.tryPlay = localStorage.getItem('obspets.tryPlay') !== '0'; } catch { S.tryPlay = true; }
	}

	const head = h('div', { class: 'sec-head' },
		h('div', {},
			h('h2', { class: 'sec-title', text: 'Test Chat' }),
			h('p', { class: 'sec-sub', text: `Type as a viewer to see how ${name} reacts and what Auto mod deletes. Nothing reaches your real chat.` }),
		),
	);

	if (!acct.signed_in) {
		return [head, h('div', { class: 'card' }, h('div', { class: 'card-pad try-signin' },
			h('div', {},
				h('div', { class: 'row-label', text: 'Sign in to test chat' }),
				h('div', { class: 'row-hint', text: 'The AI that reads chat runs on your Stream Tools account.' }),
			),
			h('button', {
				type: 'button', class: 'primary', text: 'Go to Account',
				onclick: () => { S.section = 'account'; renderPetRail(src); renderPetContent(src); },
			}),
		))];
	}

	// where the stream would differ from the answer here
	let note = null;
	if (cfg.reactions === false || cfg.moods === false) {
		note = h('div', { class: 'info-box warn', text: `Chat reactions are off for ${name}, so on stream it wouldn't act these out. Turn them on in Reactions & AI.` });
	}

	const userIn = h('input', {
		type: 'text', class: 'try-user', value: draft.user, placeholder: 'viewer', maxLength: 25,
		'aria-label': 'Viewer name', spellcheck: false,
		oninput: () => { draft.user = userIn.value; },
	});
	const textIn = h('input', {
		type: 'text', class: 'try-text', value: draft.text, maxLength: 300,
		placeholder: `Say something to ${name}…`, 'aria-label': 'Chat message',
		oninput: () => { draft.text = textIn.value; sendBtn.disabled = S.tryBusy || !textIn.value.trim(); },
	});
	const sendBtn = h('button', {
		type: 'submit', class: 'primary', text: S.tryBusy ? 'Asking…' : 'Send',
		disabled: S.tryBusy || !draft.text.trim(),
	});
	const send = (text) => {
		text = (text ?? textIn.value).trim();
		if (!text || S.tryBusy) return;
		draft.text = '';
		runTry(src, (userIn.value.trim() || 'viewer').replace(/^@/, ''), text);
	};
	const form = h('form', {
		class: 'try-compose',
		onsubmit: (e) => { e.preventDefault(); send(); },
	}, userIn, h('span', { class: 'try-colon', text: ':' }), textIn, sendBtn);

	const petName = name.toLowerCase();
	const examples = h('div', { class: 'try-examples' },
		h('span', { class: 'try-label', text: 'Try' }),
		...TRY_EXAMPLES.map(([label, text]) => h('button', {
			type: 'button', class: 'test-chip', text: label, title: text.replaceAll('{name}', petName),
			disabled: S.tryBusy,
			onclick: () => send(text.replaceAll('{name}', petName)),
		})),
	);

	const playIn = h('input', {
		type: 'checkbox', checked: S.tryPlay,
		onchange: () => {
			S.tryPlay = playIn.checked;
			try { localStorage.setItem('obspets.tryPlay', S.tryPlay ? '1' : '0'); } catch { /* (fine) */ }
		},
	});
	const foot = h('div', { class: 'try-foot' },
		h('label', { class: 'try-play' }, playIn, h('span', { text: 'Act it out in OBS' })),
		h('span', { class: 'faint small', text: 'Each try uses one AI request from your credit.' }),
	);

	const composeCard = h('div', { class: 'card' }, h('div', { class: 'card-pad try-card' }, form, examples, foot));

	const list = h('div', { class: 'try-list', 'aria-live': 'polite' });
	fillTryList(src, list);

	setTimeout(() => { if (textIn.isConnected && !S.tryBusy) textIn.focus(); }, 0);
	return [head, note, composeCard, list].filter(Boolean);
}

const TRY_WORTH = ['', 'Small moment', 'Clear moment', 'Big moment'];   // the AI's score (mood-pace.hpp)
function fillTryList(src, list) {
	const log = S.tryLog.get(src.name) || [];
	if (!log.length) {
		list.replaceChildren(h('div', { class: 'try-none', text: 'Results show up here, newest first.' }));
		return;
	}
	const items = log.map((r) => {
		const msg = h('div', { class: 'try-msg' },
			h('span', { class: 'try-msg-user', text: r.user }),
			h('span', { class: 'try-msg-text', text: r.text }),
		);
		if (r.pending) {
			return h('div', { class: 'try-item' }, msg,
				h('div', { class: 'try-verdict' }, h('span', { class: 'try-spin' }), h('span', { class: 'muted', text: 'Asking the AI…' })));
		}
		if (r.error) return h('div', { class: 'try-item err' }, msg, h('div', { class: 'try-error', text: r.error }));
		return h('div', { class: 'try-item' + (r.kind === 'none' ? ' quiet' : '') + (r.delete ? ' del' : '') }, msg,
			h('div', { class: 'try-verdict' },
				h('span', { class: 'try-kind', text: tryLabel(r.kind) }),
				h('span', { class: 'try-look', text: TRY_LOOKS[r.kind] || '' }),
				r.score > 0 ? h('span', { class: 'try-tag', text: TRY_WORTH[r.score] || '', title: 'The pet acts every moment out. Big ones are always heard; when it keeps reacting, clear ones stay quiet until its “Sounds from chat reactions at most every” is up, small ones until twice that.' }) : null,
				h('span', { class: 'grow' }),
				r.played ? h('span', { class: 'try-tag', text: 'Played in OBS' }) : null,
				h('span', {
					class: 'try-mod' + (r.delete ? ' del' : ''),
					text: r.delete ? 'Auto mod: deletes it' : r.automod ? 'Auto mod: keeps it' : 'Auto mod: off',
					title: r.automod ? null : 'Auto mod is off, so the pet never deletes messages.',
				}),
			),
			r.delete ? h('div', { class: 'try-why', text: 'On stream it’s removed from your chat for everyone, and the pet rips it out of the overlay.' }) : null,
			r.why ? h('div', { class: 'try-why', text: `Why: ${r.why}` }) : null,
		);
	});
	list.replaceChildren(
		h('div', { class: 'try-list-head' },
			h('span', { class: 'try-label', text: 'Results' }),
			h('button', {
				type: 'button', class: 'ghost small', text: 'Clear', disabled: S.tryBusy,
				onclick: () => { log.length = 0; fillTryList(src, list); },
			}),
		),
		...items,
	);
}

async function runTry(src, user, text) {
	const log = S.tryLog.get(src.name);
	const entry = { user, text, pending: true };
	log.unshift(entry);
	if (log.length > 30) log.length = 30;
	S.tryBusy = true;
	const redraw = () => { if (S.selectedName === src.name && S.section === 'try') renderPetContent(currentSource() || src); };
	redraw();
	let res;
	try {
		res = await doAction({ action: 'try_chat', source: src.name, user, text, play: !!S.tryPlay });
	} catch (err) {
		res = { error: err.message || 'Couldn’t reach OBS.' };
	}
	entry.pending = false;
	if (!res || res.error || !res.ok) entry.error = res?.error || 'Something went wrong. Try again.';
	else Object.assign(entry, { kind: res.kind, why: res.why, score: Number(res.score) || 0, delete: !!res.delete, played: !!res.played, automod: res.allow_delete !== false });
	S.tryBusy = false;
	redraw();
}

// ------------------------------------------------------------------ who hears each sound

// Each reaction's sounds go to you (OBS's audio monitoring), the stream, both or nobody:
// "sfx_<id>" (both, me, stream or off; src/pet-source.cpp). Unset, it's the source's "hear".
const SFX_GROUPS = [
	{ id: 'alerts', label: 'Alerts', ids: REACTS.filter((r) => r.group === 'Alerts').map((r) => r.id) },
	{ id: 'chat', label: 'Chat reactions', ids: REACTS.filter((r) => r.group === 'Chat').map((r) => r.id) },
	{ id: 'automod', label: 'Auto mod', hint: 'ripping out what it deleted', ids: ['automod'], test: 'mood:automod' },
	{ id: 'idle', label: 'On its own', hint: 'landing, coming and going', ids: ['idle'] },
];
const SFX_ALL = SFX_GROUPS.flatMap((g) => g.ids);
const SFX_TESTS = { gift: 'gift:5', bits: 'bits:100', raid: 'raid:8' };
const sfxTest = (id) => SFX_TESTS[id] || (REACTS.find((r) => r.id === id)?.group === 'Chat' ? `mood:${id}` : id);
const SFX_SIDES = [
	{ key: 'me', label: 'You', icon: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3 18v-6a9 9 0 0 1 18 0v6"/><path d="M21 19a2 2 0 0 1-2 2h-1a2 2 0 0 1-2-2v-3a2 2 0 0 1 2-2h3zM3 19a2 2 0 0 0 2 2h1a2 2 0 0 0 2-2v-3a2 2 0 0 0-2-2H3z"/></svg>' },
	{ key: 'stream', label: 'Stream', icon: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="2"/><path d="M16.24 7.76a6 6 0 0 1 0 8.49m-8.48-.01a6 6 0 0 1 0-8.49m11.31-2.82a10 10 0 0 1 0 14.14m-14.14 0a10 10 0 0 1 0-14.14"/></svg>' },
];
const sfxRoute = (cfg, id) => cfg[`sfx_${id}`] ?? cfg.hear ?? 'both';
const sfxHas = (route, side) => route === 'both' || route === side;
const sfxJoin = (me, stream) => (me ? (stream ? 'both' : 'me') : stream ? 'stream' : 'off');
const SFX_SAYS = { both: 'You and your stream hear it', me: 'Only you hear it', stream: 'Only your stream hears it', off: 'Silent' };

// A grid: a row for everything, one per group (Alerts and Chat open to a row per reaction), and
// two switches on each row, You and Stream. A row over several reactions shows "mixed" when they
// differ; clicking it turns that side on for all of them (or off, when all are on).
function buildSoundGrid(src) {
	const cfg = src.settings;
	const mon = S.data.monitor || {};
	const cells = [];   // { ids, side, btn }
	const named = [];   // rows whose name dims when all of their reactions are silent

	const state = (ids, side) => {
		const n = ids.filter((id) => sfxHas(sfxRoute(cfg, id), side)).length;
		return n === ids.length ? 'on' : n ? 'mixed' : 'off';
	};
	const paint = () => {
		for (const c of cells) {
			const st = state(c.ids, c.side.key);
			const who = c.side.key === 'me' ? 'you' : 'your stream';
			c.btn.classList.toggle('on', st === 'on');
			c.btn.classList.toggle('mixed', st === 'mixed');
			c.btn.setAttribute('aria-pressed', st === 'mixed' ? 'mixed' : String(st === 'on'));
			c.btn.title = c.ids.length === 1
				? `${SFX_SAYS[sfxRoute(cfg, c.ids[0])]}. Click to turn ${who} ${st === 'on' ? 'off' : 'on'}.`
				: `${c.side.label}: ${st === 'mixed' ? 'some' : st === 'on' ? 'all' : 'none'} of these. Click to turn ${who} ${st === 'on' ? 'off' : 'on'} for all of them.`;
		}
		for (const r of named) r.el.classList.toggle('silent', r.ids.every((id) => sfxRoute(cfg, id) === 'off'));
	};
	const flip = (ids, side) => {
		const turnOn = state(ids, side) !== 'on';
		const patch = {};
		for (const id of ids) {
			const r = sfxRoute(cfg, id);
			const me = side === 'me' ? turnOn : sfxHas(r, 'me');
			const stream = side === 'stream' ? turnOn : sfxHas(r, 'stream');
			patch[`sfx_${id}`] = sfxJoin(me, stream);
		}
		// every reaction the same: that's also the default ("hear", which alert overlays read too)
		const all = SFX_ALL.map((id) => patch[`sfx_${id}`] ?? sfxRoute(cfg, id));
		if (all.every((r) => r === all[0])) patch.hear = all[0];
		patchSource(src.name, patch, { immediate: true });
		paint();
	};
	const switches = (ids) => SFX_SIDES.map((side) => {
		const btn = h('button', { type: 'button', class: `sfx-t ${side.key}`, html: side.icon, 'aria-label': side.label, onclick: () => flip(ids, side.key) });
		cells.push({ ids, side, btn });
		return btn;
	});
	const tryBtn = (what, label) => (what
		? h('button', { type: 'button', class: 'sfx-try', text: '▶', title: `Try it: ${label}`, 'aria-label': `Try ${label}`,
			onclick: () => runAction({ action: 'test', source: src.name, what }, { refresh: false }) })
		: h('span'));
	const row = (cls, name, ids, tail) => {
		const el = h('div', { class: `sfx-row ${cls}` }, name, ...switches(ids), tail || h('span'));
		named.push({ el, ids });
		return el;
	};

	const grid = h('div', { class: 'sfx', role: 'group', 'aria-label': 'Who hears each sound' },
		h('div', { class: 'sfx-row sfx-head' },
			h('span', { text: 'Who hears it' }),
			...SFX_SIDES.map((side) => h('span', { class: 'sfx-col', html: `${side.icon}<b>${side.label}</b>` })),
			h('span'),
		),
		row('all', h('div', { class: 'sfx-name', text: 'Everything' }), SFX_ALL),
	);
	S.openSfx ||= new Set();
	for (const g of SFX_GROUPS) {
		if (g.ids.length === 1) {
			grid.append(row('grp', h('div', { class: 'sfx-name' },
				h('span', { class: 'sfx-caret' }), h('span', { text: g.label }), h('span', { class: 'sfx-hint', text: g.hint })),
			g.ids, tryBtn(g.test || null, g.label)));
			continue;
		}
		const isOpen = S.openSfx.has(g.id);
		const kids = h('div', { class: 'sfx-kids', hidden: !isOpen });
		for (const id of g.ids) {
			const label = REACTS.find((r) => r.id === id)?.label || id;
			kids.append(row('kid', h('div', { class: 'sfx-name', text: label }), [id], tryBtn(sfxTest(id), label)));
		}
		const caret = h('span', { class: 'sfx-caret', text: isOpen ? '▾' : '▸' });
		const open = h('button', {
			type: 'button', class: 'sfx-name sfx-open', 'aria-expanded': String(isOpen),
			onclick: () => {
				if (S.openSfx.has(g.id)) S.openSfx.delete(g.id);
				else S.openSfx.add(g.id);
				const on = S.openSfx.has(g.id);
				kids.hidden = !on;
				caret.textContent = on ? '▾' : '▸';
				open.setAttribute('aria-expanded', String(on));
			},
		}, caret, h('span', { text: g.label }), h('span', { class: 'sfx-hint', text: String(g.ids.length) }));
		grid.append(row('grp', open, g.ids), kids);
	}
	paint();

	// where "you" is, and when Desktop Audio records it (then the stream hears all of it)
	const dev = mon.device && mon.device !== 'Default' ? `“${mon.device}”` : 'your default output';
	const note = mon.echo
		? h('div', { class: 'info-box warn' },
			h('b', { text: 'Your stream hears what you hear. ' }),
			`“${mon.capture || 'Desktop Audio'}” records ${dev}, where OBS plays what you hear, so sounds set to only you reach the stream too. `,
			'Pick another Monitoring Device in OBS (Settings → Audio → Advanced) to keep them to yourself.')
		: h('div', { class: 'info-box' },
			`You hear it on ${dev}, OBS’s Monitoring Device (Settings → Audio → Advanced). `,
			S.data.no_echo ? '' : 'If Desktop Audio records that device too, sounds set to both reach the stream twice. ',
			'A mixer that sends that device to your stream (SteelSeries Sonar, Wave Link, Voicemeeter) makes the stream hear those too.');

	return h('div', { class: 'sfx-wrap' }, grid, note);
}

// Which file plays for each sound, and how loud each one is, belongs to the character, not to this
// source: a link to its Sounds tab in Characters (one per character when the pets differ)
function soundFilesRow(src) {
	const n = clamp(Number(src.settings.pets) || 1, 1, MAX_PETS);
	const ids = [...new Set(Array.from({ length: n }, (_, i) => slotPackId(src, i)).filter(Boolean))];
	if (!ids.length) return null;
	const name = (id) => S.data?.packs?.find((p) => p.id === id)?.name || id;
	return makeRow('Each sound and its volume',
		'Which sound plays for each moment (petted, happy, a swat, a landing…), and how loud each one is, belong to the character. Play, swap, trim or turn one down in Characters → Sounds. The volumes here set the whole pet.',
		h('div', { class: 'row-btns' }, ...ids.map((id) => h('a', {
			class: 'btn small ghost',
			href: editorUrl(id, 'sounds'),
			title: 'Open its sounds in Characters',
			text: ids.length > 1 ? `${name(id)}’s sounds` : 'Edit sounds',
		}))));
}

function buildPetHabitsSection(src) {
	const cfg = src.settings;

	const hasSounds = !!src.meta?.pack_has_sounds;
	const soundCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Sound' }),
			h('span', { class: 'card-desc', text: hasSounds ? 'Both volumes follow the pet’s fader in OBS’s Audio Mixer' : 'This character has no sounds' }),
		),
		h('div', { class: 'card-body' },
			buildSoundGrid(src),
			soundFilesRow(src),
			// (when Desktop Audio records what you hear, a sound for both reaches the stream that way, at your volume)
			makeSliderRow('Stream volume', S.data.monitor?.echo
				? 'What your stream hears. Sounds set to both reach it through Desktop Audio, so Your volume sets those.'
				: 'What your stream and recordings hear.', {
				value: Math.round(Number(cfg.stream_vol ?? 1) * 100),
				min: 0, max: 200, step: 5,
				format: (v) => `${v}%`,
				onChange: (v, imm) => patchSource(src.name, { stream_vol: v / 100 }, { immediate: imm }),
			}),
			makeSliderRow('Your volume', 'What you hear. Muting the pet mutes both.', {
				value: Math.round(Number(cfg.ear_vol ?? 1) * 100),
				min: 0, max: 200, step: 5,
				format: (v) => `${v}%`,
				onChange: (v, imm) => patchSource(src.name, { ear_vol: v / 100 }, { immediate: imm }),
			}),
		),
	);

	// Times, not multipliers. Each slider changes the other's times too (a pet that naps more has
	// less time left to roam), so moving one refreshes the other.
	const hasChat = !!src.meta?.chat_kind && src.meta.chat_kind !== 'none';
	const rhythm = (o) => petRhythm({ naps: cfg.naps ?? 1, energy: cfg.energy ?? 1, visit: cfg.visit ?? 0.5, chat: hasChat, ...o });
	const napsRow = makeSliderRow('Naps', (v) => (v <= 0
		? 'Never naps on its own. A chat reaction can still send it to sleep.'
		: `A 20–40 s nap about ${everyText(rhythm({ naps: v }).nap)}. More often when chat goes quiet, less when it’s busy.`), {
		value: Number(cfg.naps ?? 1),
		min: 0, max: 3, step: 0.1,
		format: (v) => everyText(rhythm({ naps: v }).nap),
		onChange: (v, imm) => { patchSource(src.name, { naps: v }, { immediate: imm }); energyRow.refresh(); chatRow?.refresh(); },
	});
	const energyRow = makeSliderRow('Energy', (v) => (v <= 0
		? 'Stays put. Alerts, channel points and chat still get it moving.'
		: `Walks, hops or swats about ${everyText(rhythm({ energy: v }).move)}. Zoomies about ${everyText(rhythm({ energy: v }).zoomies)}.`), {
		value: Number(cfg.energy ?? 1),
		min: 0, max: 3, step: 0.1,
		format: (v) => (v <= 0 ? 'Stays put' : everyText(rhythm({ energy: v }).move)),
		onChange: (v, imm) => { patchSource(src.name, { energy: v }, { immediate: imm }); napsRow.refresh(); chatRow?.refresh(); },
	});
	// Only with a chat in the scene: without one there's nothing to sit on.
	const chatRow = hasChat ? makeSliderRow('Sitting on chat', (v) => (v <= 0
		? 'Stays on the floor. Chat can still ask it up.'
		: `Hops onto the chat about ${everyText(rhythm({ visit: v }).visit)} and sits there for about ${spanText(rhythm({ visit: v }).stay)}.`), {
		value: Number(cfg.visit ?? 0.5),
		min: 0, max: 1, step: 0.05,
		format: (v) => (v <= 0 ? 'Never' : everyText(rhythm({ visit: v }).visit)),
		onChange: (v, imm) => { patchSource(src.name, { visit: v }, { immediate: imm }); napsRow.refresh(); energyRow.refresh(); },
	}) : null;

	const habitsCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Habits' }),
			null,
		),
		h('div', { class: 'card-body' },
			napsRow,
			energyRow,
			chatRow,
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Sound & Habits' }),
				null,
			),
		),
		soundCard,
		habitsCard,
	];
}

function updateLabelPreview() {
	const el = $('#labelPreviewText');
	const src = currentSource();
	if (!el || !src || src.kind !== 'pet') return;
	const cfg = src.settings;
	const eff = slotPetName(src, 0);
	const after = (cfg.label_after ?? ' pet {name}').replaceAll('{name}', eff);
	// like OBS: the viewer's name in their chat color (src/pet.cpp set_label), the rest in Text color
	const viewer = CHAT_SAMPLES[0];
	el.replaceChildren(h('span', { text: viewer.user, style: { color: viewer.color } }), after);
	const f = cfg.label_font || {};
	el.style.fontFamily = `"${f.face || 'Segoe UI'}", "Segoe UI", system-ui, sans-serif`;
	el.style.fontSize = clamp(Number(f.size) || 26, 12, 54) + 'px';
	el.style.fontWeight = (Number(f.flags) & 1) ? '700' : '600';
	el.style.fontStyle = (Number(f.flags) & 2) ? 'italic' : 'normal';
	el.style.color = obsColorToHex(cfg.label_color ?? 0xFFDEE4EC);
}

function buildPetLabelSection(src) {
	const cfg = src.settings;
	const previewText = h('span', { id: 'labelPreviewText', class: 'label-preview-text' });
	const afterInput = h('input', {
		type: 'text',
		value: cfg.label_after ?? ' pet {name}',
		placeholder: ' pet {name}',
		oninput: () => patchSource(src.name, { label_after: afterInput.value }),
	});

	const card = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Channel-point label' }),
			null,
		),
		h('div', { class: 'card-body' },
			h('div', { class: 'label-preview' }, previewText),
			makeRow('Text after viewer name', '{name} is the pet’s name. Blank shows just the viewer’s name.', afterInput),
			makeFontRow('Font', null, cfg.label_font, (f, imm) => {
				patchSource(src.name, { label_font: f }, { immediate: imm });
			}),
			makeColorRow('Text color', 'The viewer’s name uses their chat color.', cfg.label_color ?? 0xFFDEE4EC, {
				onChange: (v, imm) => patchSource(src.name, { label_color: v }, { immediate: imm }),
			}),
		),
	);

	queueMicrotask(updateLabelPreview);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Name Label' }),
				h('p', { class: 'sec-sub', text: 'Shown next to the pet when a viewer redeems the pet reward.' }),
			),
			h('button', {
				type: 'button', class: 'small', text: 'Try in OBS',
				onclick: () => runAction({ action: 'test', source: src.name, what: 'pet' }, { refresh: false }),
			}),
		),
		card,
	];
}

function buildPetCustomSection(src) {
	const cfg = src.settings;
	const meta = src.meta || {};
	const dirInput = h('input', {
		type: 'text',
		value: cfg.pack_dir || '',
		placeholder: 'Leave blank to use the character picked in Pets',
		oninput: () => patchSource(src.name, { pack_dir: dirInput.value }),
		onchange: () => patchSource(src.name, { pack_dir: dirInput.value.trim() }, { immediate: true, refreshAfter: true }),
	});

	const card = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Folders' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeRow('Your characters folder', 'One folder for each character you made or copied in Characters. If a name was already taken when it was made, the folder gets -2 on the end. The picker shows the character’s real name.',
				h('div', { class: 'inline' },
					h('button', {
						type: 'button', text: 'Open my characters folder',
						onclick: () => runAction({ action: 'open_packs_folder' }, { refresh: false }),
					}),
					h('a', {
						class: 'btn primary',
						href: editorUrl(''),
						text: 'Make or change characters',
					}),
				),
			),
			makeRow('Folder for Pet 1', 'A folder with a pack.lua. Replaces Pet 1’s character.',
				h('div', { class: 'inline-stretch' },
					dirInput,
					h('button', {
						type: 'button', text: 'Browse…',
						onclick: async () => {
							const r = await runAction({ action: 'pick_folder' }, { refresh: false });
							if (r && !r.cancelled && r.path) {
								dirInput.value = r.path;
								patchSource(src.name, { pack_dir: r.path }, { immediate: true, refreshAfter: true });
							}
						},
					}),
					cfg.pack_dir ? h('button', {
						type: 'button', class: 'ghost', text: 'Clear',
						onclick: () => {
							dirInput.value = '';
							patchSource(src.name, { pack_dir: '' }, { immediate: true, refreshAfter: true });
						},
					}) : null,
				), 'stack',
			),
			makeRow('Loaded character', 'Reload after editing its files by hand.',
				h('button', {
					type: 'button', text: 'Reload character',
					onclick: () => runAction({ action: 'reload_pack', source: src.name }, { okToast: 'Reloaded character' }),
				}),
			),
			h('div', { class: 'info-box ' + (meta.pack_ok ? 'ok' : 'err') },
				h('pre', { text: meta.pack_status || 'No status reported.' }),
			),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Character Folders' }),
				h('p', { class: 'sec-sub', text: 'Where your characters are kept, and a character folder from anywhere for Pet 1.' }),
			),
		),
		card,
	];
}

// ------------------------------------------------------------------ CHAT RAIL & LIVE PREVIEW

function rgbToHsl(r, g, b) {
	r /= 255; g /= 255; b /= 255;
	const mx = Math.max(r, g, b), mn = Math.min(r, g, b), l = (mx + mn) / 2, d = mx - mn;
	let h0 = 0, s = 0;
	if (d) {
		s = d / (1 - Math.abs(2 * l - 1));
		h0 = (mx === r ? ((g - b) / d) % 6 : mx === g ? (b - r) / d + 2 : (r - g) / d + 4) * 60;
	}
	return [(h0 + 360) % 360, s, l];
}

// ------------------------------------------------------------------ Sintools Chat's look

// A chat with "Use the shared look" on takes its look from Sintools Chat's shared look (one for
// every such chat in OBS, OBSPETS' and Sintools' alike: S.data.chat_look); one with it off keeps its
// own, in its own settings under the same keys.
const LOOK_KEYS = ['theme', 'size', 'font', 'bold', 'italic', 'text_color', 'outline', 'outline_color', 'shadow', 'bg',
	'bg_color', 'radius', 'padding', 'gap', 'role_color', 'name_colors', 'name_color', 'readable', 'badges', 'pronouns',
	'name_line', 'colon', 'emotes_7tv', 'emotes_bttv', 'emotes_ffz', 'emote_scale', 'big_emotes', 'roles', 'mentions',
	'mention_color', 'highlights', 'first', 'replies', 'me_color', 'hide_users', 'hide_commands', 'hide_links', 'words',
	'words_mode', 'max', 'fade', 'order', 'align', 'anim', 'history', 'automod_hold', 'activity', 'activity_kinds'];
const followsShared = (src) => src?.settings?.follow !== false;
function chatCfg(src) {
	if (!followsShared(src)) return src.settings;
	return { ...src.settings, ...(S.data.chat_look?.look || {}) };
}
function lookOnly(cfg) {
	const o = {};
	for (const k of LOOK_KEYS) if (cfg[k] !== undefined) o[k] = cfg[k];
	return o;
}
let lookTimer = null, lookPatch = {};
// a look change: to the shared look, or to this chat's own
function patchLook(src, patch, { immediate = false } = {}) {
	if (!followsShared(src)) {
		patchSource(src.name, patch, { immediate });
		updateChatPreview();
		return;
	}
	S.data.chat_look = S.data.chat_look || { look: {} };
	Object.assign(S.data.chat_look.look, patch);
	Object.assign(lookPatch, patch);
	updateChatPreview();
	setSaved('Saving…', 'busy');
	clearTimeout(lookTimer);
	const flush = async () => {
		const p = lookPatch;
		lookPatch = {};
		const r = await runAction({ action: 'chat_look', patch: p }, { refresh: false });
		if (r?.chat_look && !Object.keys(lookPatch).length) S.data.chat_look = r.chat_look;
		setSaved(r ? 'Saved' : '', r ? 'ok' : '');
	};
	if (immediate) flush();
	else lookTimer = setTimeout(flush, 320);
}

// The preview: made-up chat drawn by the chat itself in this look (again while emotes load)
let prevTimer = null, prevSeq = 0;
function updateChatPreview(_animate = false, delay = 150) {
	clearTimeout(prevTimer);
	prevTimer = setTimeout(async () => {
		const img = $('#chatPrevImg');
		const src = currentSource();
		if (!img || !src || src.kind !== 'chat') return;
		const seq = ++prevSeq;
		const w = clamp(Number(src.settings.width) || 440, 200, 700);
		const hgt = clamp(Math.round(w * 1.1), 300, 600);
		img.classList.add('busy');
		try {
			const r = await doAction({ action: 'chat_preview', look: lookOnly(chatCfg(src)), w, h: hgt });
			if (seq !== prevSeq) return;
			if (r?.png) img.src = 'data:image/png;base64,' + r.png;
			if (r?.pending) updateChatPreview(false, 700);
		} catch { /* OBS closed: the page says so */ }
		if (seq === prevSeq) img.classList.remove('busy');
	}, delay);
}

// The card on top of the look sections: shared or its own, and who shares it
function buildLookSourceCard(src) {
	const shared = followsShared(src);
	const other = S.data.chat_look?.shared;
	return h('div', { class: 'card' },
		h('div', { class: 'card-body' },
			makeToggleRow('Use the shared look',
				shared ? 'Every Sintools Chat that uses it looks the same. Changes here change all of them.'
					: 'This chat has a look of its own. Turn this on to use the shared one again.',
				shared, (v) => {
					patchSource(src.name, { follow: v }, { immediate: true });
					renderChatRail(src);
					renderChatContent(src);
				}),
			shared && other ? h('div', { class: 'info-box' },
				h('b', { text: `Shared with ${other}. ` }),
				`${other}’s settings change this same look: a change here shows there too.`) : null,
			src.meta?.legacy ? h('div', { class: 'info-box' },
				'This is an older OBSPETS Chat. It draws natively now (no browser) and kept its look as its own. A new chat from Add Source is a Sintools Chat.') : null,
		),
	);
}

function renderChatRail(src) {
	const rail = $('#rail');
	const cfg = src.settings;

	const prevBox = h('div', { class: 'chat-preview-box bg-' + S.chatBg },
		h('img', { id: 'chatPrevImg', class: 'chat-prev-img', alt: 'Made-up chat in this chat’s look' }),
	);

	const bgs = [['stream', 'Stream'], ['dark', 'Dark'], ['checker', 'Grid'], ['light', 'Light']];
	const bgBtn = h('button', {
		type: 'button', class: 'small ghost',
		text: 'BG: ' + (bgs.find(([k]) => k === S.chatBg)?.[1] || 'Stream'),
		onclick: () => {
			const i = (bgs.findIndex(([k]) => k === S.chatBg) + 1) % bgs.length;
			S.chatBg = bgs[i][0];
			prevBox.className = 'chat-preview-box bg-' + S.chatBg;
			bgBtn.textContent = 'BG: ' + bgs[i][1];
		},
	});


	const testObsBtn = h('button', {
		type: 'button', class: 'small' + (cfg.test ? ' on' : ''),
		text: cfg.test ? 'Test in OBS: On' : 'Test in OBS',
		onclick: () => {
			const next = !cfg.test;
			patchSource(src.name, { test: next }, { immediate: true });
			renderChatRail(src);
			if (S.section === 'channels') renderChatContent(src);
		},
	});

	const stageCard = h('div', { class: 'stage-card' },
		prevBox,
		h('div', { class: 'stage-foot' },
			h('div', { class: 'stage-meta' },
				h('div', { class: 'stage-name', text: src.name }),
				h('div', { class: 'stage-sub', text: src.meta?.status || 'Live preview' }),
			),
			bgBtn,
		),
		h('div', { class: 'stage-foot', style: { justifyContent: 'space-between' } },
			h('span', { class: 'muted small num', text: `${cfg.width || 440} × ${cfg.height || 720} px` }),
			testObsBtn,
		),
	);

	const acct = S.data.account;
	const nav = h('nav', { class: 'rail-nav' }, ...CHAT_SECTIONS.map((sec) => {
		let right = null;
		if (sec.id === 'account') {
			if (acct.twitch_missing || acct.kick_missing || acct.youtube_missing) right = h('span', { class: 'nav-dot warn' });
			else if (acct.signed_in) right = h('span', { class: 'nav-dot' });
		}
		if (sec.id === 'hold' && chatCfg(src).automod_hold) {
			const waits = acct.signed_in && acct.automod_state === 'running';
			right = h('span', { class: 'nav-dot' + (waits ? '' : ' warn'), title: waits ? 'Waits for Auto mod' : 'Auto mod isn’t running: messages show at once' });
		}
		return h('button', {
			type: 'button',
			class: S.section === sec.id ? 'on' : '',
			onclick: () => { S.section = sec.id; renderChatRail(src); renderChatContent(src); },
		}, h('span', { text: sec.label }), right);
	}));

	rail.replaceChildren(stageCard, nav);
	updateChatPreview();
}

// ------------------------------------------------------------------ CHAT SECTIONS

function renderChatContent(src) {
	const box = $('#content');
	box.replaceChildren();
	switch (S.section) {
		case 'channels': box.append(...buildChatChannelsSection(src)); break;
		case 'text': box.append(...buildChatTextSection(src)); break;
		case 'background': box.append(...buildChatBgSection(src)); break;
		case 'emotes': box.append(...buildChatEmotesSection(src)); break;
		case 'hold': box.append(...buildChatHoldSection(src)); break;
		case 'filters': box.append(...buildChatFiltersSection(src)); break;
		case 'account': box.append(...buildAccountSection(src)); break;
	}
	box.append(buildResetFooter(src));
}

function buildChatChannelsSection(src) {
	const cfg = src.settings, look = chatCfg(src);
	const acct = S.data.account;

	const twIn = h('input', {
		type: 'text',
		value: cfg.channel || '',
		placeholder: acct.login ? `Signed in as ${acct.login}` : 'channel name or twitch.tv/…',
		oninput: () => patchSource(src.name, { channel: twIn.value }),
	});
	const kkIn = h('input', {
		type: 'text',
		value: cfg.kick || '',
		placeholder: acct.kick_login ? `Signed in as ${acct.kick_login}` : 'channel name or kick.com/…',
		oninput: () => patchSource(src.name, { kick: kkIn.value }),
	});
	const wIn = h('input', {
		type: 'number', min: 50, max: 8192, value: Number(cfg.width) || 440,
		onchange: () => {
			const v = clamp(Number(wIn.value) || 440, 50, 8192);
			wIn.value = v;
			patchSource(src.name, { width: v }, { immediate: true });
			renderChatRail(src);
		},
	});
	const hIn = h('input', {
		type: 'number', min: 50, max: 8192, value: Number(cfg.height) || 720,
		onchange: () => {
			const v = clamp(Number(hIn.value) || 720, 50, 8192);
			hIn.value = v;
			patchSource(src.name, { height: v }, { immediate: true });
			renderChatRail(src);
		},
	});

	const chCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Channels' }),
			h('span', { class: 'card-desc', text: src.meta?.status || 'Leave blank to use your signed-in channel' }),
		),
		h('div', { class: 'card-body' },
			makeRow('Twitch channel', 'Blank follows the account you signed in with.', twIn),
			makeRow('Kick channel', 'Blank follows your signed-in Kick account.', kkIn),
			makeToggleRow('Show YouTube chat',
				(acct.yt_login ? `Your channel’s live chat (${acct.yt_name || acct.yt_login}), while you’re live. Only the channel you signed in with.`
					: 'Sign in with YouTube (Account) to show your YouTube live chat.') + ' ' + YT_LIMITED_NOTE,
				cfg.youtube !== false, (v) => patchSource(src.name, { youtube: v }, { immediate: true })),
			makeToggleRow('Show test messages in OBS', 'Sample lines in OBS, to position and size it.',
				!!cfg.test, (v) => { patchSource(src.name, { test: v }, { immediate: true }); renderChatRail(src); }),
			makeToggleRow('Load recent history', 'Shows the channel’s last few messages when OBS starts (Twitch, Kick and YouTube).',
				!!look.history, (v) => patchLook(src, { history: v }, { immediate: true })),
		),
	);

	const layoutCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Box & Flow' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeRow('Size (px)', null,
				h('div', { class: 'inline-stretch' }, wIn, h('span', { class: 'muted', text: '×' }), hIn),
			),
			makeSegRow('Direction', null, [
				['up', 'Bottom up'],
				['down', 'Top down'],
			], look.order || 'up', (v) => patchLook(src, { order: v }, { immediate: true })),
			makeSegRow('Alignment', null, [
				['left', 'Left'],
				['right', 'Right'],
			], look.align || 'left', (v) => patchLook(src, { align: v }, { immediate: true })),
			makeSegRow('Animation', null, [
				['slide', 'Slide'],
				['fade', 'Fade'],
				['pop', 'Pop'],
				['none', 'None'],
			], look.anim || 'slide', (v) => { patchLook(src, { anim: v }, { immediate: true }); }),
			makeSliderRow('Max messages', 'The oldest go when there are more.', {
				value: Number(look.max ?? 14), min: 1, max: 100, step: 1,
				format: (v) => String(v),
				parse: (t) => (/^\d+$/.test(t) ? Number(t) : NaN),
				onChange: (v, imm) => patchLook(src, { max: v }, { immediate: imm }),
			}),
			makeSliderRow('Fade out after', null, {
				value: Number(look.fade ?? 0), min: 0, max: 600, step: 1,
				format: (v) => (v === 0 ? 'Never' : v < 60 ? `${v} s` : `${Math.floor(v / 60)} min${v % 60 ? ` ${v % 60} s` : ''}`),
				parse: parseSeconds,
				onChange: (v, imm) => patchLook(src, { fade: v }, { immediate: imm }),
			}),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Channels & Layout' }),
				null,
			),
		),
		chCard,
		layoutCard,
	];
}

function buildChatTextSection(src) {
	const cfg = chatCfg(src);

	const custom = cfg.theme === 'custom';
	const themeCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' }, h('h3', { text: 'Look' }), null),
		h('div', { class: 'card-body' },
			makeSegRow('Style', 'Paper and Ink are chips with a brush-pen name. Custom is your font, colors and background.', [
				['paper', 'Paper'],
				['ink', 'Ink'],
				['custom', 'Custom'],
			], cfg.theme || 'paper', (v) => { patchLook(src, { theme: v }, { immediate: true }); renderChatContent(src); }),
		),
	);

	const textCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Typography' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeFontRow('Font', custom ? null : 'Paper and Ink draw names with a brush and text in Segoe UI: only the size counts there.',
				{ face: cfg.font || 'Segoe UI', size: cfg.size || 22, flags: (cfg.bold ? 1 : 0) | (cfg.italic ? 2 : 0) },
				(f, imm) => patchLook(src, { font: f.face, size: f.size, bold: !!(f.flags & 1), italic: !!(f.flags & 2) }, { immediate: imm })),
			!custom ? null : makeColorRow('Message color', null, cfg.text_color ?? 0xFFDEE4EC, {
				onChange: (v, imm) => patchLook(src, { text_color: v }, { immediate: imm }),
			}),
			!custom ? null : makeSliderRow('Outline', null, {
				value: Number(cfg.outline ?? 3), min: 0, max: 8, step: 1,
				format: (v) => (v === 0 ? 'Off' : `${v} px`),
				onChange: (v, imm) => patchLook(src, { outline: v }, { immediate: imm }),
			}),
			!custom ? null : makeColorRow('Outline color', null, cfg.outline_color ?? 0xFF050303, {
				onChange: (v, imm) => patchLook(src, { outline_color: v }, { immediate: imm }),
			}),
			!custom ? null : makeToggleRow('Drop shadow', null,
				cfg.shadow !== false, (v) => patchLook(src, { shadow: v }, { immediate: true })),
		),
	);

	const namesCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Names & Badges' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeSegRow('Name colors', null, [
				['twitch', 'Chatter colors'],
				['one', 'One color'],
			], cfg.name_colors || 'twitch', (v) => patchLook(src, { name_colors: v }, { immediate: true })),
			makeColorRow('Name color', 'For “One color”, and chatters without a color.', cfg.name_color ?? 0xFFDBC1A6, {
				onChange: (v, imm) => patchLook(src, { name_color: v }, { immediate: imm }),
			}),
			makeToggleRow('Keep dark names readable', 'Brightens chatter colors too dark to read.',
				cfg.readable !== false, (v) => patchLook(src, { readable: v }, { immediate: true })),
			makeToggleRow('Badges', null,
				cfg.badges !== false, (v) => patchLook(src, { badges: v }, { immediate: true })),
			makeToggleRow('Pronouns', 'From alejo.io, on Twitch.',
				!!cfg.pronouns, (v) => patchLook(src, { pronouns: v }, { immediate: true })),
			makeToggleRow('Colon after name', null,
				!!cfg.colon, (v) => patchLook(src, { colon: v }, { immediate: true })),
			makeToggleRow('Name on its own line', null,
				!!cfg.name_line, (v) => patchLook(src, { name_line: v }, { immediate: true })),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Text & Names' }),
				null,
			),
		),
		buildLookSourceCard(src),
		themeCard,
		textCard,
		namesCard,
	];
}

function buildChatBgSection(src) {
	const cfg = chatCfg(src);

	const card = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Background & Spacing' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeSegRow('Style', null, [
				['none', 'None'],
				['box', 'Per message'],
				['panel', 'Whole panel'],
			], cfg.bg || 'none', (v) => patchLook(src, { bg: v }, { immediate: true })),
			makeColorRow('Color & opacity', null, cfg.bg_color ?? 0xB0140F0F, {
				withAlpha: true,
				onChange: (v, imm) => patchLook(src, { bg_color: v }, { immediate: imm }),
			}),
			makeSliderRow('Corner radius', null, {
				value: Number(cfg.radius ?? 8), min: 0, max: 60, step: 1,
				format: (v) => `${v} px`,
				onChange: (v, imm) => patchLook(src, { radius: v }, { immediate: imm }),
			}),
			makeSliderRow('Padding', null, {
				value: Number(cfg.padding ?? 8), min: 0, max: 60, step: 1,
				format: (v) => `${v} px`,
				onChange: (v, imm) => patchLook(src, { padding: v }, { immediate: imm }),
			}),
			makeSliderRow('Message gap', null, {
				value: Number(cfg.gap ?? 6), min: 0, max: 60, step: 1,
				format: (v) => `${v} px`,
				onChange: (v, imm) => patchLook(src, { gap: v }, { immediate: imm }),
			}),
		),
	);

	const note = cfg.theme === 'custom' ? null : h('div', { class: 'info-box' },
		'Paper and Ink draw their own chips. Background, corners and padding are for the Custom style (Text & Names → Look).');
	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Background' }),
				null,
			),
		),
		note,
		card,
	];
}

function buildChatEmotesSection(src) {
	const cfg = chatCfg(src);

	const emotesCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Emotes' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeToggleRow('7TV emotes', null,
				cfg.emotes_7tv !== false, (v) => patchLook(src, { emotes_7tv: v }, { immediate: true })),
			makeToggleRow('BetterTTV emotes', null,
				cfg.emotes_bttv !== false, (v) => patchLook(src, { emotes_bttv: v }, { immediate: true })),
			makeToggleRow('FrankerFaceZ emotes', null,
				cfg.emotes_ffz !== false, (v) => patchLook(src, { emotes_ffz: v }, { immediate: true })),
			makeSliderRow('Emote size', 'Relative to the font size.', {
				value: Number(cfg.emote_scale ?? 100), min: 50, max: 200, step: 5,
				format: (v) => `${v}%`,
				onChange: (v, imm) => patchLook(src, { emote_scale: v }, { immediate: imm }),
			}),
			makeToggleRow('Bigger emote-only messages', null,
				cfg.big_emotes !== false, (v) => patchLook(src, { big_emotes: v }, { immediate: true })),
		),
	);

	const hlCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Highlights & Accents' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeToggleRow('Role stripe', 'Beside broadcaster, mod and VIP messages.',
				cfg.roles !== false, (v) => patchLook(src, { roles: v }, { immediate: true })),
			makeColorRow('Role stripe color', null, cfg.role_color ?? 0xFF3C48E0, {
				onChange: (v, imm) => patchLook(src, { role_color: v }, { immediate: imm }),
			}),
			makeToggleRow('Highlight mentions', 'Messages that @mention you.',
				cfg.mentions !== false, (v) => patchLook(src, { mentions: v }, { immediate: true })),
			makeColorRow('Mention color', 'Also used for the First tag.', cfg.mention_color ?? 0xFF3CB4F0, {
				onChange: (v, imm) => patchLook(src, { mention_color: v }, { immediate: imm }),
			}),
			makeToggleRow('Highlighted messages', 'Twitch’s “Highlight my message” reward.',
				cfg.highlights !== false, (v) => patchLook(src, { highlights: v }, { immediate: true })),
			makeToggleRow('First-time chatter tag', null,
				cfg.first !== false, (v) => patchLook(src, { first: v }, { immediate: true })),
			makeToggleRow('Show what replies reply to', null,
				cfg.replies !== false, (v) => patchLook(src, { replies: v }, { immediate: true })),
			makeToggleRow('Color /me messages', 'In the chatter’s name color.',
				cfg.me_color !== false, (v) => patchLook(src, { me_color: v }, { immediate: true })),
		),
	);

	// Stream activity as lines of their own (look.hpp: activity, activity_kinds; ACTIVITY_KINDS there)
	const ACT_KINDS = [['follow', 'Follows'], ['sub', 'Subs'], ['resub', 'Resubs'], ['gift', 'Gift subs'], ['bomb', 'Gift bombs'],
		['raid', 'Raids'], ['bits', 'Cheers'], ['kicks', 'Kicks'], ['host', 'Hosts'], ['redeem', 'Redemptions'],
		['unlock', 'Emote unlocks'], ['hype', 'Hype trains'], ['power', 'Power-ups'], ['charity', 'Charity'], ['tip', 'Tips'],
		['shoutout', 'Shoutouts'], ['streak', 'Watch streaks'], ['ad', 'Ad breaks']];
	const withSintools = !!S.data.chat_look?.shared;
	const kinds = withSintools ? ACT_KINDS : ACT_KINDS.filter(([id]) => ['follow', 'sub', 'resub', 'gift', 'bomb', 'raid', 'bits', 'kicks', 'host', 'redeem'].includes(id));
	const actOn = new Set(String(cfg.activity_kinds ?? 'follow,sub,resub,gift,bomb,raid,bits,kicks,host,redeem,hype,charity,tip').split(',').filter(Boolean));
	const actPick = h('div', { class: 'react-chips pick-chips' },
		...kinds.map(([id, label]) => {
			const b = h('button', {
				type: 'button', class: 'rchip' + (actOn.has(id) ? ' on' : ''), text: label,
				onclick: () => {
					if (actOn.has(id)) actOn.delete(id); else actOn.add(id);
					b.classList.toggle('on', actOn.has(id));
					patchLook(src, { activity_kinds: ACT_KINDS.map(([x]) => x).filter((x) => actOn.has(x)).join(',') }, { immediate: true });
				},
			});
			return b;
		}));
	const actPickRow = makeRow('Which ones', 'Tap to show or hide each kind.', actPick);
	actPickRow.hidden = !cfg.activity;
	const actCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Stream activity' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeToggleRow('Show stream activity in the chat',
				'Follows, subs, raids, cheers and redemptions, each a line of its own among the messages.' +
				(withSintools ? ' It comes from Sintools\' Activity dock.' : ' (YouTube\'s Super Chats and memberships are in the chat already.)'),
				!!cfg.activity, (v) => { actPickRow.hidden = !v; patchLook(src, { activity: v }, { immediate: true }); }),
			actPickRow,
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Emotes & Highlights' }),
				null,
			),
		),
		emotesCard,
		hlCard,
		actCard,
	];
}

// "Wait for Auto mod" (automod_hold; ChatSource::make_config and chat.js hold())
function holdMaxText(acct) {   // the longest a message waits (hold_max in ChatSource::make_config)
	return gapText(clamp(Math.round(Number(acct.ai_gap) || 5) + 10, 15, 330));
}

// to another source's page: the first Pet's (or Chat's), on that section
function goToSource(kind, section) {
	const to = S.data.sources.find((x) => x.kind === kind);
	if (!to) return;
	S.section = section;
	if (S.selectedName === to.name) { renderApp(); return; }
	selectSource(to.name);
}

function buildChatHoldSection(src) {
	const cfg = chatCfg(src);
	const acct = S.data.account;
	const on = !!cfg.automod_hold;
	const hasPet = S.data.sources.some((x) => x.kind === 'pet');
	const amBtn = hasPet ? h('button', { type: 'button', class: 'small', text: 'Auto mod settings', onclick: () => goToSource('pet', 'automod') }) : null;

	let state = null;
	if (on && !acct.signed_in) {
		state = h('div', { class: 'info-box warn inline' },
			h('span', { class: 'grow', text: 'Auto mod runs on your Stream Tools account, so messages show at once until you sign in.' }),
			h('button', { type: 'button', class: 'small', text: 'Go to Account', onclick: () => { S.section = 'account'; renderChatRail(src); renderChatContent(src); } }),
		);
	} else if (on && acct.automod_state === 'running') {
		state = h('div', { class: 'am-state ok' },
			h('span', { class: 'am-dot' }),
			h('span', { class: 'grow' }, h('b', { text: 'Waiting for Auto mod. ' }), 'New messages show once it has checked them.'),
		);
	} else if (on) {
		const why = acct.automod_state === 'off' ? 'It’s off.'
			: (AUTOMOD_STOPPED[acct.automod_state] || [acct.automod_detail || ''])[0];
		state = h('div', { class: 'am-state err' },
			h('span', { class: 'am-dot' }),
			h('span', { class: 'grow' }, h('b', { text: 'Auto mod isn’t running, so messages show at once. ' }), why),
			amBtn,
		);
	}

	const card = h('div', { class: 'card' },
		h('div', { class: 'card-body' },
			makeToggleRow('Wait for Auto mod',
				'New messages stay off stream until Auto mod has checked them, so what it deletes never shows. Adds a short delay, about a second.',
				on, (v) => {
					patchLook(src, { automod_hold: v }, { immediate: true });
					renderChatRail(src);
					renderChatContent(src);
				}),
			state,
			h('div', { class: 'info-box' },
				'You, your mods and your VIPs show at once: Auto mod never checks them. So does chat from a channel you’re not signed in with. ',
				'Messages wait longer when checks are further apart (“Check new chat every”, in a Pet’s Reactions & AI). ',
				`If no check answers within ${holdMaxText(acct)}, a message shows anyway.`),
			on ? null : h('div', { class: 'info-box inline' },
				h('span', { class: 'grow', text: 'What Auto mod deletes, and whether a pet rips it out, is set on a Pet.' }),
				amBtn),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Auto mod' }),
				h('p', { class: 'sec-sub', text: 'Keep chat off stream until Auto mod has checked it.' }),
			),
		),
		card,
	];
}

function buildChatFiltersSection(src) {
	const cfg = chatCfg(src);

	const usersIn = h('textarea', {
		rows: 2,
		value: cfg.hide_users ?? S.data.default_bots ?? '',
		placeholder: 'nightbot, streamelements, fossabot…',
		oninput: () => patchLook(src, { hide_users: usersIn.value }),
	});

	const wordsIn = h('textarea', {
		rows: 2,
		value: cfg.words || '',
		placeholder: 'word1, word2, phrase…',
		oninput: () => patchLook(src, { words: wordsIn.value }),
	});

	const filtersCard = h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Moderation & Noise Filters' }),
			null,
		),
		h('div', { class: 'card-body' },
			makeRow('Hide these users', 'Comma-separated, usually bots.',
				h('div', { style: { width: '100%' } },
					usersIn,
					h('div', { class: 'inline', style: { marginTop: '6px', justifyContent: 'flex-end' } },
						h('button', {
							type: 'button', class: 'small ghost', text: 'Restore default bots',
							onclick: () => {
								usersIn.value = S.data.default_bots || '';
								patchLook(src, { hide_users: usersIn.value }, { immediate: true });
							},
						}),
					),
				), 'stack',
			),
			makeToggleRow('Hide !commands', null,
				cfg.hide_commands !== false, (v) => patchLook(src, { hide_commands: v }, { immediate: true })),
			makeToggleRow('Hide messages with links', null,
				!!cfg.hide_links, (v) => patchLook(src, { hide_links: v }, { immediate: true })),
			makeRow('Blocked words', 'Comma-separated.', wordsIn, 'stack'),
			makeSegRow('When a blocked word appears', null, [
				['hide', 'Hide message'],
				['mask', 'Turn into ***'],
			], cfg.words_mode === 'censor' ? 'mask' : (cfg.words_mode || 'hide'), (v) => patchLook(src, { words_mode: v }, { immediate: true })),
		),
	);

	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Filters & CSS' }),
				null,
			),
		),
		filtersCard,
	];
}

// ------------------------------------------------------------------ ACCOUNT SECTION (SHARED)

function buildAccountCard(src) {
	const acct = S.data.account;
	const ytState = {
		on_air: 'Reading your live chat',
		looking: 'Waiting for you to go live',
		idle: 'Looks for your live stream once OBS streams',
		quota: 'Paused: today’s YouTube allowance is used up',
		not_enabled: 'Turn on live streaming in YouTube Studio',
		error: 'YouTube refused. Trying again soon',
	}[acct.youtube_chat] || 'Connecting…';

	// One card per platform. One sign-in serves OBSPETS and Sintools: a platform signed in with in
	// Sintools shows here too ("shared"), and a sign-in here is for Sintools too (acct.both). A Sintools
	// sign-in from before they were shared needs one more OK to be used here ("theirs").
	const pfCard = (pf, name, o) => {
		const shared = !!acct[pf + '_shared'];
		const login = o.login;
		// (lent by Sintools, but this OBS isn't signed in to Stream Tools yet: one OK does that)
		const theirs = acct[pf + '_theirs'] || (shared && !acct.signed_in ? login : '');
		const connected = !!login && !(shared && !acct.signed_in);
		const missing = connected ? acct[pf + '_missing'] : '';
		const sub = connected ? null
			: theirs ? h('span', {}, 'Signed in as ', h('b', { text: theirs }), ' in Sintools.')
			: h('span', { class: 'muted', text: o.what + (acct.both ? ' Signs in Sintools too.' : '') });
		let label, primary;
		if (connected) {
			label = missing ? `Re-authorize ${name}` : shared ? '' : `Reconnect ${name}`;
			primary = !!missing;
		} else {
			label = theirs ? 'Use in OBSPETS' : `Sign in with ${name}`;
			primary = true;
		}
		return h('div', { class: 'platform-card' + (connected ? ' connected' : '') },
			h('div', { class: 'platform-top' },
				h('div', { class: 'platform-name' }, h('span', { class: 'pdot ' + pf }), name),
				h('span', { class: 'pstatus' + (o.live ? ' live' : ''), text: connected ? o.status : 'Not linked' }),
			),
			h('div', { class: 'platform-user' }, connected ? o.shown : sub),
			connected && shared ? h('div', { class: 'small muted', text: 'Signed in in Sintools. One sign-in for both.' }) : null,
			theirs ? h('div', { class: 'small muted', text: `Allow OBSPETS to use it too: ${name} asks once more.` }) : null,
			...(o.extra || []),
			missing ? h('div', { class: 'small', style: { color: 'var(--warn)' }, text: missing }) : null,
			label ? h('div', { class: 'inline' },
				h('button', {
					type: 'button',
					class: primary ? 'primary small' : 'small',
					disabled: acct.linking,
					text: label,
					onclick: () => runAction({ action: 'sign_in', platform: pf }),
				}),
			) : null,
		);
	};

	const twCard = pfCard('twitch', 'Twitch', {
		login: acct.login, shown: `@${acct.login}`, live: acct.twitch_live,
		status: acct.twitch_live ? 'Linked' : 'Connecting…',
		what: 'Alerts, channel points, badges & chat reactions.',
	});
	const kkCard = pfCard('kick', 'Kick', {
		login: acct.kick_login, shown: `@${acct.kick_login}`, live: acct.kick_live,
		status: acct.kick_live ? 'Linked' : 'Connecting…',
		what: 'Alerts, Kicks, channel rewards & chat reactions.',
	});
	const ytConnected = !!acct.yt_login && !(acct.youtube_shared && !acct.signed_in);
	const ytCard = pfCard('youtube', 'YouTube', {
		login: acct.yt_login, shown: acct.yt_name || acct.yt_login, live: acct.youtube_chat === 'on_air',
		status: acct.youtube_live ? 'Linked' : 'Connecting…',
		what: 'Subscribers, members, Super Chats & chat reactions. No channel points on YouTube.',
		extra: [
			h('div', { class: 'small muted', text: ytConnected ? ytState : YT_DELETE_NOTE }),
			h('div', { class: 'small muted', text: YT_LIMITED_NOTE }),
		],
	});

	const kids = [h('div', { class: 'platform-grid' }, twCard, kkCard, ytCard)];

	if (acct.message && !acct.linking) {
		kids.push(h('div', { class: 'info-box', style: { marginTop: '12px' }, text: acct.message }));
	}

	if (acct.signed_in && src?.kind === 'pet') {
		for (const kind of Object.keys(REWARD_KINDS)) {
			const box = rewardStatusBox(src, kind, true);
			if (box) kids.push(box);
		}
	}

	const footActions = h('div', { class: 'inline', style: { marginTop: '14px', justifyContent: 'space-between' } },
		S.data.backend ? h('a', {
			class: 'btn small ghost',
			href: S.data.backend + '/streamtools/obspets',
			target: '_blank', rel: 'noopener',
			text: 'Manage on sindruid.com ↗',
		}) : h('span'),
		acct.signed_in ? h('button', {
			type: 'button', class: 'small danger', text: 'Sign out',
			onclick: () => confirmModal('Sign out of OBSPETS?', 'This signs OBSPETS out in this OBS only' + (acct.both ? ', and Sintools out of what was signed in here' : '') + '. Your Stream Tools account keeps Twitch, Kick and YouTube, and other OBS stay signed in. To remove one from your account, disconnect it on sindruid.com. Your pet settings and custom characters are kept.', 'Sign out', () => {
				runAction({ action: 'sign_out' }, { okToast: 'Signed out' });
			}),
		}) : null,
	);
	kids.push(footActions);
	// (/update/uninstall.js opens its dialog for any [data-uninstall] button)
	kids.push(h('div', { class: 'uninstall-row' },
		h('button', { type: 'button', class: 'small ghost', 'data-uninstall': true, text: 'Uninstall OBSPETS…' })));

	return h('div', { class: 'card' },
		h('div', { class: 'card-hd' },
			h('h3', { text: 'Connected accounts' }),
			h('span', { class: 'card-desc', text: `OBSPETS v${S.data.version || ''}` }),
		),
		h('div', { class: 'card-pad' }, ...kids),
	);
}

function buildAccountSection(src) {
	return [
		h('div', { class: 'sec-head' },
			h('div', {},
				h('h2', { class: 'sec-title', text: 'Account' }),
				h('p', { class: 'sec-sub', text: 'One sign-in for every pet and chat source.' }),
			),
		),
		buildAccountCard(src),
	];
}

// ------------------------------------------------------------------ reset footer & modal

function buildResetFooter(src) {
	const what = src.kind === 'pet' ? 'pet' : 'chat box';
	const kept = src.kind === 'pet' ? 'Your account and custom characters are kept.' : 'Your account is kept.';
	return h('div', { class: 'danger-zone' },
		h('div', {},
			h('div', { class: 'row-label', text: `Reset all settings for “${src.name}”` }),
			h('div', { class: 'row-hint', text: `Puts every setting on this ${what} back to how it was when you first added it. ${kept}` }),
		),
		h('button', {
			type: 'button', class: 'danger small', text: 'Reset settings…',
			onclick: () => confirmModal(
				`Reset all settings for “${src.name}”?`,
				`Every setting you changed on this ${what} goes back to its default. This can’t be undone. ${kept}`,
				'Reset settings',
				() => runAction({ action: 'reset_defaults', source: src.name }, { okToast: `“${src.name}” reset to defaults` }),
				{ danger: true, typeToConfirm: src.name },
			),
		}),
	);
}

// typeToConfirm: the OK button stays off until this is typed (for what can't be undone)
function confirmModal(title, sub, okText, onOk, { danger = false, typeToConfirm = '' } = {}) {
	const modal = $('#modal');
	const dlg = $('#dialog');
	S.galleryCanvases = [];
	const ok = h('button', {
		type: 'button', class: danger ? 'danger' : 'primary', text: okText,
		disabled: !!typeToConfirm,
		onclick: () => { if (ok.disabled) return; closeModal(); onOk(); },
	});
	const typed = typeToConfirm ? h('input', {
		type: 'text', autocomplete: 'off', spellcheck: false, placeholder: typeToConfirm,
		style: { width: '100%', marginTop: '4px' },
		oninput: () => { ok.disabled = typed.value.trim() !== typeToConfirm.trim(); },
		onkeydown: (e) => { if (e.key === 'Enter') ok.click(); },
	}) : null;
	dlg.replaceChildren(
		h('h2', { text: title }),
		h('p', { class: 'sub', text: sub }),
		typed ? h('label', { class: 'sub', style: { display: 'block' } }, 'Type ', h('b', { text: typeToConfirm }), ' to confirm:', typed) : null,
		h('div', { class: 'actions' },
			h('button', { type: 'button', text: 'Cancel', onclick: closeModal }),
			ok,
		),
	);
	modal.hidden = false;
	typed?.focus();
}

function closeModal() {
	$('#modal').hidden = true;
	S.galleryCanvases = [];
}

// ------------------------------------------------------------------ animation loop

function frameLoop(ms) {
	if (S.view !== 'sources') return requestAnimationFrame(frameLoop);
	const t = ms / 1000;

	// Main pet stage
	if (S.stageCanvas && S.data) {
		const src = currentSource();
		if (src?.kind === 'pet') {
			const c = S.stageCanvas;
			const ctx = c.getContext('2d');
			ctx.clearRect(0, 0, c.width, c.height);
			// subtle floor line
			ctx.fillStyle = 'rgba(255,255,255,0.06)';
			ctx.fillRect(0, c.height - 20, c.width, 1);

			const nPets = clamp(Number(src.settings.pets) || 1, 1, MAX_PETS);
			const animName = STAGE_ANIMS[S.stageAnimIdx] || 'idle';
			const slotW = c.width / nPets;
			for (let i = 0; i < nPets; i++) {
				const id = slotPackId(src, i);
				const cx = slotW * (i + 0.5);
				// soft shadow
				ctx.fillStyle = 'rgba(0,0,0,0.45)';
				ctx.beginPath();
				ctx.ellipse(cx, c.height - 20, Math.min(28, slotW * 0.22), 5, 0, 0, Math.PI * 2);
				ctx.fill();
				drawPackSprite(ctx, id, cx, c.height - 20, Math.min(132, slotW - 12), c.height - 34, t + i * 0.37, animName, src.settings[slotKey('hat', i)] !== false);
			}
		}
	}

	// Pet slot thumbnails
	for (const item of S.thumbCanvases) {
		const c = item.canvas;
		const ctx = c.getContext('2d');
		ctx.clearRect(0, 0, c.width, c.height);
		drawPackSprite(ctx, item.packId, c.width / 2, c.height - 6, c.width - 8, c.height - 10, t, 'idle');
	}

	// the Movement section: the pet hovering with its wings
	for (const item of S.flyCanvases) if (item.canvas.isConnected) drawFlyingPet(item.canvas, item.src, item.slot, t);

	// Character gallery thumbnails
	for (const item of S.galleryCanvases) {
		const c = item.canvas;
		const ctx = c.getContext('2d');
		ctx.clearRect(0, 0, c.width, c.height);
		drawPackSprite(ctx, item.packId, c.width / 2, c.height - 8, c.width - 12, c.height - 14, t, 'idle');
	}

	requestAnimationFrame(frameLoop);
}

// ------------------------------------------------------------------ boot

async function loadFonts() {
	try {
		const res = await api('fonts');
		S.fonts = res.fonts || [];
	} catch { /* optional */ }
}

function wireEvents() {
	$('#modal').addEventListener('click', (e) => {
		if (e.target === $('#modal')) closeModal();
	});
	document.addEventListener('keydown', (e) => {
		if (e.key === 'Escape' && !$('#modal').hidden) closeModal();
	});
	window.addEventListener('focus', () => {
		if (S.data && S.view === 'sources') refreshState({ preserveFocus: true }).catch(() => {});
	});
	window.addEventListener('hashchange', route);
	for (const b of document.querySelectorAll('#viewSwitch button')) b.addEventListener('click', () => goView(b.dataset.view));
}

// The Update card (/update/update.js): send edits still waiting before OBS closes for an update
// (and the character editor's, once it's loaded)
window.OBSPET_UPDATE_HOOKS = {
	async beforeUpdate() {
		for (const name of [...S.pendingPatches.keys()]) await flushPatch(name);
		if ($('#saved').classList.contains('err')) throw new Error("a setting didn't save");
		await window.OBSPET_EDITOR?.beforeUpdate();
	},
	canReload: () => S.pendingPatches.size === 0 && (window.OBSPET_EDITOR?.canReload() ?? true),
};

async function start() {
	wireEvents();
	requestAnimationFrame(frameLoop);
	if (KEY) route();

	if (!KEY) {
		$('#viewSwitch').hidden = true;
		$('#app').hidden = true;
		$('#emptyState').hidden = false;
		$('#emptyState').replaceChildren(h('div', { class: 'empty-box' },
			h('h2', { text: 'Open Settings from OBS' }),
			h('p', { text: 'Open your OBSPETS or Sintools Chat source properties in OBS and click “Open settings” (or Tools → OBSPETS: Settings).' }),
		));
		return;
	}

	watchObs();
	try {
		await Promise.all([refreshState({ check: true }), loadFonts()]);
	} catch (err) {
		if (obsGoneWhy) return;   // (it says why already, and comes back by itself)
		$('#app').hidden = true;
		$('#emptyState').hidden = false;
		$('#emptyState').replaceChildren(h('div', { class: 'empty-box' },
			h('h2', { text: "Couldn't reach OBS" }),
			h('p', { text: `Make sure OBS Studio is still running. (${err.message})` }),
			h('div', { class: 'empty-actions' },
				h('button', { type: 'button', class: 'primary', text: 'Retry', onclick: () => location.reload() }),
			),
		));
	}
}

start();
