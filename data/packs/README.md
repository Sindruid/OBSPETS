# OBSPETS character packs

(Get OBSPETS at [sindruid.com/streamtools/obspets](https://sindruid.com/streamtools/obspets).)

Each character is a **pack**: a folder with a `pack.lua`, a sprite sheet and optional sounds. Pick one under **Character** in the pet's properties.

## Where packs go

| Folder | What is there |
|---|---|
| `%APPDATA%\obs-studio\plugin_config\obspet\packs\` | **Your own characters.** The pet's properties have a button that opens this folder. |
| `%ProgramData%\obs-studio\plugins\obspet\data\packs\` | The characters that come with OBSPETS. A new version replaces them, so don't edit them here. |

Every folder with a `pack.lua` in either place shows up, except names starting with `_` or `.` (so `_template` doesn't). A pack of yours with a bundled pack's folder name wins.

| Bundled pack | What it is |
|---|---|
| `cat-ginger/`, `cat-black/`, `cat-siamese/`, `cat-sphynx/`, `cat-fluffy/`, `cat-tabby/` | Six cats (Ginger, Midnight, Mochi, Pixel, Snow and Tabby) from [LuizMelo's Pet Cats Pack](https://luizmelo.itch.io/pet-cat-pack), CC0, with the cat sounds. Ginger is the default character. |
| `dog-retriever/`, `dog-akita/`, `dog-great-dane/`, `dog-schnauzer/`, `dog-saint-bernard/`, `dog-husky/` | Six dogs (Goldie, Kuma, Duke, Pepper, Bernie and Nova) from [LuizMelo's Pet Dogs Pack](https://luizmelo.itch.io/pet-dogs-pack), CC0, with the dog sounds. |
| `dragon-husky/` | Frost: Nova recolored midnight blue with amber eyes, and icy dragon wings that come out only while it flies (see [Flying](#flying)). |
| `_template/` | A commented `pack.lua` to copy. |

A bundled character made from someone else's art has a `LICENSE.txt` naming the artist and the licence.

## Making a character in the editor

In the pet's properties, click **Edit characters** (or **OBSPETS Settings → Characters**). The editor opens in your browser. Every change saves by itself, and the pet in OBS reloads it straight away.

- **+ New** starts a character. Changing a built-in one saves your own copy, and the built-in one stays as it was.
- **A sprite sheet with every animation:** drop it on the page, or click **Add a sprite sheet…**. Each animation is a card; click a card, then its first and last frame on the sheet (or drag across them). Each row of drawings starts as a card with a guessed name. Sheets from known asset packs (like Elthen's 2D Pixel Art Cat) are set up completely: only the layout is built in, never the art. The sheet stays with the character, but **Export** leaves it out.
- **One animation at a time:** drop a PNG strip, an animated GIF or several frame files on a slot. A file named after a slot (`fox_walk.gif`, `Run.png`) finds its slot from anywhere on the page. Frames are trimmed to the drawing, stood on the floor, centered, and shrunk back from 2× or 3×, so art from different places lines up. **Position** nudges an animation, **Mirror it** turns one drawn the other way, and right-click drops a frame. An empty slot borrows another animation.
- **Sounds:** drop any sound the browser plays on a role, or click **+ Add**. It's trimmed, set to a stream-friendly loudness and saved as a 48 kHz `.wav`. **Built-in sounds** picks the set for roles with none of their own: **Soft**, **Cat**, **Dog** or **None**. A role can also be **Silent**, or share another role's sounds.
- **Hat:** the built-in **Christmas** hat, or your own (a PNG, GIF or WebP drawn for a pet facing right). It finds the head in every frame and keeps the hat clear of the eyes. Where **the hat** sits on a head is set once for every character (`plugin_config\obspet\hats\<hat>.json`). **The character**'s size, tilt and moves (overall, or under **Each animation**) apply to every hat it wears. Drag the hat on the preview (Shift: in every animation), nudge it with the arrow keys, or use **Size** (100% is a brim a little wider than the head). **Auto** goes back to the fit.
- **Movement:** how it walks, jumps and flies, with the preview playing what you change (**Walk**, **Run**, **Jump**, **Fly**). Walking and running speed and how often it runs; how high it jumps, and how often it hops and climbs onto things; and **It can fly**. Flying has the wings (**Dragon**, **Bat**, **Feathered**, **Fairy**, **Your own** or **No wings**), their colors, size and flap speed, **Both sides** (a wing out to the left and the right, for a character facing you), where they attach (drag them on the preview, or the arrow keys), its body while flying, and how often, how high and how long it flies.
- **Your own wings:** drop one wing's frames on **Your own** (a PNG strip, a GIF or several frames), drawn for a pet facing right, from the first frame of a flap to the last. Or start from a built-in style with **Copy its frames**, then change them in any art program with **Show file**: coming back to the page takes the change. Click the spot of the drawing that joins its back, and pick the frame it holds while gliding, if any. A darker copy goes behind its body as its other wing.
- **Details:** the name, what it is and its personality (for chat reactions), which way the drawings face, and the body measurements.
- **Try it in OBS** plays a reaction on the pets that show this character. **Show on my Pet** switches every pet to it. **⋯ → Export** saves it as a `.zip` to share, and **Import** adds one.

A character's `.history/` keeps its last 10 editing sessions (a session ends after 10 minutes without a change). A deleted character stays in `.trash/` in your packs folder for 30 days.

A character made in the editor also has the editor's own files:

| File | What |
|---|---|
| `pack.json` | What the editor knows: frames, speed, nudges, sounds, details. |
| `anims/<slot>.png` | One strip per animation, and per jump pose with its own drawing. |
| `sounds/<role>/*.wav` | The sounds. |
| `hat.png` | The hat as worn. `pack.json`'s `hat` says which one, its size and every move. |
| `wings.png` | Its own wings, if it has any: one wing's frames side by side. |
| `source/sheet.png` | The sprite sheet the animations were picked from, if any. Not exported. |
| `sheet.png`, `pack.lua` | Written on every save. Don't edit them by hand. |

To work on the editor without OBS, run `node tools/editor-dev.mjs` in the plugin's folder.

## Making a character by hand

1. Copy `_template/` into your own packs folder and rename it, for example to `fox/`. Put your sprite sheet in it.
2. Fill in `pack.lua`. It needs at least `sheet` and an `idle` animation.
3. Pick **fox** under **Character**. The lines under the list (and OBS's log, **Help → Log Files**) show what loaded, which animations borrow another, and any problems.
4. After each edit to the pack or the sheet, click **Reload character**. OBS doesn't need a restart.

`pack.lua` holds data only. It runs in a sandbox with no files, OS functions, `require`, `load` or Lua pattern matching (`string.find`, `match`, `gmatch`, `gsub`). It's stopped past a time limit or 32 MB, and every number is kept within sensible limits, so a pack from someone else can't do harm. Paths are relative to the pack's folder; absolute paths work too.

### The sprite sheet

- One PNG with every frame in a grid of equal cells: `cell = { w, h }`, or `cell = 32` for a square cell.
- Draw the character **facing one way** (`faces = "right"` or `"left"`). The pet mirrors it to turn around.
- Put the **feet on the bottom edge** of the cell, or give the empty space under them as `feet = <pixels>`.
- Keep the body centered across the cell, so turning around doesn't make it jump sideways.
- **Size** in the pet's settings is screen pixels per sprite pixel, so the sprites stay crisp. Movement is tuned for a 32 px tall character and scales with the cell height.
- Change the pet's colors without redrawing it (the editor's **Colors → The pet**; marks keep their `colors`), applied in this order:
  - `recolor = { ["#ffffff"] = "#e8b25e", ... }` swaps exact colors.
  - `hue = <degrees>` (-180 to 180) turns them around the color wheel, like CSS `hue-rotate()`.
  - `saturation = <n>` (0 grey, 1 as drawn, 2 twice as vivid) and `contrast = <n>` (1 as drawn).
  - `lightness = <n>` (-1 black, 0 as drawn, 1 white).
  - `tint = "#rrggbb", tint_amount = <0..1>` multiplies a color in. Use it to color a white or grey pet: white becomes the tint, and the shading stays.

### Animations

| Name | Used for | Missing? |
|---|---|---|
| `idle` | Standing about. **Required.** | |
| `look` | Watching chat, alerts, listening | Borrows `idle`. Curious and Unimpressed are off |
| `walk` | Wandering, going to the chat | Borrows `idle` |
| `run` | Zoomies, raids, dashing to the chat | Borrows `walk`. Zoomies is off |
| `sleep` | Naps, with z's | Borrows `idle`. Naps is off |
| `paw` | A swat. `whoosh` = the frame the swipe sound plays on, `hit` = the frame sparks fly | Borrows `idle`. Plays, Swats at chat and Rips a message out are off |
| `clean` | Content: grooming or panting, after alerts and when petted | Borrows `idle` |
| `clean2` | A second content loop: idling, soaking up hearts | Borrows `clean` |
| `stretch` | Before a nap, turning its back on chat | Borrows `clean` |
| `call` | A bark or meow, only when its voice sound plays | Skipped |
| `beg` | Begging chat for attention | Begs is off |
| `scared` | Startled, scared off | Startled and Scared are off |
| `angry` | Cross at chat | Angry is off |

A reaction whose animation is missing stays off, because a borrowed one would look wrong, and the pet's settings say what it needs. To use another animation you have, name it: `angry = "scared"` (the editor calls this a stand-in).

Each animation is one of:

- `{ row = 4, frames = 8, fps = 10 }`: frames left to right along a row, counted from 0. `col = n` starts further along the row.
- `{ 4, 8, 10 }`: the same, shorter.
- `{ cells = { {0, 4}, {1, 4}, {3, 2} }, fps = 10 }`: any cells, as `{column, row}`.

**Poses** show during jumps, and one is the spin reward's 3D model. Each is one frame, `{ row = .., col = .. }`, or a short animation written as above (`{ row = 9, col = 0, frames = 3, fps = 10 }`, or `cells`), which plays once and holds its last frame (`loop = true` plays it round and round). In a jump, crouch and land hold long enough to play through (up to 0.5 s and 0.6 s).

| Pose | When it shows |
|---|---|
| `crouch` | Before a jump, and the wiggle before a pounce |
| `rise` | Going up |
| `fall` | Coming down |
| `land` | Touching down |
| `spin` | Not a jump: the frame the spin reward turns into 3D (its first frame, if it has several). The pet spins around its middle, so a side-on frame works best |
| `fly` | Not a jump either: held while it flies, wings out (see [Flying](#flying)). Legs stretched out front and back reads well |

A pose you leave out falls back: land → crouch, fall → rise → crouch, crouch and spin → the first idle frame. Without `fly`, a flying pet shows `rise` going up and `fall` coming down.

### Body

The `body` measurements are in sprite pixels, from the middle of the cell's bottom edge. They place the hearts and marks over the head, the sparks at the paw, the z's, the label and the shadow, and set how close the character walks to things:

| Field | Meaning |
|---|---|
| `half` | Half the body's width |
| `top` | The top of the head |
| `top_asleep` | The top of the head while sleeping |
| `head` | How far the head is in front of the body's middle |
| `paw` | Where a swat lands: `{ forward, up }` |
| `shadow` | Half the shadow's width |

Without `body`, the defaults fit a character about 18 px wide and 15 px tall in a 32 px cell, scaled to your cell height. `speed = { walk = 24, run = 70 }` sets the walking and running speed in sprite pixels a second; those are the 32 px defaults, and they scale with the height too.

`move` sets how it gets about, each 1 as most pets: `move = { jump = 1.4, hops = 2, climbs = 0.5, runs = 1 }`. `jump` is how high it jumps (0.3 to 2.5); `hops` (a little jump on the spot), `climbs` (up onto the chat and ledges) and `runs` (rather than walking) are how often, from 0 (never) to 3.

### Who it is (chat moods)

Signed in, the pet can react to your chat: it sends recent chat to sindruid.com, and an AI picks one of the pet's reactions. These optional fields tell the AI who your character is:

| Field | Meaning |
|---|---|
| `describe` | What the pet is, up to 160 characters, for example `"a small white cat"` |
| `pronouns` | `"he"`, `"she"`, `"they"` or `"it"`. The default is `"they"`. |
| `personality` | How it behaves and what it reacts to, up to 500 characters, for example `"proud, a little dramatic, always up for a nap, scared of dogs"` |

Left out, the pet is "a small pet" that is affectionate but proud. The AI only ever picks one of the pet's reactions, so nothing written here ends up on screen.

### Sounds

Sounds are given by **role**, so the same behavior works for a cat, a dog or a slime. A role is one file, a list of files (picked at random, never the same one twice in a row), the name of another role (to share its files), or `false` (silent).

**Built-in sounds.** A role you leave out plays OBSPETS's own sound for it, so a character with no sounds still has some. `sound_set` picks the set:

| `sound_set` | What it is |
|---|---|
| `"default"` (or left out) | Soft, wordless "mm" calls and light, clean foley, made to suit any pet |
| `"cat"` | Meows, a trilled chirp, a purr and a hiss, with the default body sounds |
| `"dog"` | Woofs, a yip, whines, a content grunt and a small growl, with the default body sounds |
| `"none"` | No built-in sounds: a role you leave out is silent |

A role whose files are all missing plays the built-in sound too, and the pet's properties list the missing files. The sets live in the plugin's `data/sounds/<set>/<role>/`; a set without a role uses the default set's.

Files are looked for in `sound_dir`, relative to the pack's folder, or in the pack's folder if it isn't set.

| Role | Kind | When it plays |
|---|---|---|
| `pet` | voice | A channel-point pet, and love from chat. It also plays while the pet is asleep. |
| `notice` | voice | A follow, bits, the start of a raid, zoomies, a greeting |
| `cheer` | voice | A sub, a gift, the raid's welcome hop, after a pounce |
| `question` | voice | Curious, a hello, startled |
| `plead` | voice | Begging for attention |
| `angry` | voice | Angry or scared |
| `swipe` | foley | Each swat |
| `land` | foley | Landing a jump |
| `pounce` | foley | A heavier landing |
| `fling` | foley | A yanked chat message flying off |
| `pop` | foley | ... and bursting. Also a hat going on, coming off or being swapped |
| `party` | foley | A raid's confetti: a popper going off |
| `bounce` | foley | A viewer's ball (the ball reward) bouncing, and being batted |
| `scan` | foley | The spin reward: a scan line turns the pet into a 3D model of itself (0.7 s) |
| `flap` | foley | Taking off, for a pet that flies: one beat of its wings |
| `spin` | foley | The spin reward's chant while the 3D pet spins. One file is one 10.24 s cycle, played again for each cycle. The spin follows the default "OIIA" chant's rhythm whatever the file is: four bursts, fast on each "i", lazy on "o" and "a", freezing as its flat self after the first and second |

- **Format:** `.wav` only, ideally stereo 48 kHz. 16-bit, 24-bit and 32-bit float all work, at any sample rate. The pet's properties list any other file as a problem.
- **Loudness:** about −38 LUFS for voice and −41 LUFS for foley sits nicely under a stream. The OBSPETS source's fader in OBS's Audio Mixer sets the overall volume. By default you and your stream both hear every sound, and the settings page can change that per reaction.
- **Voice and foley** can overlap: a swat doesn't cut a meow short.

### Flying

A character flies with `fly` in its `pack.lua` (the editor's **Movement** writes it). Each pet showing it can still fly more or less, or not at all, in OBSPETS Settings → Sources → **Movement**, and any pet can be set to fly there with its character's wings. The wings themselves are the character's:

```lua
fly = {
	wings = "dragon",     -- dragon, bat, feather, fairy, own (its own drawing: below), or none (it floats)
	color = "#7db4de",    -- the membrane or feathers (left out: the wings' own color)
	edge = "#1f2633",     -- the bones or feather lines (left out: a darker shade of color)
	size = 1,             -- the wings' span, times what suits its body (0.4 to 2.5)
	often = 0.4,          -- 0: only flies where it would jump .. 1: takes off about as often as it walks about
	high = 0.6,           -- 0: just off the floor .. 1: up to the top of its box
	secs = 9,             -- about how long a flight lasts
	jumps = true,         -- it flies wherever it would jump: hops, onto the chat or a ledge, on and off screen
	flap = 1,             -- how fast it beats its wings, times the wings' own speed
	at = { 1, 18 },       -- where the wings join its back, in sprite pixels forward of its middle and up from its feet
	pair = false,         -- true: one wing out to the left and one to the right, both behind it (a character drawn facing you)
},
```

`fly = true` is all the defaults, and `on = false` keeps the rest for later. Every field can be left out. Without `at`, the wings join its back over its shoulders, worked out from `body`.

Its own wings: `wings = "own"`, and a picture of one wing's frames side by side, drawn for a pet facing right:

```lua
fly = {
	wings = "own",
	image = "wings.png",  -- the frames side by side, all the same size (up to 24): one flap, start to end
	frames = 9,
	glide = 9,            -- the frame it holds its wings out in, gliding (from 1; left out: it never glides)
	joint = { 25, 25 },   -- the pixel of a frame that sits on its back (left out: its bottom right corner)
	behind = true,        -- a darker copy behind its body, as its other wing
	at = { 1, 18 },       -- where that joint goes on the pet, as above
},
```

Own wings are shown at the pet's own pixel size (`size` and the colors are for the built-in styles), unfold from the glide frame (or the first) as it takes off, and beat once through the frames per flap: about twice a second, times `flap`.

- **The wings** are drawn by OBSPETS in the pet's own pixels, so they match any character at any size: one wing over the pet and the other, a little darker, behind it. With `pair = true` (the editor's **Both sides**) there's one out to each side instead, the second mirrored about its middle, both behind its body: for a character drawn facing you. Own wings in a pair skip `behind`. They unfold as it takes off and fold away once it lands. A dragon or a bird glides now and then; a bat and a fairy keep flapping (own wings glide if they have a glide frame).
- **A flight:** it crouches and springs up, flies from spot to spot over its box, hovers a moment, then after about `secs` lands on the floor, the chat or a source it may sit on. An alert, a chat reaction, a ball or a spin brings it straight down first.
- **Its pose:** the `fly` pose, or `rise` and `fall`. Its `flap` sound plays as it takes off.

### Colors and marks

- **Colors:** `colors` sets the color of everything the pet draws around itself, as `"#rrggbb"`: `heart` and its `glint`, the alert "!" (`bang`), the `anger` mark, "?" (`mark`), "..." (`dots`, the same as `mark` unless set), music notes (`note`, `note2`), `spark` and `z`.
- **Marks:** `marks` redraws any of the little pixel marks as rows of `#` (filled) and `.` (empty). The marks are `z`, `heart`, `bang`, `spark`, `anger`, `what`, `note` and `dots`.

### Hat

A picture drawn on the pet's head, with the frame's flip, squash and bob. The editor writes it; by hand:

```lua
hat = {
	image = "hat.png",
	size = 0.07,          -- one hat pixel, in pet pixels: 1 or more is pixel art (whole steps), less is scaled smoothly
	anchor = { 71.5, 115 },   -- the point of the picture that sits on the head (the middle of the brim's bottom)
	at = {                -- { column, row, x, y, tilt }: where the anchor goes in that cell of the sheet, in its pixels
		{ 0, 0, 17.5, 23, 0 }, { 1, 0, 17.5, 23, 0 },   -- tilt: degrees, clockwise
	},
},
```

- Draw the hat for a pet facing the way the sheet does. It's mirrored with the pet.
- A cell missing from `at` shows no hat. Stand-ins and jump poses wear it the same way as the cells they show.
- Hearts, marks, z's and a raid's label go over the hat.
- Each pet can take it off: **Hat** on its card on the settings page (settings key `hat`, `hat2`, …).

## Sharing a pack

Zip its folder. Only share art and sounds whose license allows it: many asset-store licenses let you use the art on your own stream, but not pass the files on.
