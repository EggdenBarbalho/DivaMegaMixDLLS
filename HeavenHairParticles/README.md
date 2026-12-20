# Heaven Hair Particles

A native hair particle plugin for **HEAVEN -ATOLS REMIX-** in Hatsune Miku: Project DIVA Mega Mix+ on Windows. It attaches six Glitter effects to Miku’s twin tails, three on each side. Arm movement triggers alternating bursts of eight and nine particles, spaced at least 0.6 seconds apart.

This repository contains the plugin and the tools to build its particle archive. The full song mod supplies the stage, music, charts and PV data.

## Build and test

Install Visual Studio 2022 or newer, or the corresponding Build Tools, with **Desktop development with C++**, the x64 MSVC compiler and a Windows SDK. The project uses C++17 and the Windows SDK. The game layout is defined in `src/game_layout.h`.

From the repository root in PowerShell, run:

```powershell
.\build.cmd
.\test.cmd
```

The DLL is written to `build/HeavenHairParticles.dll`. If automatic compiler detection fails, run the commands from an x64 Native Tools Command Prompt.

The offline tests check anchor selection, coordinate transforms, idle behavior and burst timing at 30, 60 and 120 FPS. In-game rendering requires a separate check. The plugin uses game-specific addresses and structure layouts. It checks the expected instructions before enabling the effect and does not write a log file.

## Generate the particle archive

The DLL builds with the checked-in effect hashes. To generate the FARC, use Python 3.12 and Pillow. Run these commands in PowerShell:

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe tools\build_particles.py
```

The generator reads six JSON effect definitions and four DDS textures. It writes `heaven_miku_dlc.farc`, `conversion.json`, intermediate files and a candidate `particle_hashes.h` under `build/particles/`. If you change the effect names or their order, compare the generated header with `src/particle_hashes.h`, update the checked-in header and rebuild the DLL. Keep the three left anchors before the three right anchors.

The conversion approximates randomized source colors with deterministic color ramps. Check particle size and color in the game after changing the assets.

[Integrate the DLL and particle archive into the mod](docs/integration.md)

## Repository layout

| Directory | Contents |
| --- | --- |
| `src/` | C++ plugin, embedded offline tests and effect hashes |
| `res/` | Effect definitions and particle textures |
| `tools/` | FT Glitter archive generator |
| `docs/` | Mod configuration and PV integration |

## AI DISCLOSURE 

This DLL was developed with the assistance of AI tools (ChatGPT, Claude, and Gemini, for example). 
*Oh em gee! Ai slop guys!*

## Credits

HEAVEN port by Eggden. Chart by cracco_mango and Luizaaaheart. See [third-party credits](thirdparty.txt) for game layout, asset and format references.
