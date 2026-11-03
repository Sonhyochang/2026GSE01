# GLFW dependency bundle

- Upstream: https://github.com/glfw/glfw/tree/3.4
- Version: 3.4 release tag, vendored original source distribution under `3.4/`.
- License: zlib/libpng-style license, original `3.4/LICENSE.md` and source notices retained.
- `GLFW.props` selects the upstream Win32 + null backend and context/time/thread/module files.
- The application compiles these C sources into its executable in all four VS configurations.
- No prebuilt GLFW binaries, DLL deployment, CMake install, package manager or download is needed to build the solution.
- GLEW 2.2.0 is also built from vendored sources via `../GLEW/GLEW.props`; no prebuilt GLEW library is linked.
- GLFW source optimization is enabled in Debug and Release; CRT selection follows the consuming project.
- Requires the existing Windows/MSVC v143 + Windows SDK environment. The renderer and monitoring are Windows-specific; this does not make the game a Linux/macOS application.
- Original upstream CMake build files are included for rebuilding GLFW separately if desired, but the game uses GLFW.props.

See `doc/GLFW_MIGRATION.md` at repository root for controls, pacing and performance comparison.
