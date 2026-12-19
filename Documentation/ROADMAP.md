# Roadmap

A living draft. It is reviewed after every milestone release and may change
at any time. Its main purpose is to answer two questions quickly: *where are
we now* and *what comes next*.

## Principles

- **One level at a time.** Level 1-1 is finished first, with a splash screen
  and a main menu, released as `0.6`; then the game grows level by level.
  There is no date: the game is developed for as long as it is fun to make,
  and the versions after the next one are sketches (see
  [Later versions](#later-versions)).
- **Every milestone adds something to play and something to see.** Constant
  gameplay and visual feedback keeps development motivating.
- **Learning OpenGL comes first.** Rendering features are introduced one
  concept at a time and explained in depth.
- **Architecture grows with need.** No speculative systems (YAGNI), but
  refactoring is done as soon as a need appears.
- **Versions:** `0.1` … `0.6` level 1-1, `0.7` … `0.9` the episodes, `1.0`
  the full game — see
  [GIT_CONVENTIONS.md](GIT_CONVENTIONS.md#7-versions-and-releases).

**Status legend:** ✅ done · 🔨 in progress · ⏳ planned

## Overview

| Version | Name                   | Status | Gameplay                                              | Visual / OpenGL                                          |
|---------|------------------------|--------|-------------------------------------------------------|----------------------------------------------------------|
| 0.1     | Foundation             | ✅     | Free-fly (noclip) camera                              | Window, OpenGL 4.6 context, debug output, textured cube, ImGui overlay |
| 0.2     | First Steps            | ✅     | Quake-style movement, collision with the level        | EnTT, resource manager, TrenchBroom map loading, brush texturing |
| 0.3     | Boomstick              | ✅     | First hitscan weapon, damage, sound                   | View model with sway/bob/recoil, muzzle flash, particles, decals, glTF loading |
| 0.4     | It Moves               | ✅     | First enemy: AI, navmesh, health, death, HUD          | Skeletal animation, game interface (RmlUi)               |
| 0.5     | Lights                 | ✅     | Light in combat (muzzle flash, fire), the chapel in a town around a lake | Linear HDR, PBR materials, dynamic lights, sky and fog, lightmap baking, shadows, reflections and water, post-processing |
| 0.6     | Level 1-1              | 🔨     | The axe and weapon switching, dogs and villagers, pickups, level 1-1 from start to end, pause | Main menu, splash, loading and level complete screens, music and sounds of the place, faster frames |
| 0.7     | Episode 1              | ⏳     | Four levels, saves, three new weapons, new enemies, the first boss | Rain, a storm, the night                                 |
| 0.8     | Episode 2              | ⏳     | Four levels, new enemies                              | A new palette                                            |
| 0.9     | Episode 3              | ⏳     | Its levels                                            | Cutscenes                                                |
| 1.0     | The Full Game          | ⏳     | The last level, the story                             | The end credits                                          |

## 0.1 — Foundation ✅

**Goal:** a professional project skeleton and the first 3D image on screen
that you can fly around.

| # | Branch                          | Status | Content                                                                 |
|---|---------------------------------|--------|-------------------------------------------------------------------------|
| 1 | `docs/project-foundation`       | ✅     | Roadmap, code style, git conventions, architecture draft, assets list, PR template, clang-format, editorconfig |
| 2 | `build/cmake-vcpkg-setup`       | ✅     | CMake, presets, vcpkg manifest, folder structure, empty executable, GoogleTest, CI on GitHub Actions |
| 3 | `feat/logging`                  | ✅     | spdlog logging: levels, per-module categories, console and log file     |
| 4 | `feat/window-gl-context`        | ✅     | SDL3 window, OpenGL 4.6 Core context, GLAD 2 loader, debug output, frame timer, animated clear color |
| 5 | `feat/debug-overlay`            | ✅     | Dear ImGui overlay: version, GPU, FPS, frame time graph; keyboard state (`Input` module), F1 toggle |
| 6 | `feat/textured-cube`            | ✅     | Assets folder copied next to the executable, JetBrains Mono for the overlay; shaders, buffers, vertex array, texture with DSA and RAII wrappers; rotating textured cube with MVP matrices, depth test and face culling |
| 7 | `feat/fly-camera`               | ✅     | Mouse state, input actions and bindings, `Renderer::Camera` (yaw, pitch, perspective) with math tests, free-fly camera: WASD, Q/E, Shift, mouse look with the right button; dark gray background |

**Done when:** the game opens a window, shows a textured cube that can be
examined with a free-fly camera, the debug overlay shows FPS, CI builds and
tests every PR.

![0.1 Foundation: a rotating textured cube with the debug overlay](Screenshots/v0.1.0/RotatingCube.png)

## 0.2 — First Steps ✅

**Goal:** load a level built in TrenchBroom and run and jump around it with
Quake-style movement.

Every branch ends with something visible in the game. Systems that cannot be
seen (collision, map geometry) get debug visualizations in the overlay.

| # | Branch                          | Status | Content                                                                 |
|---|---------------------------------|--------|-------------------------------------------------------------------------|
| 1 | `feat/fixed-timestep`           | ✅     | Debug menu bar (View, Settings > Display), V-Sync toggle, FPS limit; fixed 60 Hz simulation ticks with interpolation; main loop split into `Update`, `FixedUpdate`, `Render` |
| 2 | `feat/asset-manager`            | ✅     | Typed asset handles and a generic cache, texture and shader stores with magenta fallbacks, `RenderAssets`; Assets window in the overlay, debug windows remember their positions; crate texture on the cube |
| 3 | `feat/ecs-scene`                | ✅     | EnTT 4.0.0; `Mesh` asset and mesh store; crates as entities (`Transform`, `MeshRenderer`, `Spin`), render system; interpolation as a system for every moving entity; the camera as an entity, the renderer gets a `View`; entity inspector with module colors; `DemoScene` removed |
| 4 | `feat/debug-ui-scaling`         | ✅     | Debug overlay follows the display scale of Windows (DPI) for 4K monitors, plus a manual UI scale in Settings > Display |
| 5 | `feat/map-geometry`             | ✅     | TrenchBroom game configuration and a test map; `.map` parser (Valve 220); brushes → polygons by clipping with planes; the level as one mesh and one entity, Z-up → Y-up, camera at the player start; solid shaded and wireframe render modes; Renderer window with frame and level statistics; demo crates moved into the test room |
| 6 | `feat/screen-mode`              | ✅     | Escape quits the game; key combinations in input bindings; windowed size calculated from the monitor (75% of the usable area, 16:9) instead of a fixed size; screen modes Windowed, Borderless (default) and exclusive Fullscreen in Settings > Display and with Alt+Enter |
| 7 | `feat/brush-textures`           | ✅     | Art direction (4 episodes, palettes, texture rules) and a texture generator; Episode 1 wall, floor, planks and crate textures; texture coordinates from the Valve 220 axes; the level drawn in one part per texture with texture and direction shading; crates as brushes of the test map, demo crates removed; asset lifetime groups (Global, Level), level unloading and a Reload button |
| 8 | `feat/collision`                | ✅     | `World::Level` class; collision brushes (planes, bounding boxes, bevel planes); box trace through the brushes (Quake 2 style); debug lines (wide, depth-tested or on top, boxes and arrows) and world axes; Collision window: brush bounds, a trace from the camera, a colliding free-fly camera |
| 9 | `feat/log-console`              | ✅     | Recent log messages kept in memory (a third spdlog sink); an in-game console at the bottom of the screen (the ~ key): level and module filters, colors, auto-scroll, opacity and height; the game runs without a console window |
| 10 | `feat/player-movement`        | ✅     | The player as an entity (box, look angles, camera at the eyes) and F2 to switch to the free-fly camera; a new Physics module: gravity, sliding along walls, walking with Quake acceleration and friction, steps (also when landing on stairs) with smoothed view, jumping and air control, jumps between ticks kept; mouse captured while playing; stuck-in-wall detection and push-out; Movement window with a speedometer and sliders |
| 11 | `refactor/review-0.2`         | ✅     | A review of the whole project before the release: dead code removed, outdated comments fixed; map units (`Core/Math/Units.h`), shader locations (`Renderer/OpenGL/ShaderInterface.h`), the player box and start (`World/PlayerStart.h`) each defined once; one `LookAngles` component for the player and the free-fly camera, action axes, shared directions; player components in the entity inspector; one file per debug window and View submenus; magic numbers named; the colliding free-fly camera slides along walls; physics bugs found by a random walk on the map fixed (NaN at slanted faces, pushes out of walls); assertions for preconditions; Core and Renderer split into topic folders; then a guided walkthrough of the project; release v0.2.0 |

**Done when:** a level made in TrenchBroom loads with textures, the player
walks, runs and jumps on it and collides with its walls, movement behaves the
same at any frame rate.

![0.2 First Steps: the textured test level](Screenshots/v0.2.0/TestLevel.png)

## 0.3 — Boomstick ✅

**Goal:** a shotgun in the hands of the player: hitscan shots with a spread of
pellets, sound, recoil, damage to targets, a muzzle flash, particles and
marks on the walls.

Models and sounds come from CC0 packs (Quaternius, Kenney, CC0 sounds on
freesound) for now; own, bought or generated assets can replace them later.
Every asset is listed in `ASSETS.md` before it is committed.

| # | Branch                          | Status | Content                                                                 |
|---|---------------------------------|--------|-------------------------------------------------------------------------|
| 1 | `refactor/gameplay-systems`     | ✅     | The switching between the player and the free-fly camera and their updates move from `Application` into Gameplay systems, so the weapon has a place to plug in |
| 2 | `feat/audio`                    | ✅     | New `Audio` module on miniaudio, sound store in the asset cache, voices with a limit per sound, random pitch and variants; jump and landing sounds; Audio window (volume, playing voices, a test sound in 3D where the camera looks) |
| 3 | `feat/gltf-models`              | ✅     | glTF (`.glb`) loading: meshes, materials, textures; material store; a CC0 model standing in the test room |
| 4 | `feat/view-model`               | ✅     | The shotgun in the hands: drawn in its own pass with its own field of view (never inside walls), bob while walking, sway behind the mouse; window with sliders |
| 5 | `feat/hitscan`                  | ✅     | Fire action (left mouse button), single-barrel shotgun: pellets with a random spread, time between shots, recoil of the view and the model, shot sound; debug lines of the pellets; random numbers in `Core/Math`; unlimited ammo |
| 6 | `feat/damage`                   | ✅     | `Health` component; target dummies placed in TrenchBroom (`target_dummy`); traces against entities, not only walls; damage, hit sound, a destroyed target disappears; knockback from shots; a crosshair in the middle of the screen (its look set by the weapon), hit markers for hits and a different one for kills |
| 7 | `feat/impact-effects`           | ✅     | Muzzle flash sprite; particles (sparks and dust at hits, smoke, blood on characters); decals (pellet marks on walls, a limited number); effect textures from the texture generator; the crosshair pulses with every shot; Effects window |
| 8 | `refactor/review-0.3`           | ✅     | A review of the whole project before the release: the unused TexturedMesh shader removed; the damped spring and the approach factor (`Core/Math/Spring`), the drawn transform, the sliders of the tuning windows (`UI/Widgets`) and the loading of sound variants each written once; `UpdateWeapon` and `Render` split into named steps; the overlay gets the whole `GameplayState`; Gameplay and UI split into topic folders; effects tests; `WeaponViewModel` and `DebugLineDepth` names; `MeshPass`; a flat menu bar of the debug overlay with one Weapon window (tabs) and resizable windows; a guided walkthrough of Core, Input, Platform and Renderer; release v0.3.0 |

**Done when:** the player shoots the shotgun at target dummies in the test
level, the pellets spread, the targets take damage and are destroyed, every
shot is heard and leaves a flash, particles and marks on the walls.

## 0.4 — It Moves ✅

**Goal:** the first enemy: a melee monster that notices the player, runs to
them and strikes; it takes damage, feels pain and dies. The player has health
shown in a HUD and can die too, then the level restarts.

The enemy is a fat rotting dog: its body and texture made with Tripo, its skeleton and
animations (idle, walk, gallop, attack, pain, death) taken from a CC0 husky of Quaternius.
The navmesh comes last: until then the enemy runs straight at the player and
slides along walls with the same movement code as the player, like the
monsters of Quake; if time runs out, the navmesh moves to 0.5.

| # | Branch                          | Status | Content                                                                 |
|---|---------------------------------|--------|-------------------------------------------------------------------------|
| 1 | `feat/game-ui`                 | ✅     | The game interface on RmlUi (documents in RML/RCSS, controls, font effects such as outlines): SDL3 and OpenGL backends; fonts Oswald for the HUD and texts and Cormorant SC for titles, with every letter of the 5 languages (checked by a test) |
| 2 | `feat/hud`                      | ✅     | Health, armor (takes two thirds of a blow) and ammunition of the player (four kinds, 100 shells at the start, an empty click without them); HUD icons, vignettes and the damage arc in the style of Quake from the texture generator; sound events kept by the engine with a volume per event and per group (Effects, Voice, Music), tuned in the Audio window; the player feels damage and healing: the voice of the author (jump, hurt, death, relief), the sound of the blow, a punch of the view, a muffle of the world, a heartbeat at low health; the HUD on RmlUi with the crosshair, a red vignette, a shake and an arc towards the blow, a green vignette when healed, a pulse with the heart, a blinking empty ammunition; Player window |
| 3 | `feat/pump-action`              | ✅     | After every shot the shotgun is brought to the chest and its pump slides back and forth with a click (moved by code); the bolt, taken out of the body of the model, uncovers the window, and a smoking shell flies out, bounces off the level and stays on the floor (the 20 newest) with the sound of its fall |
| 4 | `feat/skeletal-animation`       | ✅     | Skins, joints and animation clips from glTF (with the nodes above the joints); skinning in the vertex shader; an animation player with named segments, speed and cross-fades; the first enemy model, a fat rotting dog made with Tripo and rigged with the skeleton and clips of a CC0 husky; an Animation window with the skeleton and axes |
| 5 | `feat/first-person-hands`       | ✅     | Hands holding the shotgun (WRAD ARMS, the texture slightly darkened and dirtied): posed on the shotgun in a Blender scene with IK handles (Hold, and HoldPumpBack with the left hand on the pulled pump), drawn with the weapon's matrix so they follow its recoil, turn and sway, blended between the two poses as the pump moves; the free-fly camera shows the weapon with the hands in the world |
| 6 | `feat/enemy`                    | ✅     | The dog, the first enemy: a map entity `monster_dog` placed in TrenchBroom; a character body moved by the player's movement code (sliding along walls, steps, gravity), health, hit by pellets; states idle (looking around, sniffing), patrol (wandering), alert (sight: a trace to the player within range and field of view; hearing: shots), chase (galloping straight at the player), attack (a leaping bite that hurts the player), pain; each with its clip and cross-fades; its sounds (bark, bite, landing, yelp, death); clip brushes for smooth stairs, walking along slopes, the model fitted to the ground; an Enemy window with the ranges and the lines of sight; the target dummies of 0.3 removed; Trace messages of what the dog decides (a Debug build writes from Trace on, the console hides Trace until it is checked) |
| 7 | `feat/death`                    | ✅     | The dog dies with its Death clip and its body stays: characters walk through it, shots hit it; at most N bodies (16 by default), the oldest sinks into the floor; below -40 health (a close shot, or shots at the body) it bursts into gibs that bounce and disappear, with blood and a sound (gib models and the sound approved first); the player dies: the weapon goes down, the HUD fades, the player falls on their back and the eyes close; GAME OVER (rusty iron letters) with its sound and PRESS ANY KEY TO RESTART; any key or mouse button restarts the level |
| 8 | `feat/navmesh`                  | ✅     | Recast & Detour 1.6.0 (vcpkg): a navmesh built from the brushes (clip ramps included) when a level loads, for the size of the dog; the dog chases the player along a path around walls (straight when the way is clear), repathing five times a second; patrol points only on the navmesh; Show navmesh and the path of every dog in the Enemies window |
| 9 | `feat/level-dressing`           | ✅     | The nave of the flooded chapel (E1, from a concept by ChatGPT): seamless textures generated with ChatGPT (walls, floors, trims; a door and a window as cutouts), Chapel.map (first generated from a plan in units, then edited only in TrenchBroom), with four octagonal pillars, a raised altar, a balcony, doors and windows in niches and a closed arch down to the crypt; the game starts there; the dog 20% bigger, with no bites through floors |
| 10 | `refactor/review-0.4`         | ✅     | A review of the project: the level is no longer copied for every moving character (a collision world of spans), posing and skinning allocate nothing per frame, only base color images of models decoded, the dog updated in named steps, one flight for shells and gibs, shared interface style values; architecture docs for navigation, enemies, animation and death; screenshots; release v0.4.0 |

**The HUD of the whole game** (the parts that come later are drawn when their
feature arrives):
- bottom left: health (0-100%), above it armor (0-100%; hidden while the
  player has none);
- bottom right: the ammo of the weapon in the hands, with one of four icons:
  shells (shotgun, double-barreled shotgun), bullets (machine gun, minigun),
  rockets (rocket and grenade launcher), cells (lightning gun);
- bottom center: keys (bronze, silver, gold), if keys are added;
- top center: an active power-up and its time left, if power-ups are added.

**Done when:** a monster in the test level notices the player, runs to them
around walls and strikes; the shotgun hurts it and kills it; the HUD shows
the health of the player, who dies and restarts the level when it runs out.

## 0.5 — Lights ✅

**Goal:** the look of the game changes completely: real light instead of the
made-up direction shading of 0.2. The biggest milestone so far; no hurry.

Decisions:
- **Hybrid lighting:** static light is baked into lightmaps by our own baker
  (a CPU ray tracer with a tree of triangles, BVH); dynamic lights are added
  on top while drawing.
- **Forward rendering**, not deferred: transparent water, blood and particles
  are lit the same way as walls. Forward+ (lights sorted into clusters) only if
  the number of lights grows.
- **PBR materials** (metallic-roughness): the glTF models already carry those
  maps.
- **Only what OpenGL supports.** DLSS, FSR 2/3/4, XeSS and hardware ray
  tracing need Vulkan or Direct3D 12. Anti-aliasing is FXAA, with FSR 1 for
  a render scale below 1; TAA was tried and dropped, because it blurred the
  pixel textures. A Vulkan backend is only an idea for after 1.0.
- Every effect can be switched off in the Graphics windows of the debug
  overlay until the options menu (0.6). Motion blur (camera only) and
  chromatic aberration (on damage) are options.
- The level grows with the graphics branches: level 1-1 (see `DESIGN.md`)
  now starts outside, in a courtyard before the entrance of the chapel, so
  the sun is seen outside and the fire inside. Every generated asset is
  approved before it is used.
- Only light sources of the time: torches, braziers, campfires, candles,
  chandeliers, oil lanterns; and a flashlight as a game convention.

| # | Branch                          | Status | Content                                                                 |
|---|---------------------------------|--------|-------------------------------------------------------------------------|
| 1 | `perf/monster-cost`             | ✅     | Tracy 0.14.1 (started by the game only, zones in the main loop, the dogs, movement, traces, animation and drawing, GPU zones); `--benchmark` (a repeatable fight with an invulnerable player) and `Tools/Profiling/Capture.ps1` (a capture turned into the cost of every zone per frame); the dogs turned out cheap in Release (their cost was a Debug cost), the frame did not: draws with the index range given (`glDrawRangeElements`: the Intel driver read every index on the CPU), HUD properties set only when they change (RmlUi rebuilt the geometry), the boxes of the characters gathered without allocating; 190 → about 410 FPS in the Release benchmark; V-Sync off and the debug overlay hidden by default |
| 2 | `feat/linear-hdr`               | ✅     | Named passes of the frame for RenderDoc (`GLDebugGroup`) and a first frame studied in it; shader hot reload in Debug builds (a file watcher that waits until a file stops changing, the old program kept on a compile error); the benchmark saves a screenshot halfway; the scene drawn into an HDR framebuffer (`RGBA16F`) in linear values: sRGB textures for the world, colors of the code converted, a Present pass over the screen with exposure and the ACES tone mapping curve back into sRGB, the game interface in sRGB on top; tone mapping and exposure in the Renderer window; about 1.3 ms per frame on the Intel GPU |
| 3 | `feat/materials`                | ✅     | Tangents for normal maps (exact ones from the texture axes of brushes, MikkTSpace for models); a PBR material per texture and model part (base color, normal, roughness and metalness, emissive, height), the maps of a brush texture found by file name, every map of the glTF files now read, a material of every part in the Entities window; the `Lit` shader: Cook-Torrance (GGX, Smith, Fresnel) under a made-up sun until real lights; the maps of the 16 Episode 1 textures made from their colors by `Tools/MaterialMaps` (with a preview page); parallax occlusion mapping of walls and floors (a fixed number of steps), specular anti-aliasing and smooth data maps against flickering; debug views of the material in the Renderer window; 176 FPS in the Release benchmark |
| 4 | `feat/dynamic-lights`           | ✅     | The design document (story, endings, episodes, level 1-1); `point_light` and `spot_light` in TrenchBroom (named like in Unity; a spot turned by the rotate tool and shown as a cone), the lights of a frame in a storage buffer and lit by the same Cook-Torrance as the sun, lights out of reach skipped per pixel (12 lights: 53 → 99 FPS in the Release benchmark); torches, braziers, candles and lanterns as one entity each: a model made in Blender (lit and burnt out), a flickering light at its fire, flames as flipbooks (torn for wood, calm for wicks) with sparks and smoke, a box of clip; models of the map face their angle as in the editor; the muzzle flash lights the world; tone mapping curves compared (ACES by Hill, AgX), ACES stays. A depth pre-pass was tried and dropped; the flashlight moves to `feat/shadows` |
| 5 | `feat/sky-and-fog`              | ✅     | Sky brushes (`Common/Sky`) drawn as windows onto the sky, like in Quake: a gradient and two layers of clouds drifting over each other; the sun of a map (direction, color, intensity) shown on the sky, its light baked in the next branch, the made-up sun turned into a preview; distance and height fog on surfaces and sprites, the haze of the horizon in its color; `Tools/LevelBuilder` builds parts of maps by code into layers of TrenchBroom: a new shell of the chapel after the concept art (plinth, buttresses, pointed windows open to the sky with grates, open door, a gabled roof of shingles on trusses) and its courtyard (an island in the water, steps, parapet, gate, houses, light sources), where the player now starts; the game reads layers and groups as part of the world |
| 6 | `feat/lightmaps`                | ✅     | Our own baker, run from the Renderer window in the background of the game: the faces laid out in a lightmap atlas (a luxel every 12.5 cm), a CPU ray tracer through a tree of boxes (BVH), direct light with soft shadows (the lamps, the fires and the sun of the map, entering only through openings), the light of the sky and two more bounces, a cache file next to the map (RGB9E5, checked against the map and the sun); a grid of light probes that lights the dogs, the models and the weapon, and the fog lit by them in a box of froxels that follows the camera; the light of the fires baked apart and flickering with them (the 4 fires of every face, Quake's light styles per fire); faces with a lightmap loop only over the moving lights (58 → 72 FPS); parallax that follows the joints of the masonry (4 steps, faded out in the distance; 72 → 88 FPS); a draft bake (42 → 6 s for the chapel); debug views of the luxels, the fire layers and the light alone |
| 7 | `feat/chapel-expansion`         | ✅     | The end of level 1-1 grown into an arena (plan: `DESIGN.md`): a dock and a causeway to the gate, the island 55 × 81 m, the nave lengthened to 24 × 40 m with an apse, four pairs of pillars, a balcony along the west wall and a choir loft, a bell tower, a side door to a graveyard east of the chapel and behind the apse with a mausoleum, a path around it all: a loop instead of a straight line; the inside of the chapel built by code (`Tools/LevelBuilder`); props of brushes (pews, graves, coffins, crates), which cast baked shadows, and approved models (dead trees, a cart, barrels, a cage); one dog inside for now (the enemies of the level are placed with the final level); lanterns, torches and lampposts of the grounds, a sun from the south-east, shadows of the trees and of tufts of dry grass in the bake, the grass swaying; then measured on the Intel GPU: the level loads in 1 s instead of 27 (the fires of a face chosen from cached luxels), grass in chunks culled by the view frustum and drawn up to 25 m, parallax faded out between 6 and 10 m, a render scale slider (1.0 by default), metal lit by the lightmap; `--start` and `--bake` launch options |
| 8 | `feat/auto-exposure`            | ✅     | Eye adaptation, moved forward from post-processing because the chapel inside was too dark at a fixed exposure: a compute shader sorts every 4th pixel of the HDR frame into a histogram of 256 bins of brightness, a second one averages it in stops without the darkest and the brightest tenth (a torch or the sky do not decide it) and moves the exposure towards a part of the way to the brightness of the courtyard (strength 0.8: the courtyard keeps its exposure, the nave gets 5 stops brighter), faster into light than into darkness, within limits; all on the GPU, nothing read back; the switches, the reference, the strength, the limits, the speeds and the histogram in the Renderer window; 0.5 ms of the Intel GPU. On the way: no light speckles in the dark hall (one ray brings at most a set light, 256 rays for the bounced light, its grid blurred), no haze of the courtyard through the walls (the fog reads only the slices in front of a pixel, its probes sealed by walls when a level loads, blurred over their neighbours), the lightmap signature ignores line ends, the game starts from a folder with any letters in its path (the log and RmlUi open files by their wide names, an unexpected error is shown in a window), one stair up to the balcony |
| 9 | `feat/shadows`                  | ✅     | Sprites lit by the probes (bullet marks, blood and smoke were drawn in their own colors, bright in the dark); a thin smoke over the embers of the pyre, dark and tall over its ash; stained glass that lets the sun through in the bake, tinted by its picture, and glows; shadow maps and the flashlight (a spot held beside the eyes that follows the view with a delay, F switches it, soft edges by PCF; it stays for the catacombs of level 2); the sun shadows of the dogs and the bodies (one shadow map over what the camera sees, no cascades: the level is small); light shafts in the fog through the windows, coloured through the stained glass, kept steady by blending the frames before; ground-truth ambient occlusion (GTAO) on the light from everywhere only; the weapon in the hands with its own occlusion and its own shadow map from the light that lights it most; no bullet marks on the sky; a round haystack and lumpy heaps of rubble; parallax faded out between 15 and 30 m. Then measured: the render sweep (`--sweep`: every feature switched off in turn, GPU timestamps), shader variants that test the depth first for opaque surfaces, a smaller flashlight map read on its rim first, models lit only by the lamps that reach them: 34 → 19.7 ms of the Intel GPU in the nave with the flashlight on. The crypt moves to a later branch |
| 10 | `feat/volumetric-clouds`     | ✅     | Volumetric clouds instead of the two drifting textures: tiling Perlin-Worley and Worley noise made in the background when the game starts, and a weather map; a layer of cloud 1.5–3.5 km above a curved Earth, walked through by a compute shader into a map of the sky (a texel of every 4 × 4 a frame, jittered and blended over the frames, the noise read as blurred as a step is long: no grain, no shimmer at the horizon); lit by the sun with multiple scattering, a silver lining, dark "powder" edges, far shadows of towers and the light of the sky; settings in the Renderer window and a `clouds` step of the render sweep, 11 → 6 ms. Pixel and voxel styles were tried and dropped, and so were the shadows of the clouds on the ground (they only darkened the small levels) |
| 11 | `feat/post-processing`        | ✅     | Bloom (up to 6 smaller copies of the frame added back up, no threshold: the light of torches, stained glass and the sun in the windows spreads softly); a color grade per episode (a 3D table of 32³ colors; purgatory for episode 1: colder, greener, less colorful); vignette and film grain; chromatic aberration after a blow; FXAA 3.11 (TAA tried and dropped: it blurred the pixel textures); FSR 1 (EASU and RCAS) for a render scale below 1, 7 ms saved at 0.75; camera motion blur, an option off by default; every effect a switch and a step of the render sweep (the frame 33 ms on the Intel GPU, the effects 3 ms of it). The developer console rebuilt: the Display, Levels, Graphics and Tools menus, the Renderer window split into six Graphics windows, the Player window with the movement and the weapon as tabs, the World window with physics, effects and shells, the Entities and Assets windows removed, the FPS counter and the performance panel over the game, adaptive V-Sync, settings files (`Assets/Settings`) saved from the windows, episodes (`Assets/Episodes`) and the Levels menu, a Controls window built from the bindings; the player no longer starts inside the floor; version 0.5.0-dev |
| 12 | `feat/level-expansion`        | ✅     | The chapel in an old town that grew by itself (plan: `DESIGN.md`), all built by code (`Tools/LevelBuilder`): a lake around the island with shoals and piers, two rivers that turn away behind the houses, uneven ground from noise, the bridge lengthened to a square as large as the church; crooked streets with the houses along them at their own angles, sheds behind; nine house designs (three each of one, two and three floors: wood, stone, half-timber, wattle and daub), a shed, a stable, a smithy, a warehouse, a water mill, boathouses, stone bridges; the outside of the chapel (a deep portal, a rose window, pinnacles, an apse with flying buttresses); trees and bushes between the houses, flat trees in the backdrop; lampposts, braziers, bonfires and lit windows of a foggy morning; barrels, crates, sacks, woodpiles, carts, wells, benches and fences (11 models) along the houses, grass near the playable houses; a bake mode (the game pauses and draws only the progress) and `--bake=draft`; a draw distance for models; two grids of light probes (1 m over the area of the fights, 4 m over the town: the lightmap 164 MB instead of 617, the bake 18 minutes); about 26 FPS on the Intel laptop. Fall damage and the barricades of the south streets moved to 0.6 |
| 13 | `feat/reflections`            | ✅     | Reflection probes (`env_reflection`): cube maps of 128 texels rendered on the GPU when a level loads, blurred into 6 levels by roughness, corrected by the box of their room (box projection, a margin of 10 cm so the floor and the walls on its faces do not flicker), placed by the level builder (the nave, the apse, the courtyard, the graveyard, the island, the square, the open air); only metal and what is as smooth as a puddle reflects, made as bright as the light at the surface (normalized reflections: no grey sheen on the gun or the stone); no broken numbers on NVIDIA and AMD; the lake and the rivers turned to murky water (`func_water`): ripples from two moving normal maps, swell, Fresnel, refraction of the bed, murk by depth, soft dirty foam at the shores, the shade of piers and bridges and the sharp shadow of the sun; the town mirrored in it (a planar reflection at a third of the width and height, without grass and parallax, 50 m, skipped when no water is seen); screen-space reflections over the depth of the ambient occlusion and the last frame's picture, the probes where the screen has nothing; puddles of three shapes in the ruts of the streets and on the square; measured on the Intel laptop: the water reflection 4.1 → 2.6 ms, the probes and the screen reflections under 1 ms each, the frame 42 → 40 ms. The pool dropped (the lake is the water), the shores stay open (in 0.6 the houses and fences keep the player from the water), blood keeps no reflection (sprites) |
| 14 | `docs/demo-plan`               | ✅     | The project turned into a demo: one complete level with a main menu by the end of December; the roadmap, the design and the README rewritten; the review and the optimization moved to 1.0 |
| 15 | `feat/polish-0.5`             | ✅     | The last look at the graphics before the release: no glow along the joints of the wet flagstones (they reflected the sky); grass that does not shimmer (mipmaps that keep the blades, thicker blades, far tufts sink into the ground) and grows only on earth; several kinds of grass and weeds instead of one tuft, and overgrown bushes that sway in the wind; lamps that no longer light models through walls, and the sun on the models from the shadow map of the level, so a cart under a roof stays in the shade; the light shafts drawn for every pixel (no grid of squares at middle distances, 4.9 ms of the Intel GPU) and the clouds read smoothly; the town in the lake drawn as soon as the eyes turn to it; no z-fighting on the threshold of the chapel; a new rusty iron for the fences, gates and crosses, in the colors of the courtyard gate; the shotgun brighter and without stripes on its barrel, the hands without any shine; house windows that reflect the street; `--start` takes the pitch of the eyes and F3 copies the place of the player in that form; screenshots, release v0.5.0. A lens flare of the sun was tried and dropped: its ghosts did not suit the foggy town; so were pixel-sized textures for the weapon and the hands |

**Done when:** the courtyard, the chapel and the town are lit by baked
light with soft shadows and bounced light; fire flickers and the shots light
the walls; water reflects and refracts; the picture is HDR with tone mapping,
bloom and anti-aliasing; eight dogs cost far less than before.

## 0.6 — Level 1-1 🔨

**Goal:** level 1-1 finished, released as `0.6.0`: the game opens on a splash
screen and a main menu, the level is played from the first step to the last
door with both weapons and every enemy, and ends with the level complete
screen. The order of the
branches may change; each starts with its own plan.

| # | Branch                 | Status | Content                                                                 |
|---|------------------------|--------|-------------------------------------------------------------------------|
| 1 | `perf/frame-cost`      | ✅     | Faster frames, measured on a walk. 1. The benchmark route (`--route`): the player walks the square, the bridge, the courtyard, the nave and the graveyard by themself in a minute; the report gives each part its average FPS and 1% low (19.8 and 12.8 FPS on the Intel laptop at the start). 2. The HUD measured: 0.14 ms of CPU (0.23 under the bites of the dogs); the 2–7 ms the profiler showed were its own GPU zone around each of the dozen draws of the HUD, now gone (a build without the profiler never paid them). 3. The collision traces measured: 0.3 ms a frame on the route (0.6–0.8 with the dogs); the "3500 a frame" were 1.2 million traces made while loading, for the light of the fog. So the loading made faster instead: 8.6 → 4 s from the start to the first frame (the map, the sound and the lightmap file read in threads of their own while the window and the level are made; the map, the faces near the fires, the shapes of the brushes, the fog and the shore of the water worked on all cores; the fog asks only the brushes near each line, by 4 m squares). The load steps are written to the log. 4. The models skipped outside the view (they were cut only by distance): 4.3 → 1.9 ms of CPU, 19.3 → 20.2 FPS; instancing left out, the game waits for the video card. 5. The grass measured: 1.3 ms of the video card, left as it is; the level itself takes 23 ms (Lit.frag for every pixel). 6. The clouds computed half of their map a frame (5.4 → 2.7 ms), 21.4 FPS; the sun shafts kept at half the size (their sharp edges), only the pixels without a beam no longer written. 7. A render scale of its own on a video card built into the processor, 0.75 through FSR (`render_scale_integrated`): 28.8 FPS, 1% low 20.2. In all 19.8 → 28.8 FPS on the route. Each step measured on the route before and after. The hitch of 150 ms 4.4 s into the game is Windows changing how it shows the frames of the window (a menu before the level will take it); the route waits 5 s before it measures |
| 2 | `docs/demo-in-0.6`     | ✅     | The demo becomes 0.6: its branches (the cost of the video card, the axe, the enemies, the pickups, the sound, the main menu, the pause, the loading screen, the level, the end screens, the clean-up), no date; the versions after it sketched (0.7–0.9 the episodes, 1.0 the full game); the roadmap, the design, the README and the git conventions |
| 3 | `perf/gpu-cost`        | ✅     | The video card, which the frame waited for: on the route on the Intel laptop 28.8 -> 38.9 FPS (1% low 20.2 -> 29.3). Measured with `--sweep` in the square, the courtyard, the nave and the graveyard first. 1. The meshes of the level cut into squares of 64 m, each drawn only in view (it was drawn whole in every pass, the reflection in the water too): 31.1 FPS. 2. The faces of the level lit by a smaller variant of the lighting shader (`Lit#OPAQUE#LIGHTMAPPED`): an Intel card ran the big one for 8 pixels at once instead of 16, so every part of it seemed to cost 1-2 ms: 32.3. 3. A built-in video card stretches the scene and sharpens it in one pass (`upscaling_integrated = sharpened`) instead of FSR, 3.1 -> 0.8 ms: 34.6. 4. The sun shafts at a quarter of the scene there: 35.5. 5. The clouds a quarter of their map a frame there: 38.9. Tried and left: drawing near to far, fewer points of the fog volume (within the noise); the ambient occlusion is cheap already (0.8 ms, its depth is shared with the reflections). The render sweep measures the scale of a built-in card now |
| 4 | `feat/axe`             | ✅     | The axe, the weapon the player starts with: a dog dies of 2 hits. 1. This plan. 2. The model: "Hatchet (low poly)" by AndreyUEDev (CC Attribution, 1.4k triangles), prepared by `Tools/Blender/PrepareAxe.py` (turned and placed, its textures 1024 -> 128, their pixels as big as the shotgun's, the maker's brand on the handle painted over with wood, the colors matched to the palette); seen in the game and approved first. 3. Two weapons and switching between them: slot 1 the axe, slot 2 the shotgun; the mouse wheel, <kbd>1</kbd> and <kbd>2</kbd>; the weapon goes down and the other comes up. 4. The axe in the hands, with no hands (they would be off the screen): every weapon held its own way (position, turn, field of view), tuned in the Player window with a Copy button; the left and center sides taken out for every weapon. 5. The swings: two by turns; a hit is looked for along an arc in front within reach and hurts a dog or a body; the crosshair of the axe a dot, with a ring around it while a dog is within reach; what a blow or a pellet throws off depends on the surface (sparks off stone and iron, chips and a cut in wood, clods off earth, a splash and rings on water, a bloody cut or hole in a body), models are hit too; bodies in sacks made as a model. 6. A trail behind the blade while it strikes: a thin pale ribbon that fades. 7. The HUD: the ammunition (the number and its cell) sinks and hides with the axe and comes back with the shotgun. 8. 2D pixel icons of the axe and the shotgun (approved first). 9. The weapon wheel while <kbd>Q</kbd> is held: 8 segments of rusty pixel iron drawn by a shader over a soft shadow, the game slowed down and the screen blurred (from the chain of bloom), a weapon chosen by moving the mouse towards it (its segment slides out and glows, grey without ammunition), the ammunition of the chosen weapon in the middle, the segments empty for the weapons to come. 10. The crosshair of the shotgun: four corner marks on the diagonals of the spread and a dot, with dark outlines; every pellet that hits shown as a red dot where it flew; at a kill the marks spring out and back. 11. The sounds: a quiet torn rush of air for the swing (synthesized by `Tools/SoundGenerator`), a blow by surface (stone, metal, wood, earth and cloth, water, a body; Kenney Impact Sounds), a dull knock a note of a major scale higher for every segment of the wheel; while the wheel is open the world sounds slowed down and muffled. 12. The light of the changed map baked again; the documents; the branch marked done |
| 5 | `feat/main-menu`       | ✅     | The way into the game, after the author's description. 1. The plan. 2. Screens of the game (`ScreenFlow`): it opens on the menu, black fades between screens; the runs for measuring (`--start`, `--benchmark`, `--route`, `--sweep`, `--bake`, `--map`) still go straight into the level. 3. The splash: the picture of the author's studio, Alone Bull, for 2 s, any key skips it. 4. The scene of the menu: a copy of the map cut down to what a still camera looking up at the church sees (`Tools/MenuScene`), with its own bake (`--bake --map=Maps/MainMenu.map`); `--screenshot` saves it without the menu. 5. The title ABOMINATION: IM Fell English SC made bold, in tarnished bronze rendered in Blender, a wide dark outline, a gleam passing every 7 s, over drifting smoke with embers and a glow of fire. 6. The items: PLAY (NEW GAME; CONTINUE, LOAD GAME and SELECT LEVEL grey until there are saves; BACK), OPTIONS, ACHIEVEMENTS (grey for now), CREDITS, QUIT; grey items cannot be chosen; they appear one by one; the chosen one grows in a moving fog; a press pulses before it counts; the mouse and the keyboard (arrows, Enter, Esc back a page). 7. Quit: the screen darkens for 1 s. Credits: a letter from the author on an old burnt sheet. 8. The loading screen: a picture of the level between two bars of blackened iron, LEVEL 1-1 and its name from the episode file above, a groove filling with blood below, then PRESS ANY KEY TO CONTINUE. 9. The options, kept in `Options.settings` in the folder of the player, applied at once, SAVE, RESET TO DEFAULTS and a warning when a page is left unsaved, a hint beside the selected row: DISPLAY (window mode, resolution, V-Sync, FPS limit, show FPS, brightness; the countdown of Keep changes and the size of the interface left out). 10. GRAPHICS in tabs VIEW (field of view, render scale, upscaling, FXAA), LIGHTING (shadows, clouds, light shafts, ambient occlusion, reflections) and POST EFFECTS (bloom, motion blur, vignette, chromatic aberration, color grade, film grain); lower defaults on a video card built into the processor. 11. AUDIO: master, music, effects, monsters, voice, ambient and interface (the groups Monsters and Ambient new). 12. CONTROLS in tabs MOUSE (sensitivity, invert Y, smoothing, the wheel), KEY BINDINGS (two keys an action, a taken key refused, keys bound by their place on the keyboard) and GAMEPAD (grey until the game takes a gamepad). 13. GAMEPLAY in tabs VIEW (screen shake, weapon sway, landing dip, pain effects) and HUD (the counters, the crosshair and its color, hit markers); no difficulty setting, the game grows harder through the campaign. 14. LANGUAGE: English for now; Spanish, German, French, Russian and Ukrainian come with their translations. 15. A faster menu: its scene stands still and keeps what it made once (`StillScene`: the ambient occlusion, the clouds, the beams of the sun, the exposure), 26 → 33 FPS on the Intel laptop; its title and fog in `MenuSceneRenderer`. 16. The documents |
| 6 | `feat/taa`             | ✅     | Temporal anti-aliasing, tried again (in `feat/post-processing` it blurred the pixel textures), and kept: smoother and nicer than FXAA, the pixel textures as sharp. The version of the game in the corner of the main menu. The projection jittered by a fraction of a pixel every frame (Halton 2, 3), the weapon too, not the interface. The motion of every pixel from the depth of the world and the cameras of both frames (the weapon moves with the eyes; the dogs, the turns and the fire showed no trails, so the models need no motion of their own). The resolve before the bloom: the frame blended into the history, the history clipped to the colors around the pixel in YCoCg; three pictures swapped round, nothing copied. RCAS sharpening inside Present instead of a pass of its own; no mip bias (the textures stayed sharp without it). The ANTI-ALIASING row: OFF, FXAA, TAA; the old FXAA switch of the options file still read. On the Intel laptop about 3.6 ms more than FXAA. FXAA together with TAA left out (it would only blur what TAA smoothed); FSR 2 later, on top of it |
| 7 | `feat/enemies`         | ⏳     | The enemies of level 1-1, two kinds by behavior: dogs (two breeds) and villagers who look like zombies (men and women, three kinds of clothes, never two alike side by side), with scythes, sickles and clubs; models with animations (walk, attack, pain, death), melee attacks on the navmesh of the dogs |
| 8 | `feat/pickups`         | ⏳     | A health box, armor and shells for the shotgun: models that spin and bob, placed in the level or dropped by enemies (where and how often: with the level). Maybe several sizes of health and armor (+25, +50, +100) |
| 9 | `feat/sound`           | ⏳     | Music of the menu and of the level; the sounds of the place (flies, far creaks and screams, the water, the fires); footsteps that depend on the surface (stone, wood, mud, grass); hits on walls that depend on the surface too (stone, wood, water), for the shotgun and the axe; a mixer in the debug overlay to balance them by ear |
| 10 | `feat/pause-menu`     | ⏳     | The game stops on <kbd>Esc</kbd>: go on, the options, back to the main menu, quit |
| 11 | `feat/level-1-1`      | ⏳     | The final plan of the level after the author's drawing; the rest of it built, what is not needed removed (less work for the processor), the passages to other districts closed so the level is linear; every prop placed and new ones made; the pickups, the axe and the shotgun to pick up; the monsters, in groups that appear when the player reaches a place |
| 12 | `feat/level-complete` | ⏳     | Touching the door of the cellar under the church ends the level: a screen of the level complete with the credits (from `ASSETS.md`), then the main menu |
| 13 | `refactor/cleanup`    | ⏳     | Dead code removed (the debug tools no longer needed, old experiments); a review for bugs; a last measure on the route; README, screenshots, release `0.6.0` |

**Done when:** the game opens on the splash screen, the menu leads into the
level and back, the level is played to its end without the debug overlay, and
the options are kept between runs.

## Later versions

There is no date: the game may grow for years. The versions after 0.6 are
sketches, decided one at a time:

| Version | Sketch |
|---------|--------|
| 0.7 | Episode 1 (four levels); saves (an autosave after a level, manual saves); the main menu grows (choose a level, continue, load); new enemies of episode 1; three new weapons, one a level; the first boss at the end of the episode; weather (rain, a storm, the night) |
| 0.8 | Episode 2 (four levels), its enemies, a new palette |
| 0.9 | Episode 3, cutscenes |
| 1.0 | The last level, the story told, the end credits |

Other ideas, not placed in a version yet:

- **Languages and gamepad:** English, Español, Deutsch, Русский,
  Українська; DualSense haptics, adaptive triggers and light bar.
- **Weapon animations of the hands:** drawing and pushing shells in one by
  one, made in Blender.
- **The weapon pulls back near walls**, a visual touch only.
- **Developer tools:** a window with a list of levels, god mode and weapons;
  typed commands with autocompletion sharing one command registry.
- **Material files:** variants of one material with their own settings
  instead of copies of textures (`Pillar_MossyBlocks`, `Pillar_WetFlagstone`).
- **Visibility of level parts** (BSP leaves and PVS, or portals) if a larger
  level is ever too slow to draw as one mesh.
- **Achievements.**
