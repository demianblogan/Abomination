# Game Design

> **Draft.** What version 0.6 holds, and the story and the episodes of the
> full game. Names, places and details change when the game needs
> it. How things look is in [ART_DIRECTION.md](ART_DIRECTION.md); when they
> are built is in [ROADMAP.md](ROADMAP.md).

## Version 0.6

Abomination grows one level at a time. Version 0.6 is the first complete
level, with the menus around it. The full game below follows it, one episode
a version, with no date (see the sketches at the end of
[ROADMAP.md](ROADMAP.md#later-versions)).

| Part | What |
|------|------|
| Splash screen | The picture of the studio, Alone Bull, for 2 s (any key skips it); a sound later |
| Main menu | A still view up at the church of level 1-1 in the fog, the title ABOMINATION in tarnished bronze over drifting smoke and embers. PLAY (NEW GAME; CONTINUE, LOAD GAME and SELECT LEVEL once there are saves), OPTIONS, ACHIEVEMENTS (later), CREDITS (a letter from the author), QUIT. The options: DISPLAY, GRAPHICS, AUDIO, CONTROLS, GAMEPLAY, LANGUAGE; no difficulty setting, the game grows harder through the campaign |
| Loading screen | A picture of the level between two bars of blackened iron, its number and name, a groove filling with blood; then a key to start |
| Level 1-1 | The finished level (below): the axe and the shotgun, switched by the wheel, <kbd>1</kbd> and <kbd>2</kbd> or a weapon wheel on <kbd>Q</kbd>; two breeds of dogs and villagers (men and women in three kinds of clothes); health, armor and shells; music and the sounds of the place |
| Pause | <kbd>Esc</kbd> stops the game: go on, the options, the main menu, quit |
| The end | The door of the cellar under the church: a screen of the level complete with the credits, then the main menu |

The light of the level is a **foggy morning**, the first of the four levels
of episode 1 (foggy morning, catacombs, a rainy evening, a night storm).

## Story

The story of the full game. Level 1-1 does not tell it; it sets its mood.

### Before the game

The hero was a bad man: a criminal who killed and kidnapped innocent people.
Then he met a woman he liked so much that he tried to look like someone else
for her. They had a child and married, but the marriage was a torment: she
learned about his crimes, they quarreled all the time, and the crying baby
made it worse.

Sick of that life, he left both the crime and his family and went into the
army for a year. The army taught him to use weapons, but it was one more
torment: he was bullied there and had no power at all. Away from home he
understood how much he missed his wife and child, and that in the terrible
life he had built himself, his family was the only way out. He wrote letters
to his wife; she came to see him a few times, and they quarreled even there.

The game begins when he comes home from the army. He reaches the door of his
house, but before he can knock he blacks out, and wakes in another, terrible
world. He stays there for the whole game.

### What it really is

The world is a **purgatory inside his own mind**; he does not understand it
until the end. There he does what he was taught: he kills monsters. The
monsters and the places are allusions to memories of his life.

The four episodes are allusions to real places of his past where he committed
crimes and which are tied to his wife.

### The letters

One letter is hidden in every level, 16 in all. They are written by people who
knew the hero, and tell what they think of him. The letters never say that
they are about him: the player puts the pieces together and understands it
with time. He had a cruel childhood, became a terrible man himself, and that
is why he is in a world of atonement where everything is an allusion to his
life.

**Episode 1: his father.** The four letters are from him, a religious and
violent man, and the level around them answers:

| Level | The letter | Its allusions in the level |
|-------|------------|----------------------------|
| 1-1 | He made his son learn the prayers, shot his dog and left it to rot in the boy's room | The dead, rotting dogs: this is how the hero remembers his own; the church: the faith of his father |

### Two endings

| Ending | When | What happens |
|--------|------|--------------|
| **Bad** | Not every letter was found | After the last monster dies, the hero wakes on the very first level again: his purgatory is an endless hell until he finds every letter. Single levels cannot be replayed to collect missed letters: the whole game is played again from the start |
| **Good** | Every letter was found | The final boss does not attack and walks away. The hero is back at the door of his home; he knocks, his wife opens with the child in her arms, and he says one word: *"Forgive me."* The game ends |

## Episodes

| Episode | Place | Mood |
|---------|-------|------|
| **E1 · City of the Dead** | A gothic town of old times behind a fence, struck by the plague: dirty ruined wooden houses and stone buildings; rot, corpses, blood and puddles in the streets | The color of rot, mold, vomit and plague: the color grading leans to green |
| E2–E4 | Planned: each one an allusion to another place of his past | See the draft palettes in [ART_DIRECTION.md](ART_DIRECTION.md) |

### Level 1-1 · Outskirts of the Church

> The first idea of the level, before the town around the lake was built.
> The final layout (where the player wakes, where the axe and the shotgun
> lie, where the monsters come from and how many, the health and the armor)
> is drawn and described by the author when `feat/level-1-1` starts (0.6),
> and replaces this list.

1. The hero wakes in a back alley between houses, without a weapon.
2. About 20 seconds through a narrow lane, and he sees the first weapon: the
   **axe**, the only melee weapon of the whole game.
3. When he picks it up, the first enemy hears him: a **dog** runs out from
   around the corner.
4. About 10 more seconds, and he jumps down into a long wide street where
   dogs roam everywhere. He fights his way through to the church.
5. Inside he meets the second enemy: **villagers** who look like zombies —
   women, men, even children — with scythes, sickles and clubs.
6. After the main hall is cleared, he sees the door to the cellar. Reaching
   it ends the level.

## How the levels are built

Twenty different levels are months of work for one person, so the game grew
from **one complete level** (a vertical slice): level 1-1 is made as close to its concept art as possible, and every
version made it bigger.

| Version | Level 1-1 |
|---------|-----------|
| 0.4 | The nave of the flooded chapel |
| 0.5 | The player starts outside: a causeway, a courtyard and a graveyard around the chapel, so the sun and the sky are seen outside and the fire inside; the chapel grown into the arena of the level; props (pews, graves, chains, lanterns, torches) |
| 0.5 (later) | The town around the lake: crooked streets, houses, hills and forest close the view from the courtyard; the square before the bridge |
| 0.6 | The final level after the author's drawing: the start, the axe and the shotgun, the pickups, the dogs and the villagers, the level complete screen |

- **Concept art** comes from ChatGPT: the mood of every part of the level
  (the alley, the street, the church outside and inside).
- **The plan of the level** is a top-down scheme in meters, drawn from the
  timings above (seconds of running turned into distances), with the places
  of the enemies, the weapons and the lines of sight. The level is built from
  it in TrenchBroom, or by code where exact measures and many repeating pieces
  matter (`Tools/LevelBuilder`: the shell of the chapel and the courtyard, each
  in its own layer of the map).

### The chapel and its courtyard (0.5)

After the second concept art: the chapel stands on an island of stone in the
water, with wooden houses over the water around it. The player comes in
through an open iron gate in a low parapet with posts, walks a path of wet
flagstones and climbs the steps to the open door. The chapel has a plinth,
buttresses, pointed windows open to the sky with iron grates, and a gabled roof
of shingles on wooden trusses.

The courtyard is built now; what stands in it comes as models later
(`feat/level-expansion`). Their places, in map units (32 = 1 m):

| Thing | Where (x, y) |
|-------|--------------|
| Gallows with a cage | post at (168, −280), cage at (216, −290) |
| Grave cross | (40, −208) |
| Six graves: mounds with stones | x −96 and 0, y −360, −456, −552 (64 × 32 each) |
| Dead bare trees | (−80, −620), (832, −560), (864, −160) |
| Dry bushes | (−130, −280), (120, −620), (640, −640), (880, −320) |
| Barrels | around (580, −150) |
| Crates | (248, −616), (620, −260) |
| A plague cart with bodies under rags | (700, −488) |
| Bodies in sacks by the wall | (752, −376), (760, −328) |
| A well boarded up | (96, −96) |
| Chains between the posts of the parapet | every 4 m along it |
| Puddles on the flagstones | with the water branch |

### The chapel grows into the arena of the level (0.5)

The chapel is the end of level 1-1, so it becomes a large arena, and the way
to it a loop instead of a straight line (`feat/chapel-expansion`; the plan
seen from above lies outside git, in `Build/Plans`). Map units, 32 = 1 m;
x east, y north; the door of the chapel at y 0.

| Part | Where and how large |
|------|---------------------|
| Square and bridge | the player starts on the square of the town south of the lake (y about −2400) and walks a bridge of ten arches, 40 m long (x 264…504, from y −1984), north to the gate, posts and chains on both sides |
| Island | x −320…1440, y −704…1888 (55 × 81 m); the courtyard south of the chapel as now; a low parapet with posts around it all |
| Nave | inside x 0…768, y 0…1280 (24 × 40 m), walls 32 thick and 10 m high; windows and buttresses along both long walls |
| Apse | north of the nave, x 192…576, 8 m deep, with its own windows; the altar on a platform of three steps |
| Pillars | four pairs at x 176…240 and 528…592, y 288, 544, 800, 1056: cover, and aisles behind them |
| Balcony and choir loft | a balcony along the whole west wall (x 0…160) and a choir loft over the door (y 0…160), the second tier of the arena; one stair, along the east wall up to the loft (a second one across the nave, before the altar, looked out of place and was removed) |
| Doors | the main door in the south wall (as now) and a side door in the east wall at y 880…960, to the graveyard |
| Crypt passage | from the east wall, as now, behind a closed grate (the crypt comes later) |
| Bell tower | against the south-west corner, 6 × 6 m, about 25 m high; seen from outside only for now |
| Graveyard | east of the chapel (x 832…1440) and behind the apse (y 1600…1888): rows of graves, crosses, dead trees; a low iron fence with a gate from the courtyard |
| Mausoleum | in the north-east corner of the graveyard, its grate closed (a way into the crypt later) |
| West path | a narrow strip of mud between the west wall and the parapet, past the bell tower, around the apse into the graveyard |

The ways of the player: through the courtyard to the main door; through the
graveyard gate to the side door; or along the west wall around the apse and
back through the graveyard. The props stand on these ways as cover:

- **Of brushes** wherever they can be: pews in rows (some overturned), the
  altar, graves and headstones, coffins, crates, broken fences. Brushes cast
  baked shadows; models are lit by the probes, and the dogs and the bodies
  throw shadows of the sun as they move.
- **Models** only where brushes cannot do it (dead trees, a plague cart,
  barrels, the cage of the gallows), each shown and approved first.
- **Enemies:** one dog inside the chapel for now; the enemies of the level
  (dogs and villagers) are placed when the level is final.
- **Water** stays a bed of mud until the water branch.

### The town around the lake (0.5)

The chapel stands in a large old town, like a city of a role-playing game,
only less detailed (`feat/level-expansion`; the plan seen from above lies
outside git, in `Build/Plans/LevelExpansion.html`). The goal of this step is
the view from the courtyard: houses, hills and forest all around, never the
end of the world. The level south of the square comes in 0.6.

| Part | How |
|------|-----|
| Lake | about 210 × 165 m around the island; a bed of mud until the water branch |
| Rivers | about 22 m wide: one comes into the lake from the east, one leaves it to the west; both turn north behind a row of tall houses, so their ends are never seen |
| Bridge and square | the bridge of the chapel lengthened to the south shore (about 40 m); there a square of irregular shape, about as large as the church, for the main fight of 0.6, flat ground for now |
| Streets | old paths, not planned: crooked, meeting at odd angles, wider and narrower along the way; streets 4–5 m (one cart passes, two do not), lanes 2.5–3 m |
| Houses | each faces its street and follows its bend at its own angle, some at the street, some a step back; passages between them, sheds and extensions behind them as they came |
| Where the player walks | the south shore with the square, the west shore, the wharf at the mouth of the east river; the north shore and everything beyond the rivers is only seen |
| Edges | streets to the south and the bridges over the rivers closed by barricades of carts, barrels and planks (in 0.6) |
| Hills | 8–14 m behind the town on three sides and a rise south of the square: houses up their slopes, forest on the ridges |

**Buildings.** Nine house designs, three for each number of floors, built by
code from brushes (`Tools/LevelBuilder`), so they get baked shadows and
collision at once; mirrored, resized and given other roofs and plaster
colors, so no row repeats:

| | One floor | Two floors | Three floors |
|-|-----------|------------|--------------|
| Wood | log house, thatched or planked roof, shutters | a shop below: a counter, shutters that fold down | the inn: stone and wood, a sign, a yard with a stable |
| Stone | a small house, slate roof, chimney, porch | a wooden balcony and an outside stair | a merchant's house, an arched gate to the yard, dormers |
| Mixed | wattle and daub, plaster fallen off, an awning over the door | half-timber over a stone floor, the upper floor over the street | narrow half-timber, every floor over the one below, a steep gable |

Besides them: stables and sheds in the yards, a smithy on the square (open on
one side, a forge), warehouses on the wharf with a crane over the water, a
water mill on the west river, boat houses on piles, stone bridges over the
rivers. The houses seen from afar are the same designs, simpler. Their own
textures (wood, plaster, slate, thatch, shutters, doors) come as sheets from
ChatGPT, each shown and approved first.

**Props** are the largest part of the work: carts, barrels, crates, sacks,
woodpiles, troughs, wells, lanterns on posts, signs, washing lines between
the houses, benches at the walls, rubbish, puddles in the ruts; stalls round
the edges of the square; boats, piers, nets, reeds and stones on the shore.
Of brushes wherever they can be, models (trees, hay, nets) after a preview.

### Light sources

There were no electric lights then, so every light of the world is fire or
the sky:

| Source | Where | Light |
|--------|-------|-------|
| Wall torch | streets, corridors, the chapel | warm, flickers strongly |
| Brazier | squares, the entrance of the church | bright, low, with sparks |
| Campfire | streets, courtyards | a large radius, smoke |
| Candles | the altar, niches, crypts | weak and calm |
| Chandelier with candles | the hall of the church | from above |
| Oil lantern | walls and posts in the streets | even, yellow |
| Fireplace, hearth | inside houses | through the opening |
| Burning wreckage | ruined houses | red, smoldering |

Fire is drawn as an animated sprite (frames of a flame in one texture) with
sparks and smoke as particles, and lights the world with a light that
flickers in time with it. The **flashlight** is a game convention, like the
shotgun: a light held a little away from the eyes that follows the view with
a delay, so its shadows are seen and move. It is found on the second level,
in the catacombs; on the first one the player holds it from the start for
now.

## Open questions

- The bad ending is harsh: a letter missed in episode 2 is found out only
  hours later. The number of letters found could be shown at the end of every
  level, like the secrets of Quake.
- Who writes the letters of episodes 2 to 4, and whether his wife writes any
  of them.
- Enemy children may affect the age rating and the rules of some stores.
- The enemies of the later levels: a half-zombie skeleton and a bloated flesh
  monster with a chain are in concept.
