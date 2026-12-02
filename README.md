# Christmas Market (OpenGL / GLUT)

A 3D Christmas market on a snowy evening, built from GLUT/GLU primitives:
wooden stalls, a big Christmas tree, a carousel, a Christmas pyramid, a snowman,
a sleigh with gifts, lamp posts with string lights, falling snow and a
walkable visitor. DMET B402 Computer Graphics, Assignment 2.

![Front view](screenshots/front.png)

| Side view | Top view | Follow view |
|---|---|---|
| ![](screenshots/side.png) | ![](screenshots/top.png) | ![](screenshots/follow.png) |

## Running

- **Visual Studio:** open `OpenGL3DTemplate/OpenGL3DTemplate.sln`, choose Debug | x86, press F5.
- **MSYS2 g++ + freeglut:** run `OpenGL3DTemplate/run_mingw.bat`.

## Controls

| Keys | Action |
|---|---|
| Arrow keys | Walk the visitor |
| W/S, A/D, Q/E | Move the camera (forward/back, left/right, up/down) |
| I/K, J/L | Look up/down, left/right |
| 1 / 2 / 3 / 4 | Front / side / top / follow view |
| Space | Start / stop all animations |
| R | Reset the visitor |
| H | Show / hide help |

See [OpenGL3DTemplate/ReadMe.txt](OpenGL3DTemplate/ReadMe.txt) for where each part lives in the code.
