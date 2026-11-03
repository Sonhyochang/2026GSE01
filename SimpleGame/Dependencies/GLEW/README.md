# GLEW source dependency

Official GLEW 2.2.0 source release: https://github.com/nigels-com/glew/releases/tag/glew-2.2.0

The original source, matching generated headers and LICENSE.txt are under 2.2.0/.
GLEW.props compiles src/glew.c into the application with GLEW_STATIC and GLEW_NO_GLU.
The existing Dependencies/glew.h include forwards to the matching vendored header.
No glew32.lib/glew32s.lib or glew32.dll is used. This avoids the legacy static libraries' LIBCMT runtime directive.
The source inherits the application's architecture and CRT in Debug/Release, Win32/x64.
The upstream distribution is preserved; its standalone utility executables are not required by this project.
