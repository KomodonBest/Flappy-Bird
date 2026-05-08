# Flappy Bird! 

## What is this?
this is a port of the original flappy bird game into C++ it. I added some things that are physics 

## How to run?
Install MinGW-w64 and make sure g++ is in your path after that download SFML for MinGW then clone this repo with:
```
git clone https://github.com/KomodonBest/Flappy-Bird.git
cd Flappy-Bird
```

after that compile the game with
```
g++ main.cpp -o flappybird ^
-I C:\SFML\include ^
-L C:\SFML\lib ^
-lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
```
(Note: if you are on Linux or macOS remove the ^ and use \ or a single line)

Now this process is ONLY for Windows
from C:\SFML\bin copy the next DLLs
```
sfml-graphics-2.dll
sfml-window-2.dll
sfml-system-2.dll
sfml-audio-2.dll
```
plus openal32.dll 

Run the game with
```
./flappybird
```
Or run the executable file that is on the game folder
