<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Build or relink Ginny

Start at the root of the exact corresponding source archive linked in
SOURCE.txt or on the release page. Old ZIPs also include Source/ayaori-ginny/.
Use a fresh build directory per
configuration. The tarball or ZIP of a Git repository alone does not
contain the built plug-in.

## Desktop build

Install CMake 3.20+, a C11/C++20 toolchain and a compatible Qt 6.8
development kit (Core, Gui, Widgets, Test, and qjpeg to convert the original
panel at build time). Match Studio's architecture and Qt runtime. The native
workflow uses Qt 6.8.3, Visual Studio 2022 x64 on Windows and GCC on Linux.
On Windows use a Developer PowerShell, add `-A x64` to configure and put
the matching Qt `bin` on PATH for the build tools and tests.

Set `CMAKE_PREFIX_PATH` to the Qt installation if not discovered, or pass
`-DCMAKE_PREFIX_PATH=/absolute/path/to/Qt` to configure. Then:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DGINNY_EDITOR=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The output is `build/Ginny.ayplug/` or `build/Release/Ginny.ayplug/`
under a multi-configuration generator. Keep it intact. `GinnyFactory`
and `GinnyPlate` are build tools, not runtime dependencies. Studio provides
Qt and the audio host. The plug-in directory contains:

- the processor and `manifest.json`, with the external processor hash
  written beside the directory;
- a companion module, its `editor.json` descriptor and
  `resources/Ginny.glb`, a textured panel with the original artwork;
- fourteen `Presets/*.aypreset` files, notices and redistribution terms.

The processor can also be built without any GUI toolkit:

```sh
cmake -S . -B build-core -DCMAKE_BUILD_TYPE=Release -DGINNY_EDITOR=OFF
cmake --build build-core --config Release
ctest --test-dir build-core -C Release --output-on-failure
```

Use a new directory, **not** a previous desktop output directory. This
configuration is for processing or a generic host UI, without the companion.

## Replacing the chip library

Nuked OPN2 is compiled into the modules, not loaded from a system library.
Its source retains the upstream LGPL-2.1-or-later grant. For this
combination we select LGPLv3 and provide the replacement/relink route of
[LGPLv3 §4(d)(0)](LICENSES/LGPL-3.0-only.txt). See [NOTICE](NOTICE) for
source revisions, local changes, checksums and the separate PSG terms.

1. Edit or replace `third_party/nuked-opn2/ym3438.c` and its matching header.
   Retain the C interface used by `src/chips.hpp` and `src/ginny.hpp`, or
   adapt those callers to your changes. The PSG code is independent under
   `third_party/nuked-psg/`.
2. Run the configure and build commands above in a clean output directory.
   They recompile and relink against your modified library. Reference
   waveform tests may intentionally differ if you change the signal.
3. Review the build, then reapprove **your own** processor and editor
   hashes in Studio. New binary pins are generated automatically; do not
   reuse another build's trust record. A matching hash by itself is not a
   signature or proof of trust.

No signing key, network service, separate native-sdk checkout or
pre-existing plug-in is required. We permit modification, recombination
and relinking with an altered library, and reverse engineering for
debugging these modifications.

## Matching sources

For redistribution, keep LICENSE, LICENSES, NOTICE and this file together
with the matching source under `Source/ayaori-ginny/`: both chip cores,
`src/`, the GPL editor, `Resources/`, factory generator, test helpers,
headers, CMake files and build scripts. The included SDK subset is copied
from the revision in NOTICE. Its Git tree hash is recorded in BUILD.json.
The original terms for each component remain in effect. Qt is dynamically
linked; no Qt binaries are packaged here.

The automated build uses the vendored SDK by default. To try an installed
SDK with the same helper and header interfaces, configure with
`-DAyaoriSDK_DIR=/absolute/path/to/lib/cmake/AyaoriSDK`. Distribute its
matching sources if you substitute those files in your own binaries.
