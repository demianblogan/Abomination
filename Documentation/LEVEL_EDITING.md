# Level Editing

Levels of Abomination are built in **[TrenchBroom](https://trenchbroom.github.io/)**,
the level editor for Quake-like games, and saved as `.map` files in
`Assets/Maps/`. The game reads these files directly.

## Setting up TrenchBroom (once per machine)

TrenchBroom supports many games; it has to be told about ours: where our
textures are and which entities (player start, later enemies, pickups, doors)
can be placed. This is described by two files kept in the repository:

| File | Content |
|------|---------|
| `Tools/TrenchBroom/Abomination/GameConfig.cfg` | Name, map format (Valve 220), where textures are |
| `Tools/TrenchBroom/Abomination/Abomination.fgd` | Entity definitions: what can be placed, size and color in the editor |

1. **Download** the latest TrenchBroom for Windows from its
   [releases](https://github.com/TrenchBroom/TrenchBroom/releases) and unpack
   it to a permanent folder (it needs no installation).
2. **Connect the game configuration.** TrenchBroom looks for custom games in
   `%APPDATA%\TrenchBroom\games`. Instead of copying our folder there, create a
   link to it, so changes in the repository are seen by TrenchBroom at once.
   In a command prompt (`cmd`) from the root of the repository:
   ```
   mkdir "%APPDATA%\TrenchBroom\games"
   mklink /J "%APPDATA%\TrenchBroom\games\Abomination" "%CD%\Tools\TrenchBroom\Abomination"
   ```
   (`mklink /J` creates a directory junction: a folder that shows the contents
   of another folder. It needs no administrator rights.)
3. **Set the game path.** Start TrenchBroom, open *Preferences → Games*,
   select *Abomination* and set *Game Path* to the root of the repository
   (the folder with `Assets/`).

## Units and axes

- **32 units = 1 meter.** The Quake player is 56 units tall (about 1.75 m);
  the grid sizes of TrenchBroom (8, 16, 32, 64) are based on this scale.
- **Z is up** in TrenchBroom. The game converts to its own axes (Y up) when it
  loads a map.

## Building the test map

`Assets/Maps/Test.map` is the first map, used to develop map loading:

1. *File → New Map*, choose *Abomination*, map format *Valve*.
2. In the material browser (the *Face* tab of the right panel) select a
   texture, for example `Wall_MossyBrick` in the *Episode1* collection: new
   brushes get the selected material. Every folder in `Assets/Textures` is a
   collection; a map stores the texture of a face by its path in
   `Assets/Textures` without the extension (`Episode1/Wall_MossyBrick`).
3. **Room.** In the 3D view, left-drag on the grid to draw a box of about
   512 × 512 units, then raise it to 256 units (hold `Alt` while dragging to
   change the height). With the box selected, use *Edit → CSG → Hollow*: the
   box becomes six brushes, walls, floor and ceiling, with the empty room
   inside.
4. **Pillar.** Inside the room draw a box of 64 × 64 units from the floor to
   the ceiling.
5. **Stairs.** In the tool options of the shape tool choose *Stairs* and draw
   a staircase of 4–6 steps against a wall.
   Then cover it with a ramp of clip: a brush with the texture
   `Common/Clip` (purple, *CLIP*) from the bottom of the first step to the
   top of the last (draw a box over the stairs, then move its top edge with
   the vertex tool). Clip is never drawn in the game; characters walk on it,
   so they go up and down the stairs smoothly instead of jumping from step to
   step, while shots and sight go through it. Clip also makes invisible
   walls.
6. **Player start.** In the entity browser (right panel) drag
   `info_player_start` onto the floor.
7. **Model.** Drag `misc_model` into the room: it shows the model of its
   `model` property (a `.glb` file in `Assets`, the shotgun by default).
8. Save as `Assets/Maps/Test.map`.

## Seeing the map in the game

The game loads `Assets/Maps/Chapel.map` at startup (Test.map, the first test
room, stays for experiments: open it from *Levels > Test rooms* in the debug
overlay). A new level is listed in an episode file of `Assets/Episodes`
(`levels = Maps/Chapel.map, Maps/Next.map`). Save the map in
TrenchBroom and reload the level (a Debug build reads `Assets` of the
repository; a Release build reads the copy made next to the executable on
every build), or start the game. The player appears at `info_player_start`, looking in the
direction of its angle. A player start placed on the floor puts the player on
the floor; one placed higher lets the player fall at the start (like in
Quake). F2 switches to the free-fly camera to look at the map from anywhere.

- Faces are drawn with their materials, lit by the lights of the map and a
  made-up sun (set *Sun intensity* to 0 in the Lighting window to see only the lights).
  A texture that is missing shows as a magenta and black
  checkerboard, with a warning in the log.
- **Material maps** lie next to a texture with suffixes
  (`Wall_MossyBrick_Normal.png`, `_MetalRough`, `_Emissive`, `_Height`) and
  are found by the game; the material browser hides them. A texture with a
  `_Height` map gets parallax: good on flat walls and floors, but on narrow
  faces (the octagonal pillars) it looks like a picture behind glass. Use
  the copies without it there: `Pillar_MossyBlocks` and
  `Pillar_WetFlagstone`.
- *Graphics > Debug views* in the debug overlay (<kbd>F1</kbd>) switches to
  *Wireframe* to show how faces are split into triangles, and shows how many
  brushes, faces and triangles the level has.
- **Without restarting the game:** save the map and press *Reload* in the
  Debug views window, or *Levels > Restart level* to put the player back at
  the start too (a Debug build reads the map straight from `Assets/`; for a
  Release build, build the `CopyAssets` target first, it works while the game
  runs).
- **Sizes:** the player is 56 units tall (eyes at about 46). A usual crate is
  32 units (1 m) with the crate texture at scale 0.5; a 64-unit crate is a
  large container, taller than the player.
- A map that cannot be read stops the game with an error dialog giving the
  line of the problem. A brush face that does not make sense (three points on
  one line) is skipped.
- Avoid faces of different objects lying in one plane (a box standing flush
  with the top of a step shows flickering stripes there, *z-fighting*).

## Lights and light sources

Light comes from these entities of the entity browser. There were no electric
lights in the world of the game: fire and the sky (see `DESIGN.md`).

| Entity | What it is | Properties |
|--------|------------|------------|
| `torch` | A wall torch: the model, its fire and its light in one entity | `angle` away from the wall, Out, `intensity`, `range`, `_color` |
| `brazier` | An iron bowl of coals on three legs | the same |
| `candles` | Four candles in a puddle of wax | the same |
| `lantern` | An oil lantern with horn panes | the same |
| `point_light` | A bare light shining everywhere, without a model | `intensity`, `range` (units), `_color` |
| `spot_light` | A bare light shining in a cone | the same, and `angles`, `cone`, `inner_cone` |

- **Place a light source by its box:** the box in the editor is the box of
  its model, so a torch whose box touches the wall hangs on the wall, and a
  brazier whose box stands on the floor stands on it. Turn it with `angle`:
  the front of the model (the flame of a torch) faces that way.
- **Out** (in *Spawnflags*: select the entity, check *Show default
  properties* under the property table, click `spawnflags`) puts the fire
  out: the burnt-out model, no flames, no light.
- **Intensity** is the light at 1 m: 3 lights a white surface fully. Each
  light source has its own default (a torch 8, a brazier 15, candles 3, a
  lantern 5); light weakens with the square of the distance and ends at
  `range`.
- **A spot** shows as a cone in the editor: turn it with the rotate tool,
  which writes its `angles`. Its default intensity is 30, since it lights a
  patch far from itself.
- Torches, braziers and lanterns are solid for the player and the dogs (shots
  pass through them); candles are lower than a step.
- **Lights have no shadows yet** (feat/shadows): a light behind a wall
  lights the room on the other side too. *Lights* in the Debug views window
  shows every light with its range (or cone), to check how far they reach.
- Every light costs: each pixel goes through all lights that reach it. A dozen
  in a room is fine.

## Sky, sun and fog

- **Sky brushes:** give the faces where the sky is seen the texture
  `Common/Sky` (blue stripes, *SKY*). The game draws the sky there instead
  of the face: however near the brush is, it looks infinitely far away.
  Sky brushes are solid: put a lid of sky over a courtyard high enough not
  to be jumped at, and sky walls around it above its walls, so the horizon
  is seen. A level must be closed all around (by walls or by sky).
- **Properties of the world** (select a brush of the world, the entity
  `worldspawn`):

  | Property | Default | What it does |
  |----------|---------|--------------|
  | `sun_angles` | `50 30 0` | Where the sunlight shines, like the `angles` of a spot (pitch 90 straight down) |
  | `sun_color` | `255 228 190` | The color of the sun |
  | `sun_intensity` | `3` | Its light on a surface facing it |
  | `fog_color` | `107 115 92` | The color of the fog and of the haze of the horizon |
  | `fog_distance` | `1280` | How far (units) half of a surface is still seen at the ground; 0 is no fog |
  | `fog_height` | `256` | How much higher (units) the fog is half as dense |
  | `fog_base` | `0` | The height (units) of the ground where it is densest |

- The sun lights the level through its lightmap (*Sun preview* in the
  Debug views window shows its light without shadows, through roofs too).

## Baking the light

A map is lit by its lightmap: the light of the sun, the sky, the lights and
the fires, with shadows and light reflected by the walls, computed once and
saved next to the map (`Maps/Chapel.lightmap`, not in git).

- **Bake lightmap** in the Lighting window bakes it; the game pauses and
  shows only the progress (so the baker gets the whole computer), then goes
  on with the level baked. The chapel: about 17 minutes, a draft about 40 s.
  Tick **Draft** for a rough bake while moving lights and walls, and bake
  without it before judging the light. `Abomination.exe --bake` bakes the
  start map and closes the game, for a long bake nobody has to wait for.
- A changed map (or sun) needs a new bake: an old lightmap is not used, and
  until the bake the level is lit without baked shadows.
- Lights and light sources are baked as static: their light is in the
  lightmap. The fires still flicker on the walls: their light is baked apart
  and moved with their flicker in the game.
- *View* in the Debug views window: **Lightmap luxels** shows how finely the
  faces are lit, **Fire layers** which fires flicker on every face, **Light
  only** the light alone on white surfaces.

## Layers built by code

`Chapel.map` has layers made by `Tools/LevelBuilder` (`powershell
-ExecutionPolicy Bypass -File Tools/LevelBuilder/Build.ps1`), among them:
**Chapel shell** (the walls, windows, buttresses and roof of the chapel),
**Courtyard** (the island, steps, parapet, gate, the player start and the
light sources outside), **Terrain** (the ground of the town around the
lake, the bed of the lake and the rivers, the box of the sky), **Shores**
(the piers), **Square** (the square of the battle south of the bridge),
**Streets** and **Backdrop streets** (the streets where the player goes,
luxel scale 2, and those beyond, scale 8), **Puddles** (rain water in the
ruts of the streets and on the square), **Water** (`func_water`: the lake
and the rivers) and **Reflection probes** (`env_reflection`).

- **Water** is a brush entity `func_water`: the top faces of its brushes
  (not `Common/NoDraw`) are the surface. It is not solid and not in the
  lightmap; the game draws it with ripples, the bed seen through it and the
  town mirrored in it, and finds its shores by itself.
- **A reflection probe** (`env_reflection`) goes in the middle of a room or
  a street at eye height, with `box` the room (`x0 y0 z0 x1 y1 z1`, map
  units): metal and puddles inside the box reflect it. One without a box
  serves everything no box holds (the open air). Rebuilt when the level
  loads and after a bake.

The houses of the town are nine templates in `Tools/LevelBuilder/Houses.cs`
(A1..A3 of one storey, B1..B3 of two, C1..C3 of three), built in their own
frame and turned to any angle along a street (`LevelBuilder.Rotated`, which
turns the textures with the brushes); the other buildings (a shed, a stable,
a smithy, a warehouse, a water mill, a boathouse, a stone bridge) are
templates of the same kind in `Outbuildings.cs`. To look at them without the
game: `powershell -ExecutionPolicy Bypass -File Tools/LevelBuilder/Preview.ps1`
(`-Set outbuildings` for the others) writes `Build/HousePreview/Houses.html`
(or `Outbuildings.html`), a 3D page of them (plain WebGL, works offline).

`Tools/LevelBuilder/Town.cs` lays the town out by code: the bridges, the mill
and the boathouses in places of their own, then house after house along both
sides of every street (the square first, then the streets where the player
goes, then the backdrop), now and then a shed behind one; the tavern, the
smithy, the merchant's house and the warehouses take the place of the house
nearest to where the plan wants them. A house goes only where it is free (not
in the water, on the island, on the square, on a street or over another
building) and stands at the height of the highest corner of its ground. The
backdrop gets simple houses (`Houses.BuildSimple`: the walls and the roof,
no windows nor doors). Three layers: **Town square** (the houses within 40 m
of the square, luxel scale 2), **Town** (scale 4) and **Backdrop town**
(scale 8): the lightmap does not hold all of the town at the finest.
`Preview.ps1 -Set town` writes `Build/HousePreview/Town.svg`, the plan from
above, and lists where the special buildings stand.

`Tools/LevelBuilder/Forest.cs` grows the trees between the houses, in the
yards and on the banks, as in an old town: in the playable town the tree and
bush models of the courtyard (layer **Town trees**, `misc_model` with
`drawdistance` 120: not drawn farther than 120 m from the eyes), a box of clip
round every trunk; in the backdrop flat trees (two pictures of a dead tree
crossed, thin boxes of brushes with the picture on their wide faces, layer
**Backdrop trees**, luxel scale 16; the pictures are rendered from the tree
models by `Tools/Blender/MakeTreeCards.py`). `Preview.ps1 -Set town` draws
them on the plan.

`Tools/LevelBuilder/Lights.cs` lights the town for a foggy morning, when many
fires of the night have burnt out (layer **Town lights**): lampposts along
the playable streets every 18 m on alternate sides (a third of them burn),
braziers at the foot of the bridge, on the corners of the square and before
the special buildings, and four bonfires by the water (two burn, two are out
and smoulder). A few whole windows of the houses are lit from inside
(`Window_HouseLit`, 6%): they glow but throw no light.

`Tools/LevelBuilder/StreetProps.cs` puts the props of the streets (layer
**Street props**, models of `Tools/Blender/MakeStreetProps.py`, drawn within
60 m): against the walls of the houses (benches, barrels, sacks by the
fronts; woodpiles, crates along the sides; the warehouses, the mill, the
smithy and the boathouses their own), pieces of fence behind some houses,
four wells with a bucket and three broken carts by the streets; a turned box
of clip round every prop larger than a step. Nothing stands on a street, a
tree trunk or a fire.

- **Terrain** is a grid of heights, a point every 8 m; every triangle is a
  brush: its top is the ground, its walls and bottom are `Common/NoDraw`
  (yellow stripes, *NODRAW*): never drawn nor lit, only felt. Use nodraw on
  any face nobody can see.
- The Terrain layer has the property `_lightmap_scale` `8`: its luxels are a
  meter apart instead of 12.5 cm. Any group can have it (a wide floor far
  from the eye).
- The world has `_navmesh_bounds` `x0 y0 x1 y1` (map units): the dogs only
  get a navmesh inside this rectangle (the island, the bridge, the square).
  Widen it when the fights reach the streets.
- The world has `_grass_areas`, rectangles `x0 y0 x1 y1` one after another
  (map units): the wide ground of the town (luxel scale above 1) grows grass
  only inside them, at 0.35 of the density of the courtyard. `StreetProps.cs`
  writes them round the houses of the playable town.

- **Do not edit these layers by hand:** the builder replaces them whole when
  it runs again. Change the code instead, or move a piece out of the layer
  into the world (then it is yours, and the builder no longer touches it).
- Close the map in TrenchBroom before running the builder, or reload it
  afterwards: TrenchBroom would save its own copy over the new one.
- Everything else of the map (the inside of the chapel, the lights and the
  dogs inside) is drawn by hand as before.
