# Push the Door

An SKSE plugin for Skyrim Special Edition that makes doors always swing **away** from whoever opens them, so they no longer shove you back or trap you.

Optionally, doors can also open by themselves when the player or an NPC walks toward them.


## Features

- Doors swing away from the player and from NPCs
- Optional auto open (off by default)
- Frees NPCs that keep walking into an open door
- Pulls instead of pushing when something is in the way (on by default)
- A pulled door does not collide while it opens, so it cannot shove you back (on by default)
- Leaves cabinets, wardrobes and other furniture doors vanilla
- No ESP, no Papyrus scripts, no mesh edits
- Safe to install or remove in the middle of a playthrough
- Works without any configuration

## Supported versions

| Skyrim | SKSE64 | Address Library |
|---|---|---|
| 1.5.97 | 2.0.20 | SE files |
| 1.6.1170 (Steam) | 2.2.6 | AE files |
| 1.6.1179 (GOG) | 2.2.6 GOG build | AE files |
| 1.7.104 | 2.3.1 | All in One v13 or newer |

VR is not supported.

## Install

Requirements:

1. [SKSE64](https://skse.silverlock.org) matching your game version
2. [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
3. Latest Microsoft Visual C++ Redistributable (x64)

Install `PushTheDoor-x.y.z.zip` with Mod Organizer 2 or Vortex, then start the game through SKSE. To install manually, copy the `SKSE` folder into the game's `Data` folder.

If you used an earlier test build, delete `AdaptiveDoors.dll` / `SmartDoorDirection.dll` and their INI files first. Two copies must not run together.

**Uninstall:** remove the mod. No save cleaning is needed. A door that was open in the reversed direction returns to its vanilla direction.

## Settings

`Data\SKSE\Plugins\PushTheDoor.ini`. Restart the game after editing.

| Setting | Default | Meaning |
|---|---|---|
| `bEnabled` | 1 | Doors swing away from whoever opens them |
| `bAffectNPCs` | 1 | Also for doors opened by NPCs |
| `bAffectLoadDoors` | 0 | Also for loading screen doors (experimental) |
| `bAutoOpen` | 0 | Doors open when someone walks toward them |
| `bAutoOpenNPCs` | 1 | NPCs trigger auto open (near the player only) |
| `bAutoOpenWhileSneaking` | 0 | Auto open while you sneak |
| `iAutoOpenDistance` | 200 | Trigger distance, 100 to 400 |
| `bUnstuckNPCs` | 1 | Free NPCs stuck on an open door |

### Exclusions

Excluded doors keep their vanilla direction and are never auto opened. Set these in the `[Exclusions]` section.

| Setting | Default | Meaning |
|---|---|---|
| `sExcludeKeywords` | cabinet, cupboard, wardrobe, armoire, dresser, hutch, showcase, display case | Matched against name, model path and editor ID |
| `sIncludeKeywords` | empty | Always push these, overriding keywords, size and navmesh |
| `sExcludeForms` | empty | `Plugin.esp\|0x1234`, comma separated; the reference or its base door |
| `iMinDoorHeight` | 96 | Lower doors are treated as furniture, 0 = off |
| `bRequireNavmeshLink` | 0 | Experimental: only push doors linked to the navmesh |
| `bLogDoors` | 0 | Log each activated door and the decision |

If a door is still pushed, set `bLogDoors=1`, activate it, and copy its `form=` value from the log into `sExcludeForms`.

### Obstacles and pulled doors

| Setting (`[Obstacles]`) | Default | Meaning |
|---|---|---|
| `bPreventBlockedPush` | 1 | Pull instead of pushing into objects, clutter or rising ground |
| `iMaxGroundRise` | 20 | Height above the doorway floor that counts as an obstacle (4 to 80) |
| `bNoCollisionWhilePulling` | 1 | No door collision while it opens toward you |

Before a door moves, short rays are cast along its path on both sides. If the push side is blocked and the pull side is clear, the door is pulled. If both are blocked, it keeps its vanilla direction. Very small or thin objects can fall between the rays. Both options need `bEnabled=1`.

While a door is pulled, its moving part does not collide until the animation has finished and nobody is standing in it (10 seconds at most). The frame stays solid. This applies to opening, not closing.

### About stuck NPCs

An open door can cover the only path an NPC has. If an NPC next to an open door keeps trying to move but stays in the same spot for about 2 seconds, the moving part of that door stops colliding. Collision returns after at least 4 seconds once the doorway is clear, after 20 seconds at most, or when the door closes. The frame stays solid. During that time the player can also walk through that door leaf. Only doors within 3000 units of the player are checked.

### About auto open

It only opens unlocked swinging doors. It skips locked, loading screen, sliding, hidden, automatic and activation-blocked doors. It does not close doors. After you close a door by hand, it will not reopen until you step away.

Opening is a normal activation, so scripts attached to a door (quest or trap doors) run as if you had opened it yourself.

## Build from source

### Tools

- Visual Studio 2026 with **Desktop development with C++** (MSVC v145, Windows 11 SDK, C++ CMake tools, vcpkg). CMake 4.2 or newer is required.
- Git for Windows

### Steps

Open **Developer PowerShell for VS 2026**:

```powershell
cd C:\dev
git clone --recurse-submodules https://github.com/HaidarYusuf-001/Smart-Door-Direction-SKSE.git PushTheDoor
cd PushTheDoor
cmake --preset vs2026
cmake --build --preset release
ctest --preset release
powershell -ExecutionPolicy Bypass -File .\package.ps1
```

Output: `build\Release\PushTheDoor.dll` and `PushTheDoor-0.5.1.zip`. The first build takes a while because dependencies are compiled.

If `$env:VCPKG_ROOT` is empty:

```powershell
git clone https://github.com/microsoft/vcpkg C:\dev\vcpkg
C:\dev\vcpkg\bootstrap-vcpkg.bat
$env:VCPKG_ROOT = "C:\dev\vcpkg"
```

| Problem | Fix |
|---|---|
| `extern/CommonLibSSE-NG` is empty | `git submodule update --init` |
| Generator `Visual Studio 18 2026` unknown | Use the VS 2026 developer shell (CMake 4.2+) |
| `vcpkg.cmake` not found | Set `VCPKG_ROOT` |
| Stale configuration | Delete the `build` folder |

## Test checklist

The log is at `Documents\My Games\Skyrim Special Edition\SKSE\PushTheDoor.log` (GOG: `Skyrim Special Edition GOG`).

- [ ] Doors swing away from both sides, including double doors
- [ ] Collision matches the visible door, and you are not pushed or stuck
- [ ] Closing has no visual jump
- [ ] NPCs open doors from both sides
- [ ] Save with a reversed door open, load it, and also load it after restarting the game
- [ ] Cabinets and wardrobes (e.g. Legacy of the Dragonborn Safehouse) open as in vanilla, also with auto open on
- [ ] Trapdoors, handles, gates and levers behave normally
- [ ] Removing the mod leaves the save working
- [ ] With a crate or table behind a door, it is pulled instead of pushed
- [ ] With nothing behind it, including near walls and frames, it is still pushed
- [ ] A pulled door does not shove you, and is solid again afterwards
- [ ] An NPC blocked by an open door walks through after a few seconds, and the log says "collision off"
- [ ] The door is solid again afterwards
- [ ] Auto open: walking toward a door opens it once; walking past does not
- [ ] Auto open: closing a door by hand does not reopen it immediately
- [ ] Auto open: locked and loading screen doors are ignored

## Compatibility

Meshes and records are not edited, and hooks call the original functions. Doors without a standard `Open` animation are left vanilla. Mods that take over door movement (for example physics doors) may conflict.

## License

GPL-3.0 with the modding exception in `EXCEPTIONS.md`. Built with [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG).
