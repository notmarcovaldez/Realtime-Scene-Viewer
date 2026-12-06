# Realtime-Scene-Viewer
Group project for GDPARCM (Parallel and distributed computing) at De La Salle University. 

C++/OpenGL Scene Viewer used for streaming 3D scenes over the network and loads them onto multiple threads without dropping any frames.

## Requirements
- Windows 10 or 11 (64 bit)
- Visual Studio 2022 with the Desktop development with C++ workload
- GPU with OpenGL 3.3 support

All dependencies are included in the repo.

## Building
1. Open `Realtime-Scene-Viewer.sln` in Visual Studio 2022
2. Set the configuration to Debug or Release and the platform to x64
3. Build the solution (Ctrl+Shift+B)

## Running
1. Right click the solution in Solution Explorer and pick Configure Startup Projects
2. Pick Multiple startup projects
3. Set the Action of SceneServer and RealtimeSceneViewer to Start, with SceneServer on top
4. Click OK
5. Click Start in the toolbar

Models are loaded before the window opens. Debug is slower to load than Release. Errors are printed in the console.

## Project structure
```
RealtimeSceneViewer/
  Include/RSV/      headers
  Source/RSV/       source files
  Assets/Shaders/   shaders
  Assets/Models/    obj models
Vendor/             glad, tinyobjloader
Bin/                build output
Intermediate/       object files
```

## Libraries
- [GLAD](https://glad.dav1d.de) (OpenGL 3.3 core)
- Win32 and WGL from the Windows SDK for the window and OpenGL context
- [Tiny OBJ Loader v2.0.0rc13](https://github.com/tinyobjloader/tinyobjloader), license in `Vendor/tinyobjloader/LICENSE`

## Model credits

### Stanford Bunny
| Author | Downloaded from | License |
|---|---|---|
| [Stanford 3D Scanning Repository](http://graphics.stanford.edu/data/3Dscanrep/) | [common-3d-test-models](https://github.com/alecjacobson/common-3d-test-models/tree/8a4f8642acaf43f9cd7b67858a1502e1055ef202) | Not stated |

### Lucy
| Author | Downloaded from | License |
|---|---|---|
| [Stanford 3D Scanning Repository](http://graphics.stanford.edu/data/3Dscanrep/) | [common-3d-test-models](https://github.com/alecjacobson/common-3d-test-models/tree/8a4f8642acaf43f9cd7b67858a1502e1055ef202) | Not stated |

### Utah Teapot
| Author | Downloaded from | License |
|---|---|---|
| Martin Newell | [common-3d-test-models](https://github.com/alecjacobson/common-3d-test-models/tree/8a4f8642acaf43f9cd7b67858a1502e1055ef202) | Not stated |

### Simple Cat
| Author | Downloaded from | License |
|---|---|---|
| Drummyfish | [OpenGameArt](https://opengameart.org/node/97758) | CC0 |

### Dog Low Poly
| Author | Downloaded from | License |
|---|---|---|
| crownjoshua | [OpenGameArt](https://opengameart.org/content/dog-low-poly-rigged) | CC0 |

Models are used for non-commercial school coursework only.

---

This README was written and organized with the help of AI.
