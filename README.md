# SDL3 Tile-Based Platformer Prototype

This C++20 prototype runs a side-scrolling tile world with a player, enemies and projectiles. A single game loop coordinates keyboard input, simulation, animated sprites, parallax scenery and sound.

Run the commands below from a complete checkout. See [asset origins and credits](ASSETS.md).

## Gameplay preview

![Running platformer showing the player, layered forest background and tiled level](docs/previews/gameplay.png)

Frame from the separately verified preparation build.

## Controls

| Input | Action in the source |
|---|---|
| A / D | Move left / right. |
| Space (press) | Jump from idle or running. |
| J (hold) | Shoot when the weapon timer permits. |
| F11 (release) | Toggle fullscreen. |
| F12 (release) | Toggle debugging information. |
| Close window | Exit the main loop. |

These bindings were traced in the game’s event loop and player update. Capturing the running window establishes startup and rendering; it is not a test of each key.

## Getting started in the existing game checkout on Windows x64

Install Visual Studio with **Desktop development with C++**, the **MSVC v145** toolset and a Windows SDK matching the project's `10.0` target. Both x64 configurations use C++20. Install Git and the standalone vcpkg tool, then enable MSBuild integration once. These PowerShell commands assume an empty destination under your own user folder. Skip cloning and bootstrapping when using an existing vcpkg installation. [Microsoft’s MSBuild setup guide](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started-msbuild)

```powershell
$vcpkgRoot = Join-Path $HOME 'vcpkg'
git clone https://github.com/microsoft/vcpkg.git $vcpkgRoot
& "$vcpkgRoot\bootstrap-vcpkg.bat"
& "$vcpkgRoot\vcpkg.exe" integrate install
```

The manifest pins the registry baseline. Building the solution restores the following packages automatically. The first restore downloads and compiles dependencies.

| Package | Use |
|---|---|
| `sdl3` | Window, renderer, input and timing |
| `sdl3-image[png]` | Player, tile and background textures |
| `sdl3-mixer[mpg123]` | WAV effects and MP3 music |
| `glm` | Vectors and movement calculations |
| `tinyxml2` | TMX map and TSX tileset parsing |

Open a **Visual Studio Developer PowerShell** at the downloaded repository root. Run the builds in order.

```powershell
msbuild 'game#test1.slnx' /t:Build /p:Configuration=Debug /p:Platform=x64
msbuild 'game#test1.slnx' /t:Build /p:Configuration=Release /p:Platform=x64
Push-Location 'game#test1'
try { & '..\x64\Debug\game#test1.exe' } finally { Pop-Location }
```

For Release, replace `Debug` in the executable path with `Release`. The working directory must contain `resource/`. Expect a window with a tiled world and the player. Use the controls above and close the window to exit. For missing headers, check that MSBuild shows the manifest restore for `x64-windows` and that v145 is installed. If a PNG or MP3 fails, check the manifest feature and the file under `resource/`. A missing map at startup usually means the executable was launched from its output folder.

The vcpkg manifest requests SDL3, SDL3_image with PNG support, SDL3_mixer with mpg123 for MP3 decoding, GLM and tinyxml2. Launch with `game#test1/` as the working directory so the program can find `resource/`.

## Architecture

![The platformer executable and its library and asset dependencies](docs/diagrams/platformer-component-diagram.svg)

[Editable model · The platformer executable and its library and asset dependencies](docs/diagrams/platformer-component-diagram.dot)

The frame driver, simulation, collision response, drawing and resource-loading functions share `main.cpp`. The component diagram groups these functions in one runtime. SDL3 supplies windows, input and rendering. SDL3_image decodes textures, SDL3_mixer handles audio, GLM provides vectors and tinyxml2 parses the Tiled data.

## Inside a frame

1. Measure elapsed time with SDL ticks and cap the step at 0.05 s.
2. Poll events, update keyboard direction and handle discrete jump and display toggles.
3. Update game objects and projectiles. Rectangle intersections and a narrow ground sensor feed collision response and grounded state. Inactive bullet entries can be reused.
4. Draw scenery with parallax offsets, select a frame for each animated object, render the scene and present it.

## Player state

![Player states with source-level movement, jump and ground guards](docs/diagrams/player-state-diagram.svg)

[Editable model · Player states with source-level movement, jump and ground guards](docs/diagrams/player-state-diagram.dot)

### Game-object structure

![GameState owns game objects by value; each object has an ObjectType and a union payload](docs/diagrams/game-object-class-diagram.svg)

[Editable model · GameState owns game objects by value; each object has an ObjectType and a union payload](docs/diagrams/game-object-class-diagram.dot)

The game-object definitions also distinguish enemy damage/death and projectile states. The animation helper and timer support frame selection and cooldowns.

## Maps, images and audio

The loader reads its TMX map and TSX tileset. Their XML is converted to map types and instantiated as level objects. The resource object loads textures and audio, supplies them to the simulation and draw routines, and releases loaded assets at shutdown. The mixer plays music on a track and sound effects for firing and hits.

## Verification and limitations

Windows x64 compilation, startup and texture decoding were verified locally. This revision uses the first panel texture for both panel tile IDs. Four texture literals depend on case-insensitive file lookup. Closing the game window can fail during shutdown. Physical controls, listening tests and a full playthrough remain unverified.

## Author

Maa'n Harahsheh.

## License

The [MIT License](LICENSE) covers the author's implementations in `game#test1/main.cpp`, `Animation.h`, `Timer.h`, `gameobject.h` and `tmx.h` in the same directory. The grant applies to original code authored by Maa'n Harahsheh. Third-party libraries, images, artwork, audio and other externally supplied materials retain their own terms.

If you share an adaptation, a link to the [original repository](https://github.com/MaanHarahsheh/game-test1) is appreciated.
