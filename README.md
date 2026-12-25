# AssaultCube Internal

Internal mod menu for [AssaultCube](https://assault.cubers.net) 1.3.0.2 on Linux. Just a study project.

![menu](data/menu.png)

`INSERT` opens the menu.

## Build

```sh
sudo dnf install git cmake ninja-build gcc-c++ 'pkgconfig(sdl2)' 'pkgconfig(gl)'
cmake -B build -G Ninja
cmake --build build
./build/ac-internal /path/to/assaultcube.sh
```

Uses [Dear ImGui](https://github.com/ocornut/imgui).
