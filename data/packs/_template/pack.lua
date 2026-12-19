-- An OBSPETS character pack. Copy this folder to %APPDATA%\obs-studio\plugin_config\obspet\packs,
-- rename it (names starting with "_" or "." are skipped), add your sprite sheet and sounds, and
-- fill this in. Pick it under Character and click "Reload character" after each edit. Problems
-- show under the list and in OBS's log.
--
-- Only `sheet` and `anims.idle` are required. A missing animation borrows another (look -> idle,
-- run -> walk, ...), so you can start with one row of idle frames.
--
-- This file is data only. Paths are relative to this folder.
return {
	-- The name in "viewer pet <name>" and in the channel-point reward ("Pet <name>"). A new
	-- Pet starts with it; its properties can change it per source.
	name = "Template",

	-- Optional, for chat moods (the Pet's AI reactions to chat). Leave them out for a generic
	-- "small pet" that is affectionate but proud. A personality set on sindruid.com/streamtools/obspets
	-- replaces this one. They only describe the pet: the AI still just picks one of its reactions.
	-- describe = "a small orange fox",              -- what it is, up to 160 characters
	-- pronouns = "she",                            -- "he", "she", "they" or "it" (default "they")
	-- personality = "playful and nosy, a show-off, easily bored, and scared of thunder",
	--                                              -- how it behaves, up to 500 characters

	-- The sprite sheet: a PNG with every frame in a grid of equal cells.
	sheet = "sheet.png",
	cell = { 32, 32 },     -- cell width and height in pixels. Motion scales with the height:
	                       -- a 64 px tall pet jumps twice as high as a 32 px one.
	faces = "right",       -- which way the drawings face ("right" or "left"); the Pet mirrors them
	feet = 0,              -- empty pixels between the feet and the bottom of the cell
	-- hue = 0,            -- degrees to turn the sheet's colors around the color wheel (-180..180)

	-- Animations. Each is one of:
	--   { row = 0, frames = 4, fps = 5 }            frames left to right along a row (row 0 = top)
	--   { row = 0, col = 4, frames = 4, fps = 5 }   ... starting at column 4
	--   { cells = { {0, 0}, {1, 0}, {0, 1} }, fps = 5 }   any cells, as {column, row}, in order
	-- Columns and rows count from 0. Or another one's name, to use it in this one's place:
	--   angry = "scared"
	-- A missing one borrows another, except beg, scared and angry: the chat reactions that need
	-- them stay off until it has them (or names a stand-in). So do Curious and Unimpressed without
	-- look, Zoomies without run, Naps without sleep, and Plays, Swats and Rips without paw.
	anims = {
		idle = { row = 0, frames = 4, fps = 5 },     -- sitting, breathing (required)
		look = { row = 1, frames = 4, fps = 5 },     -- looking around; also "listening"
		clean = { row = 2, frames = 4, fps = 7 },    -- content: grooming, panting (after alerts, petted)
		clean2 = { row = 3, frames = 4, fps = 7 },   -- a second content loop (idling, hearts)
		walk = { row = 4, frames = 8, fps = 10 },
		run = { row = 5, frames = 8, fps = 14 },
		sleep = { row = 6, frames = 4, fps = 3 },    -- lying down, z's float up from its head
		-- a swat. `whoosh`: the frame the swipe sound plays on; `hit`: the frame sparks fly off
		paw = { row = 7, frames = 6, fps = 9, whoosh = 2, hit = 3 },
		stretch = { row = 10, frames = 8, fps = 9 }, -- before a nap, turning its back on chat
		call = { row = 11, frames = 4, fps = 10 },   -- a bark or meow: plays only with its voice sound
		beg = { row = 12, frames = 4, fps = 4 },     -- sitting up for attention (Begs)
		scared = { row = 9, frames = 8, fps = 12 },  -- startled, puffed up (Startled, Scared)
		angry = "scared",                            -- cross at chat (Angry): here, scared stands in
	},

	-- Single frames held during jumps, as { row = .., col = .. }. Missing ones fall back:
	-- crouch -> the first idle frame, rise -> crouch, fall -> rise, land -> crouch.
	-- spin (not a jump) is the frame the spin reward turns into 3D; missing: the first idle frame.
	poses = {
		crouch = { row = 8, col = 4 },   -- crouched before a jump, and the wiggle before a pounce
		rise = { row = 8, col = 1 },     -- going up
		fall = { row = 8, col = 2 },     -- coming down
		land = { row = 8, col = 5 },     -- touching down
		-- spin = { row = 4, col = 0 },  -- side on spins best (a walk frame, say)
		-- fly = { row = 6, col = 2 },   -- held while it flies, wings out (left out: rise, then fall)
	},

	-- Where things sit on the body, in sprite pixels from the middle of the cell's bottom edge
	-- (leave out to scale the defaults, shown here for a 32 px cell, to your cell height):
	body = {
		half = 9,          -- half the body's width: how close it gets to things it walks round
		top = 15,          -- the top of its head: hearts, "!" and "?" go above this
		top_asleep = 10,   -- ... while it sleeps (z's)
		head = 3,          -- how far its head is in front of its middle
		paw = { 9, 8 },    -- where a swat lands: forward, up
		shadow = 6,        -- half the shadow's width
	},

	-- Walking and running speed, in sprite pixels a second (defaults for a 32 px cell).
	speed = { walk = 24, run = 70 },

	-- Sounds, by role. Each is a file, a list of files (one is picked at random, never the same
	-- twice running), the name of another role to share its files, or false for silence. A role
	-- you leave out plays OBSPETS's built-in sound for it, from `sound_set`.
	-- Use .wav files: stereo 48 kHz at about -38 LUFS (voice) and -41 LUFS (foley)
	-- sits well under a stream. (OBSPETS plays only .wav.)
	sound_dir = "sounds",   -- where the files are, relative to this folder (default: right here)
	sound_set = "default",  -- built-in sounds for roles left out: "default" (soft calls that suit
	                        -- any pet), "cat" (meows, a purr, a hiss),
	                        -- "dog" (woofs, whines, a growl) or "none" (silence)
	sounds = {
		-- voice
		pet = "purr.wav",                -- a channel-point pet, love from chat (plays while asleep too)
		notice = { "mew1.wav", "mew2.wav" },   -- a follow, bits, a raid starting, a greeting
		cheer = "happy.wav",             -- a sub, a gift, the raid's welcome
		question = "chirp.wav",          -- curious, startled
		plead = "beg.wav",               -- wants attention
		angry = "hiss.wav",              -- angry or scared
		-- foley (the body)
		swipe = "swipe.wav",             -- each swat
		land = "land.wav",               -- landing a jump
		pounce = "land",                 -- a heavier landing (here: the same files as land)
		fling = "whoosh.wav",            -- a chat message it yanked, flying off
		pop = "pop.wav",                 -- ... and bursting; a hat going on or off
		-- party = "party.wav",          -- a raid's confetti (left out, as here: OBSPETS's own popper)
	},

	-- Colors of what it draws around itself, as "#rrggbb".
	colors = {
		heart = "#c42a1f", glint = "#ece4de",   -- hearts, and the little shine on them
		bang = "#f8c934",                         -- the "!" for alerts
		anger = "#db3329",                        -- the anger mark
		mark = "#ece4de", dots = "#ece4de",      -- "?", and "..." (dots: the same as mark if left out)
		note = "#f8c934", note2 = "#ece4de",      -- music notes (vibing)
		spark = "#ece4de", z = "#ece4de",
	},

	-- How it gets about, each 1 as most pets: how high it jumps (0.3 .. 2.5), and how often it hops
	-- on the spot, climbs up onto things and runs rather than walks (0 never .. 3).
	-- move = { jump = 1, hops = 1, climbs = 1, runs = 1 },

	-- Flying: wings that come out only while it flies. Leave it out and it stays on the ground
	-- (each pet can still be set to fly in OBSPETS Settings, Sources, Movement). Every field is optional.
	-- fly = {
	--	wings = "dragon",   -- dragon, bat, feather, fairy, own (wings.png, below), or none (it floats)
	--	color = "#7db4de", edge = "#1f2633",   -- the wings, and their bones or feather lines
	--	often = 0.35,       -- 0: only where it would jump .. 1: takes off as often as it walks about
	--	high = 0.5, secs = 8, jumps = true, size = 1, flap = 1,
	--	at = { 1, 12 },     -- where the wings join its back: forward of its middle, up from its feet
	--	-- its own wings (wings = "own"): one wing's frames side by side, drawn for a pet facing right
	--	image = "wings.png", frames = 6, glide = 3, joint = { 20, 18 }, behind = true,
	-- },

	-- The little pixel marks, redrawn if you like: rows of "#" (filled) and "." (empty).
	-- Any you leave out keep the built-in look. Names: z, heart, bang, spark, anger, what, note, dots.
	marks = {
		-- heart = { ".##.##.", "#######", "#######", ".#####.", "..###..", "...#..." },
	},
}
