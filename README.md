<img align="left" src="Development/Images/Logo.png" width="100px"/>
<h1>Flax Engine</h1>
<a href="https://marketplace.visualstudio.com/items?itemName=Flax.FlaxVS"><img src="https://img.shields.io/badge/vs-extension-green.svg"/></a>
<a href="https://flaxengine.com/discord"><img src="https://discordapp.com/api/guilds/437989205315158016/widget.png"/></a>

Flax Engine is a high quality modern 3D game engine written in C++ and C#.
From stunning graphics to powerful scripts, it's designed for fast workflow with many ready-to-use features waiting for you right now. To learn more see the website ([www.flaxengine.com](https://flaxengine.com)).

This repository contains full source code of the Flax Engine (excluding NDA-protected platforms support). Documentation source is also available in a separate repository. Anyone is welcome to contribute or use the modified source in Flax-based games.

# Development

* [Homepage](https://flaxengine.com)
* [Dev Blog](https://flaxengine.com/blog)
* [Documentation](https://docs.flaxengine.com)
* [Forum](https://forum.flaxengine.com)
* [Roadmap](https://trello.com/b/NQjLXRCP/flax-roadmap)

# Screenshots

![pbr-rendering](Development/Images/flax-pic-2.jpg "PBR Rendering and Global Illumination")
![rendering](Development/Images/flax-pic-1.jpg "Rendering")
![performance](Development/Images/flax-pic-3.jpg "High Performance")

# Getting started

Follow the instructions below to compile and run the engine from source.

## Windows

* Install Visual Studio 2026 or newer
* Install Windows 10 SDK or newer (via Visual Studio Installer)
* Install Microsoft Visual C++ 2015 v140 toolset or newer (via Visual Studio Installer)
* Install .NET 10 SDK (or newer) for **Windows x64** (via Visual Studio Installer or [from web](https://dotnet.microsoft.com/en-us/download/dotnet/10.0))
* Install Git with LFS
* Clone repo (with LFS)
* Run **GenerateProjectFiles.bat**
* Open `Flax.slnx` and set solution configuration to **Editor.Development** and solution platform to **Win64**
* Set Flax (C++) or FlaxEngine (C#) as startup project
* Compile Flax project (hit F7 or CTRL+Shift+B)
* Optionally set Debug Type to **Managed Only (.NET Core)** to debug C#-only, or **Mixed (.NET Core)** to debug both C++ and C#
* Run Flax (hit F5 key)

## Linux

* Install Visual Studio Code
* Install .NET 10 SDK (or newer) ([https://dotnet.microsoft.com/en-us/download/dotnet/10.0](https://dotnet.microsoft.com/en-us/download/dotnet/10.0))
  * Ubuntu: `sudo apt install dotnet-sdk-10.0`
  * Fedora: `sudo dnf install dotnet-sdk-10.0`
  * Arch: `sudo pacman -S dotnet-sdk-10.0 dotnet-runtime-10.0 dotnet-targeting-pack-10.0 dotnet-host`
* Install Vulkan SDK ([https://vulkan.lunarg.com/](https://vulkan.lunarg.com/))
  * Ubuntu: `sudo apt install vulkan-sdk` (deprecated, follow official docs)
  * Fedora: `sudo dnf install vulkan-headers vulkan-tools vulkan-validation-layers`
  * Arch: `sudo pacman -S vulkan-headers vulkan-tools vulkan-validation-layers`
* Install Git with LFS
  * Ubuntu: `sudo apt-get install git git-lfs`
  * Arch: `sudo pacman -S git git-lfs`
  * `git-lfs install`
* Install the required packages:
  * Ubuntu: `sudo apt-get install libx11-dev libxcursor-dev libxinerama-dev zlib1g-dev`
  * Fedora: `sudo dnf install libX11-devel libXcursor-devel  libXinerama-devel ghc-zlib-devel`
  * Arch: `sudo pacman -S base-devel libx11 libxcursor libxinerama zlib`
* Install Clang compiler (version 14 or later):
  * Ubuntu: `sudo apt-get install clang lldb lld`
  * Fedora: `sudo dnf install clang llvm lldb lld`
  * Arch: `sudo pacman -S clang lldb lld`
* Clone the repository (with LFS)
  * git-lfs clone https://github.com/FlaxEngine/FlaxEngine.git
* Run `./GenerateProjectFiles.sh`
* Open workspace with Visual Code
* Build and run (configuration and task named `Flax|Editor.Linux.Development|x64`)

## Mac

* Install XCode 16.4 (or newer)
* Install .NET 10 SDK (or newer) ([https://dotnet.microsoft.com/en-us/download/dotnet/10.0](https://dotnet.microsoft.com/en-us/download/dotnet/10.0))
* Install Vulkan SDK ([https://vulkan.lunarg.com/](https://vulkan.lunarg.com/))
* Clone repo (with LFS)
* Run `GenerateProjectFiles.command`
* Open workspace with XCode or Visual Studio Code
* Build and run (configuration `Editor.Mac.Development`)

## Git LFS uploads from a fork

This repository inherits an upstream LFS download URL in `.lfsconfig`. Contributors who cannot upload to that server can configure their own fork as the upload destination, while retaining upstream downloads:

```powershell
git config --local remote.origin.lfspushurl https://github.com/YOUR-ACCOUNT/YOUR-FORK.git/info/lfs
git lfs push --dry-run origin HEAD
```

Use the URL of the repository selected by `git remote get-url origin`. This local setting is not committed and uses your normal GitHub authentication. The dry run does not upload objects or push commits.

## Texture masks and procedural texture baking

The Toolbox includes **Texture Painting** alongside the placement, terrain and existing painting tools. Select a model, choose its material slot and UV channel, then enter the name of a public Texture parameter in that material (for example `Mask`). Select an existing texture or leave it empty for a new mask, and press **Start / change paint target**. Paint with LMB; hold Ctrl to erase. Brush radius is in world centimetres. Channels are independent, with fill, stroke undo/redo and explicit Save/Discard actions.

Painting authors LOD 0 using UVs in the 0–1 tile. Shared or mirrored UVs share texels; other LODs should use compatible UV layouts. Preview changes are local to the selected object and are restored when leaving the tool or serializing the scene. Saving a new mask also creates a material instance for that object; editing an existing mask updates that shared texture asset. Masks use linear RGBA8 data and generated mipmaps.

In the material graph, add **Texture → Texture Baker**. Connect scalar values to R/G/B/A to pack procedural masks such as AO, metallic or roughness. Set a resolution and select **Flat (no UV)**, or select an object and choose UV 0–3. Press **Bake RGBA texture** to select a new output path or replace the assigned texture. The bake evaluates material inputs without scene lighting or tone mapping. Once a target image is assigned, the node's RGBA output samples that baked image. Compilation uses a separate temporary material; the authoring graph remains procedural.

## Troubleshooting

* `Could not execute because the specified command or file was not found.`

Restart PC - ensure DotNet is added to PATH for command line tools execution.

* `Microsoft.NET.TargetFrameworkInference.targets(141,5): error NETSDK1045: The current .NET SDK does not support targeting .NET 10.0.  Either target .NET 5.0 or lower, or use a version of the .NET SDK that supports .NET 10.0`

Use Visual Studio 2026 (or newer), old Visual Studio versions are not supported by .NET SDK 10.

* `Building for Windows without Vulkan rendering backend (Vulkan SDK is missing)`

Install the Vulkan SDK then set an environment variable to provide the path to the SDK prior to running GenerateProjectFiles.bat: `set VULKAN_SDK=%sdk_path%`.

* `The NuGetSdkResolver did not resolve this SDK` / `Could not resolve SDK "Microsoft.NET.Sdk"`

Install `.NET SDK` 10, `NuGet package manager` and `NuGet targets and build tasks` in Visual Studio components.

## Workspace directory

- **Binaries/** - executable files
  - **Editor/** - Flax Editor binaries
  - **Tools/** - tools binaries
- **Cache/** - local data cache folder used by the engine and tools
  - **Intermediate/** - intermediate files and cache for engine build
    - ***ProjectName*/** - per-project build cache data
    - **Deps/** - Flax.Build dependencies building cache
  - **Projects/** - project files location
- **Content/** - assets and binary files used by the engine and editor
- **Development/** - engine development files
  - **Scripts/** - utility scripts
- **Source/** - source code location
  - **Editor/** - Flax Editor source code
  - **Engine/** - Flax Engine source code
  - **Platforms/** - per-platform sources and dependency files
    - **DotNet/** - C# dependencies
    - **Editor/** - Flax Editor binaries
    - ***PlatformName*/** - per-platform files
      - **Binaries/** - per-platform binaries
        - **Game/** - Flax Game binaries
        - **ThirdParty/** - prebuilt 3rd Party binaries
  - **Shaders/** - shaders source code
  - **ThirdParty/** - 3rd Party source code
  - **Tools/** - development tools source code

# Licensing and Contributions

Using Flax source code is strictly governed by the Flax Engine End User License Agreement. If you don't agree to those terms, as amended from time to time, you are not permitted to access or use Flax Engine.

We welcome any contributions to Flax Engine development through pull requests on GitHub. Most of our active development is in the master branch, so we prefer to take pull requests there (particularly for new features). We try to make sure that all new code adheres to the Flax coding standards. All contributions are governed by the terms of the [EULA](https://flaxengine.com/licensing/).

## SAST Tools

[PVS-Studio](https://pvs-studio.com/en/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source) - static analyzer for C, C++, C#, and Java code.

### Shader-driven point and spot lights

Select **Light** on the graph's output node and connect **Emission** (or an emission-only Mix/Add Shader graph) to **Surface**, save the material, and assign it to a point or spot light's **Light Shader** field. Light colour and brightness multiply the shader's emitted radiance unless the graph explicitly reads that property through Light Info; it is then applied by the graph once. Attenuation and optional IES remain applied by the lighting pass. V2 deferred lighting, transparent/forward materials, lit shader nodes and volumetric scattering share the same directional profile.

The renderer bakes each unique material or material instance into a shared 256×128 HDR angular texture on the GPU. Light Info can read the source light's Color, Power and world Position directly in Light Output graphs. Such profiles are cached per light, and only changes to properties actually read by the graph invalidate them. Colour and Power use Flax light units; Position uses world centimetres. Unbound material previews use a white light with Power 1 at the origin. Unchanged profiles reuse the texture; parameter edits, shader/base-material reloads and referenced asset reloads invalidate it. Unused profiles expire after 120 frames. Texture Coordinate **UV** spans the full sphere (U: azimuth, V: polar angle). Geometry Position is the unit outgoing direction in light-local coordinates; Normal points back toward the source. Rotating a light rotates the distribution without rebaking it.

This is a cached angular emission shader: time is fixed at zero during baking, and scene lighting/BRDF closures are not valid light outputs. For externally updated GPU buffers or procedural GPU texture contents, call `RefreshLightShader()` on the light after the update. Light Shader currently applies to point and spot lights; it does not change directional/sky-light authoring or the surface-atlas/GI capture lighting path.

### Material, World and Light output

Each material graph has one output node. Its selector chooses **Material**, **World** or **Light**. Connected pins determine the compiled outputs; there are no Target or Is Active Output controls. Switching modes retains incompatible connections for switching back, but excludes them from compilation. Older World/Light output nodes migrate to this selector when loaded.

For global volumetrics, select **World**, connect a volume shader to **Volume**, and assign the material to the render pipeline's **World Material**. VolumetricStage evaluates it without a fog actor, mesh or SDF. Density can use Geometry Position (world centimetres), including height-based fog. Camera far plane, the stage's Volume Distance and the Fog view flag constrain rendering. World Surface compiles, but this field currently only connects Volume; sky/environment authoring is separate.

**Wireframe** evaluates actual triangle edges, with antialiasing and pixel or world-space width. It requires geometry shaders and a mesh surface pixel shader. **Tangent** supplies the authored UV tangent (empty name, UVMap or UV0), derivative tangents for UV1-UV3, or radial X/Y/Z directions. Arbitrary named UV layers are diagnosed until the renderer provides that mapping.

### Scene Time material input

Scene Time provides editor preview **Seconds** while editing, scaled game Seconds during play, and a continuous **Frame** value. Frame is Seconds multiplied by the pipeline's **Scene Frame Rate** (default 60), starting at zero. It is independent of the actual rendering FPS. During play, pausing the game or setting time scale to zero stops both outputs. Outside play mode, the editor preview clock keeps materials animated in scene views, material/node previews and Light Output profiles. A renderer may override ScaledTime and SceneFrameRate in material bind parameters for timeline previews or offline samples.

Light Output graphs that read Scene Time refresh their cached profiles when the active scene clock changes, at most once per rendered frame per profile. Static light graphs retain their cache. Explicitly baking a time-dependent material captures its current time sample.

### Color Ramp editor

Color Ramp has an inline gradient and stop handles. Click the gradient to add a sampled stop, drag a handle to move it, and double-click a handle or click its colour swatch to open the colour picker. Position and Alpha accept exact numeric values. The stop index selects overlapping handles. Add/remove, Flip and Reset edit the stop collection; the editor keeps two to 32 stops. RGB/HSV/HSL, interpolation and hue controls update the gradient preview. Dragging previews locally and commits one undoable graph edit on release; Escape cancels the drag.

### Material node catalogue

Material add/search menus expose the Blender node library and the renderer extensions (execution/temps, Script, buffer reads, Texture Baker, Unlit and Volume Boundary). Legacy Flax definitions remain hidden for loading and editing existing graphs. Their menu flags are cloned per material catalogue, so other graph editors retain their own nodes. Texture asset drops create Image Texture nodes; parameter authoring uses Attribute.
