-- Frost: Nova the husky (LuizMelo's Pet Dogs Pack, CC0) as a little ice dragon, bundled with OBSPETS.
-- Dragon wings come out only while it flies. See LICENSE.txt. To change it, open it in OBSPETS
-- Settings, Characters (a change saves your own copy). Each pet can change how it flies in
-- OBSPETS Settings, Sources, Movement; its wings in Characters, Movement.
return {
	name = "Frost",
	describe = "a midnight-blue siberian husky with amber eyes and icy dragon wings, pixel art",
	pronouns = "they",
	personality = "a little dragon at heart: dramatic and loud, talks back, loves the cold, a good howl and showing off its wings",
	sheet = "sheet.png",
	cell = { 46, 46 },
	faces = "right",
	-- Nova's coat turned midnight blue, and dragon eyes
	recolor = { ["#2a2b2b"] = "#27303e", ["#191a1a"] = "#171c27", ["#4a5454"] = "#47576b", ["#069d9d"] = "#f2a33a" },

	anims = {
		idle = { row = 0, frames = 10, fps = 7 },
		look = { row = 1, col = 2, frames = 1, fps = 1 },
		clean = { row = 2, frames = 4, fps = 6 },
		clean2 = { row = 3, frames = 4, fps = 6 },
		walk = { row = 4, frames = 8, fps = 10 },
		run = { row = 5, frames = 8, fps = 13 },
		sleep = { row = 6, frames = 1, fps = 1 },
		paw = { cells = { { 2, 8 }, { 4, 8 }, { 6, 8 }, { 4, 8 } }, fps = 10, whoosh = 1, hit = 2 },
		stretch = { cells = { { 0, 8 }, { 1, 8 }, { 2, 8 }, { 3, 8 }, { 4, 8 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 8, 8 }, { 9, 8 }, { 9, 8 }, { 9, 8 }, { 9, 8 }, { 9, 8 }, { 8, 8 }, { 7, 8 }, { 6, 8 }, { 5, 8 }, { 4, 8 }, { 3, 8 }, { 2, 8 }, { 1, 8 }, { 0, 8 } }, fps = 11 },
		call = { cells = { { 2, 1 }, { 0, 1 }, { 1, 1 }, { 0, 1 }, { 2, 1 } }, fps = 10 },
		beg = { cells = { { 0, 3 }, { 1, 3 }, { 2, 3 }, { 1, 3 } }, fps = 5 },
		scared = { row = 1, frames = 3, fps = 12 },
		angry = { row = 1, frames = 3, fps = 12 },
	},
	poses = {
		crouch = { row = 8, col = 6 },
		rise = { row = 5, col = 2 },
		fall = { row = 5, col = 4 },
		land = { row = 5, col = 7 },
		fly = { row = 5, col = 2 },   -- legs stretched out front and back, while its wings do the work
	},
	body = { half = 16, top = 24, top_asleep = 8, head = 13, paw = { 17, 8 }, shadow = 15 },

	-- how it flies (each pet can fly more or less in OBSPETS Settings, Sources, Movement)
	fly = {
		wings = "dragon",     -- dragon, bat, feather, fairy, or none (it floats)
		color = "#7db4de",    -- the membrane: icy blue
		edge = "#1f2633",     -- the bones and claws, like its dark coat
		size = 1,             -- the wings' span, times what suits its body
		often = 0.4,          -- 0: only when it jumps .. 1: as often as it walks about
		high = 0.6,           -- 0: just off the floor .. 1: up to the top of its box
		secs = 9,             -- how long a flight lasts, about
		jumps = true,         -- it flies wherever it would jump
		at = { 1, 18 },       -- where the wings join its back: forward of its middle, up from its feet
	},

	sound_set = "dog",
}
