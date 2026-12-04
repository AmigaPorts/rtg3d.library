# rtg3d.library

A 68k AmigaOS library that binds a Picasso96 drawable to its 3D card provider.
Card drivers can fetch this project's SFD and headers with `CPMGetPackage(rtg3d.library)` and link the `rtg3d` CMake target.
See the [Picasso96 card template](https://github.com/AmigaPorts/p96-card-template) for the provider contract and an example.
Intel and NVIDIA production adapters are in development.

Build with the `amigadev/crosstools:m68k-amigaos` image.

```sh
cmake -S . -B build -DM68K_CRT=custom -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/install"
cmake --build build
cmake --install build
```

The optional `RTG3DRegistryTest` target checks provider lookup and lifetime on a Picasso96 public screen.
