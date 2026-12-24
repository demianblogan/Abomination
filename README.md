<div align="center">

<!-- Logo goes here once it is ready:
<img src="Documentation/Images/Logo.png" alt="Abomination" width="480">
-->

# ABOMINATION

**A retro first-person shooter inspired by Quake (1996),<br>
built from scratch with modern C++ and OpenGL 4.6.**

[![C++23](https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/23)
[![OpenGL 4.6](https://img.shields.io/badge/OpenGL-4.6_Core-5586A4?logo=opengl&logoColor=white)](https://www.khronos.org/opengl/)
[![SDL3](https://img.shields.io/badge/SDL-3-1D4E89)](https://www.libsdl.org/)
![Windows x64](https://img.shields.io/badge/platform-Windows%20x64-0078D6)
<br>
[![CI](https://img.shields.io/github/actions/workflow/status/demianblogan/Abomination/CI.yml?branch=main&label=CI&logo=githubactions&logoColor=white)](https://github.com/demianblogan/Abomination/actions/workflows/CI.yml)
[![Release](https://img.shields.io/github/v/release/demianblogan/Abomination?color=1f6feb)](https://github.com/demianblogan/Abomination/releases/latest)
[![Status](https://img.shields.io/badge/status-in_development-orange)](Documentation/ROADMAP.md)
[![Milestone](https://img.shields.io/badge/milestone-0.6_Level_1--1-1f6feb)](Documentation/ROADMAP.md)
[![License](https://img.shields.io/badge/license-PolyForm_Noncommercial_1.0-1f6feb)](LICENSE.md)

[About](#-about) •
[Features](#-features) •
[Screenshots](#-screenshots) •
[Tech Stack](#%EF%B8%8F-tech-stack) •
[Download](#%EF%B8%8F-download) •
[Building](#-building) •
[Controls](#-controls) •
[Roadmap](#%EF%B8%8F-roadmap) •
[Documentation](#-documentation) •
[License](#-license)

</div>

---

## 🩸 About

**Abomination** is a fast-paced, old-school shooter: no reloading, no
cutscenes, no hand-holding — an axe, a shotgun and whatever crawls out of the
fog of a plague-struck town.

It grows one level at a time: first level 1-1 (version 0.6), around a
flooded chapel in an old town on a lake, with a main menu, music and the
sounds of the place; then the episodes of the full game. The
project is a deep dive into graphics programming: the engine is written from
the ground up, and every system — from the OpenGL renderer to the enemy AI —
is built to be read and learned from.

> [!NOTE]
> The game is in development. **Version 0.5** is out: the chapel in an old town on a lake, with dynamic lights, sky, fog,
> shadows, reflections and baked light
> — follow the [roadmap](Documentation/ROADMAP.md) to see what is being built next.

## 🎯 Features

<table>
<tr>
<td width="50%" valign="top">

### 🕹️ Gameplay
- **One complete level** — a chapel on an island, a town around a lake
- **Quake-style movement** — fast, fluid, skill-based
- **Mouse and keyboard or a gamepad** — with vibration and a little help to aim
- **An axe and a shotgun** — each with its own model and feel, and a weapon wheel that slows time
- **Dogs and villagers** — packs that hunt you on a navmesh
- Health, armor and shells to pick up; a main menu and options

</td>
<td width="50%" valign="top">

### 🎨 Presentation
- **Retro look** — low-poly models, low-resolution pixel-crisp textures
- **Modern lighting** — baked lightmaps, dynamic lights, HDR, bloom
- **Light** — shadows, light shafts in the fog, volumetric clouds,
  reflections in water and puddles
- A color grade of rot and plague, post-processing
- Music, sounds of the place, footsteps by surface

</td>
</tr>
</table>

## 📸 Screenshots

Every picture has the same size; click one to open it in full resolution.

### 0.5 — Lights

<table>
<tr>
<td align="center" valign="top" width="33%"><a href="Documentation/Screenshots/v0.5.0/TownAroundTheLake.png"><img src="Documentation/Screenshots/v0.5.0/TownAroundTheLake.png" alt="The old town around the lake and the chapel on its island, seen from above" width="176" height="99"></a><br><sub>The town around the lake</sub></td>
<td align="center" valign="top" width="33%"><a href="Documentation/Screenshots/v0.5.0/WaterReflections.png"><img src="Documentation/Screenshots/v0.5.0/WaterReflections.png" alt="The lake mirroring the houses on stilts, ripples and murky water" width="176" height="99"></a><br><sub>Water and its reflections</sub></td>
<td align="center" valign="top" width="33%"><a href="Documentation/Screenshots/v0.5.0/GrassAndFog.png"><img src="Documentation/Screenshots/v0.5.0/GrassAndFog.png" alt="Dead grass, bushes and bare trees before the chapel in the fog" width="176" height="99"></a><br><sub>Grass, bushes and fog</sub></td>
</tr>
<tr>
<td align="center" valign="top" width="33%"><a href="Documentation/Screenshots/v0.5.0/LightsAndBloom.png"><img src="Documentation/Screenshots/v0.5.0/LightsAndBloom.png" alt="Torches and braziers lighting the hall, ambient occlusion and bloom" width="176" height="99"></a><br><sub>Lights, GTAO and bloom</sub></td>
<td align="center" valign="top" width="33%"><a href="Documentation/Screenshots/v0.5.0/SunShafts.png"><img src="Documentation/Screenshots/v0.5.0/SunShafts.png" alt="Beams of the sun through the windows of the nave" width="176" height="99"></a><br><sub>Sun shafts and eye adaptation</sub></td>
<td align="center" valign="top" width="33%"><a href="Documentation/Screenshots/v0.5.0/CloudsAndScreenReflections.png"><img src="Documentation/Screenshots/v0.5.0/CloudsAndScreenReflections.png" alt="Volumetric clouds over the town and a puddle reflecting the street" width="176" height="99"></a><br><sub>Volumetric clouds and SSR</sub></td>
</tr>
</table>

### 0.4 — It Moves

<table>
<tr>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.4.0/HUD.png"><img src="Documentation/Screenshots/v0.4.0/HUD.png" alt="A pack of dogs attacking the player, blood, the shotgun in the hands and the HUD" width="176" height="99"></a><br><sub>A pack of dogs and the HUD</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.4.0/FirstEnemyDog.png"><img src="Documentation/Screenshots/v0.4.0/FirstEnemyDog.png" alt="The first enemy: a rotting dog with a skeleton and animations" width="176" height="99"></a><br><sub>The first enemy: an animated dog</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.4.0/ChapelAlphaLevel.png"><img src="Documentation/Screenshots/v0.4.0/ChapelAlphaLevel.png" alt="The chapel: the new level with pillars, a stained glass window and an altar" width="176" height="99"></a><br><sub>The chapel, the new level</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.4.0/GameOverMenu.png"><img src="Documentation/Screenshots/v0.4.0/GameOverMenu.png" alt="The GAME OVER screen after the death of the player" width="176" height="99"></a><br><sub>Death and GAME OVER</sub></td>
</tr>
</table>

### 0.3 — Boomstick

<table>
<tr>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.3.0/Shot.png"><img src="Documentation/Screenshots/v0.3.0/Shot.png" alt="A shotgun shot at a target dummy: muzzle flash, recoil, crosshair, hit marker and blood" width="176" height="99"></a><br><sub>A shot: flash, recoil, hit marker, blood</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.3.0/ParticleSystem.png"><img src="Documentation/Screenshots/v0.3.0/ParticleSystem.png" alt="Sparks, smoke and pellet marks where a shot hits a wall" width="176" height="99"></a><br><sub>Sparks, smoke and pellet marks</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.3.0/NewDebugWindows.png"><img src="Documentation/Screenshots/v0.3.0/NewDebugWindows.png" alt="The Effects and Weapon windows of the debug overlay and its new menu bar" width="176" height="99"></a><br><sub>Effects and Weapon windows</sub></td>
</tr>
</table>

### 0.2 — First Steps

<table>
<tr>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.2.0/TestLevel.png"><img src="Documentation/Screenshots/v0.2.0/TestLevel.png" alt="The textured test level" width="176" height="99"></a><br><sub>A level built in TrenchBroom</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.2.0/ConsoleAndPerformance.png"><img src="Documentation/Screenshots/v0.2.0/ConsoleAndPerformance.png" alt="The in-game console and the Performance, Entities and Assets windows" width="176" height="99"></a><br><sub>Console, performance, entities and assets</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.2.0/CollisionAndMovement.png"><img src="Documentation/Screenshots/v0.2.0/CollisionAndMovement.png" alt="Collider bounds, the player box and a box cast with the Renderer, Collisions and Movement windows" width="176" height="99"></a><br><sub>Collider bounds, player box and a box cast</sub></td>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.2.0/WireframeAndDisplay.png"><img src="Documentation/Screenshots/v0.2.0/WireframeAndDisplay.png" alt="Wireframe mode and the Display settings" width="176" height="99"></a><br><sub>Wireframe mode and display settings</sub></td>
</tr>
</table>

### 0.1 — Foundation

<table>
<tr>
<td align="center" valign="top" width="25%"><a href="Documentation/Screenshots/v0.1.0/RotatingCube.png"><img src="Documentation/Screenshots/v0.1.0/RotatingCube.png" alt="A rotating textured cube with the debug overlay" width="176" height="99"></a><br><sub>A textured cube and the debug overlay</sub></td>
</tr>
</table>

## 🛠️ Tech Stack

| Area            | Technology                                                                 |
|-----------------|----------------------------------------------------------------------------|
| Language        | C++23 (MSVC, `/W4 /WX`)                                                    |
| Graphics        | OpenGL 4.6 Core · Direct State Access · GLSL 4.60 · GLAD 2                 |
| Platform        | SDL3 — window, input, gamepads                                             |
| Architecture    | ECS with EnTT                                                              |
| Math            | glm                                                                        |
| Logging         | spdlog                                                                     |
| Audio           | miniaudio                                                                  |
| Models          | glTF 2.0 via cgltf · skeletal animation                                    |
| AI              | Recast & Detour navigation mesh                                            |
| Game interface  | RmlUi                                                                      |
| Debug tools     | Dear ImGui                                                                 |
| Levels          | TrenchBroom + own level compiler                                           |
| Build           | CMake · vcpkg · GitHub Actions                                             |
| Testing         | GoogleTest · CTest                                                         |

## ⬇️ Download

Every finished milestone is published as a ready-to-play build:
**[latest release](https://github.com/demianblogan/Abomination/releases/latest)**.
Unzip the archive anywhere and run `Abomination.exe` — nothing else to install.

Requires **Windows 10/11 (x64)** and a graphics card with **OpenGL 4.6**
support (any GPU from the last ten years with up-to-date drivers).

## 🔨 Building

Requires **Visual Studio 2026** (Desktop development with C++) and
**[vcpkg](https://github.com/microsoft/vcpkg)** with `VCPKG_ROOT` set.

```bash
git clone https://github.com/demianblogan/Abomination.git
```

Open the folder in Visual Studio — it picks up `CMakePresets.json`, vcpkg
fetches all libraries, and **F5** runs the game.
Full instructions, including the command line: **[BUILDING.md](Documentation/BUILDING.md)**.

## 🎮 Controls

The current build (version 0.4) puts you in a ruined chapel made in TrenchBroom, with Quake-style
movement, an axe and a shotgun, against dogs that hunt you down; when you die, any key starts again.

| Input | Action |
|:-----:|--------|
| <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> | Run forward, left, back, right (relative to the view) |
| <kbd>Space</kbd> | Jump |
| Left mouse button | Swing the axe / fire the shotgun (hold to keep going) |
| <kbd>1</kbd> <kbd>2</kbd>, mouse wheel | Take the axe, the shotgun; the next or the previous weapon |
| <kbd>Q</kbd> (hold) | The weapon wheel: the game slows down, move the mouse towards a weapon, let go to take it |
| <kbd>F</kbd> | Flashlight on / off |
| <kbd>L</kbd> | Letters |
| Mouse | Look around (while the debug overlay is open: hold the **right mouse button**) |
| <kbd>F2</kbd> | Switch to the free-fly camera and back (fly through walls: <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd>, <kbd>E</kbd> / <kbd>Q</kbd> up / down, <kbd>Shift</kbd> faster, right mouse button to look) |
| <kbd>F1</kbd> | Show / hide the debug overlay |
| <kbd>~</kbd> | Open / close the in-game console (the log) |
| <kbd>Alt</kbd> + <kbd>Enter</kbd> | Switch between windowed and borderless |
| <kbd>Esc</kbd> | Quit the game |

The same list, always in step with the key bindings, is in the debug overlay: *Tools > Controls*.

## 🗺️ Roadmap

| Version | Milestone              | Status |
|:-------:|------------------------|:------:|
| 0.1     | Foundation             | ✅     |
| 0.2     | First Steps            | ✅     |
| 0.3     | Boomstick              | ✅     |
| 0.4     | It Moves               | ✅     |
| 0.5     | Lights                 | ✅     |
| **0.6** | **Level 1-1**          | 🔨     |
| 0.7     | Episode 1              | ⏳     |
| 0.8     | Episode 2              | ⏳     |
| 0.9     | Episode 3              | ⏳     |
| 1.0     | The Full Game          | ⏳     |

<sub>✅ done · 🔨 in progress · ⏳ planned — details in [ROADMAP.md](Documentation/ROADMAP.md)</sub>

## 📚 Documentation

| Document                                   | What's inside                                         |
|--------------------------------------------|-------------------------------------------------------|
| 🗺️ [Roadmap](Documentation/ROADMAP.md)               | Milestones from 0.1 to level 1-1, and what may follow |
| 🔨 [Building](Documentation/BUILDING.md)           | Requirements and build instructions                   |
| 🏛️ [Architecture](Documentation/ARCHITECTURE.md)     | Modules, dependency rules, main loop, renderer, ECS, world |
| ✍️ [Code Style](Documentation/CODE_STYLE.md)         | Naming, formatting and C++/GLSL conventions           |
| 🌿 [Git Conventions](Documentation/GIT_CONVENTIONS.md) | Branches, commits, pull requests, versions          |
| 🧱 [Level Editing](Documentation/LEVEL_EDITING.md)  | Setting up TrenchBroom and building maps              |
| 📖 [Game Design](Documentation/DESIGN.md)           | Level 1-1, the menus, and the story of the full game  |
| 🎨 [Art Direction](Documentation/ART_DIRECTION.md)  | Episodes, palettes and rules for textures             |
| 📦 [Assets](Documentation/ASSETS.md)                 | Third-party assets and their licenses                 |
| 🧩 [Third-Party](Documentation/THIRD_PARTY.md)     | Libraries and tools with their licenses               |

## 📜 License

The source code is licensed under the
**[PolyForm Noncommercial License 1.0.0](LICENSE.md)** — you are welcome to
read, study and modify it for any noncommercial purpose.
Third-party assets keep their own licenses, see [ASSETS.md](Documentation/ASSETS.md).

---

<div align="center">

Made with 🩸 by **Alone Bull**

</div>
