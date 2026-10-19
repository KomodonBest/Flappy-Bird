# Flappy Bird

## What is this?
This is a port of the original Flappy Bird game to C++. I added some physics and small enhancements to the original gameplay.

## Prerequisites
- MinGW-w64 (on Windows) or a C++ compiler on Linux/macOS (g++)
- SFML (Simple and Fast Multimedia Library). Install the SFML development package matching your compiler (MinGW-w64 on Windows or system packages on Linux/macOS).

## How to get the code
Clone the repository:
```
git clone https://github.com/KomodonBest/Flappy-Bird.git
cd Flappy-Bird
```

## How to build

Windows (MinGW, single-line example)
```
g++ main.cpp -o flappybird -I "C:\SFML\include" -L "C:\SFML\lib" -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
```

Windows (cmd multiline using caret ^ at the end of each line)
```
g++ main.cpp -o flappybird ^
  -I "C:\SFML\include" ^
  -L "C:\SFML\lib" ^
  -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
```

PowerShell multiline uses the backtick ` as the continuation character:
```
g++ main.cpp -o flappybird `
  -I "C:\SFML\include" `
  -L "C:\SFML\lib" `
  -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
```

Linux / macOS (single-line)
```
g++ main.cpp -o flappybird -I /usr/include -L /usr/lib -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
```

Linux / macOS (multiline using backslash)
```
g++ main.cpp -o flappybird \
  -I /usr/include \
  -L /usr/lib \
  -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
```

Tip: On Linux/macOS, you can often use pkg-config:
```
g++ main.cpp -o flappybird $(pkg-config --cflags --libs sfml-all)
```

Notes:
- Adjust include/library paths to match your SFML installation.
- For MinGW on Windows, link against the correct SFML libraries for your build (static vs. dynamic). The example above assumes the usual dynamic SFML setup.

## Windows DLLs
If you built or linked dynamically on Windows, copy the required SFML DLLs from `C:\SFML\bin` (or your SFML installation's bin folder) into the same folder as the executable. Common DLLs (names may vary slightly by version):
- sfml-graphics-2.dll
- sfml-window-2.dll
- sfml-system-2.dll
- sfml-audio-2.dll
Also copy `openal32.dll` if your build depends on it.

## Run
Run the game:
```
./flappybird
```
Or double-click the executable in your file manager.

## Other suggestions (optional)
- Add a Controls section explaining how to play (key bindings).
- Add a LICENSE file if you want to define reuse terms.
- Consider adding a Makefile or a small build script for each platform to simplify building.
