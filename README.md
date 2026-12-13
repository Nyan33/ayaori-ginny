<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Ginny

Write for the six-channel OPN2 and the three square voices plus noise of
the console PSG in one Ayaori **AyPlug ABI 1** instrument. This is native
audio code, not a VST, ROM player or soundfont. No game assets are bundled.

![Ginny Qt editor with Glass arpeggio and operator 3 on FM 1](docs/images/ginny-operators.webp)

*Running Qt editor · Linux x86-64, offscreen capture. The loaded Ginny
module has Glass arpeggio on FM 1, with its third operator selected.*

## Downloads

Get **Ginny 1.0.0** from [GitHub Releases](https://github.com/Nyan33/ayaori-ginny/releases).
Choose `Ginny-1.0.0-windows-x86_64.ayplug.zip` or
`Ginny-1.0.0-linux-x86_64.ayplug.zip`. GitHub accepts files, so the existing
**Ginny.ayplug directory** is distributed inside a ZIP, not replaced by a
new plug-in format. Unzip it and keep the whole directory intact.

Each platform ZIP contains the module, manifest, SHA-256 trust pin,
`BUILD.json`, matching plug-in and pinned SDK source, and license notices.
Use an ABI 1 host.
This is **not VST2/VST3**. No new double-click installer or in-app import is
claimed. Linux builds target Ubuntu 24.04 or compatible newer x86-64 systems.
Checksums detect corruption; they are not independent signatures.

[Build plug-in packages](https://github.com/Nyan33/ayaori-ginny/actions/workflows/build.yml)
builds/tests both platforms on main and PRs. A version-tag push publishes
a Release only after both jobs pass: assets are validated, uploaded to a
draft and downloaded again to verify their hashes before publication.
Old version tags are never moved. Ordinary CI artifacts expire after 30 days;
Release assets are the intended downloads.

## Start playing

Use Ayaori's `experiment/native-plugin-sdk` checkout containing `native/`,
CMake 3.20+, a C11 compiler and C++20. No network or Qt is needed for DSP.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DAYAORI_SDK=/absolute/path/to/ayaori/native
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Output: `build/Ginny.ayplug/` and its build pin. Open the **trusted local
build** in `ay-studio` with an absolute directory and expected binary hash.
See Ayaori's `native/README.md` for host and demo commands. The preset
slot selects a **patch for the active channel**.

| MIDI | Button | Cartridge | Behaviour |
|---|---|---|---|
| 1–5 | FM 1…5 | 1–6 | Pure carrier, Rubber bass, Chime stack, Voltage brass, Glass arpeggio or Night organ. |
| 6 | FM 6 / DAC | 1–8 | A sixth normal FM lane, **or** DAC kick / roll. Not an extra seventh FM voice. |
| 7–9 | PSG 1…3 | 9–10 | Square lead or Octave pulse. Three independent 10-bit divider timers. |
| 10 | Noise | 11–12 | White hiss or metal ring. The fourth noise clock setting follows PSG 3. |

Try **FM 1 → Glass arpeggio → Operators**. Each of the four physical
operators exposes its ratio (0 maps to 0.5×), detune, attenuation, attack,
decay, sustain rate and level, release, key scaling, AM and SSG-EG fields.
The key mask uses bits 1 / 2 / 4 / 8. Choose a hardware algorithm 0–7,
feedback 0–7 and left/both/right output routing. The **Clock** tab selects
region, output revision and shared LFO; AM and pitch depths are per channel.
**Steps** edits pitch, level and feedback without retriggering the gate.

For PCM, choose the sixth lane and insert **DAC · kick** or switch Channel 6
to DAC. Load 1–65536 bytes of unsigned 8-bit mono raw PCM, centred at 128.
The selected PCM Hz is the MIDI 60 rate, transposed by key and capped at
24 kHz. Pick Once or Repeat. The sample is stored inside the host preset.
Choosing an FM patch restores the shared lane. The original factory drum is
generated in source.

![Ginny Qt editor showing eight Glass arpeggio steps](docs/images/ginny-steps.webp)

*Running Qt editor · Steps. Pitch moves through eight offsets at 16 steps/s;
the feedback row inherits the FM patch setting.*

## Signal and limits

- NTSC / PAL master clock 53,693,175 / 53,203,424 Hz. OPN2 input is master/7.
  Six FM clocks per internal tick; one register slot scan spans 24 ticks.
  The wrapper serialises address and data, waits for the busy period, and
  integrates a rolling 24-slot output before host-rate resampling. Glides
  use a 1 kHz driver tick, not simultaneous register writes. The bounded
  command queue reports AY_BUSY rather than silently dropping an overflow.
- Discrete YM2612 and integrated YM3438 mode are per instance. The vendored
  core models operators, algorithms, envelopes, LFO and timers. Use raw
  AY_WRITE for direct port-register data, including timer and channel-3
  modes: $021…$0B6, $130…$1B6, and $200 for a PSG serial byte. The driver
  does not add a CSM or four-operator split keyboard. Do not interleave
  raw streams with cached musical controls.
- PSG input is master/15. Tone frequency is input/(32·max(1,divider)).
  The model has 2 dB steps, a 16-bit LFSR with periodic and white feedback,
  three fixed noise periods and the tone-3-derived period. The low-pass
  and DC removal stages approximate a console output; they are not a
  measured revision-specific analogue circuit. CD and 32X are out of scope.
- Tests compare both OPN2 revisions against deterministic original-upstream
  register-trace fingerprints, exercise all eight algorithms, hardware
  timers, stereo, LFO, sample replacement, PSG feedback and real package
  audio. This is a **software reference**, not a hardware recording or an
  assertion of analogue identity.

## Sound core

[NOTICE](NOTICE) records the pinned [Nuked OPN2](https://github.com/nukeykt/Nuked-OPN2/tree/335747d78cb0abbc3b55b004e62dad9763140115)
source, modifications and upstream hashes. See the [rebuild
instructions](RELINK.md). No console manufacturer sponsors this project.

## License map

The [root LICENSE](LICENSE) is **AGPL-3.0-only**, not a blanket change to
everything shipped together. The full texts are in [LICENSES](LICENSES/).

| Material | Terms |
|---|---|
| Original `src/`, `tests/` and `CMakeLists.txt`, including the built-in patch definitions and sample-generation routines | AGPL-3.0-only |
| Artwork and screenshots in `docs/images/` and `Resources/chassis.jpg` | GPL-3.0-only |
| Original README and other first-party documentation | GPL-3.0-only |
| Ayaori host, `native/include/ayplug.h` and `aychip.hpp`, build helpers, test helpers, Qt editor and `host/demo.cpp` in the separate SDK | GPL-3.0-only, including the parts compiled into this module |
| Noto Sans Display 2.003 Bold and Bold Italic, copyright 2015 Google Inc. | SIL OFL-1.1. No font files embedded or distributed. |
| `third_party/nuked-opn2/ym3438.c` and `.h`, including local modifications | LGPL-2.1-or-later; LGPLv3 selected for this combination. See [NOTICE](NOTICE) and [relinking](RELINK.md). |

Factory patch code is part of the instrument. A saved `.aypreset` is a data
snapshot, not a copy of the synth executable. The license does not by itself
cover independently authored settings, MIDI or musical output; any material
you import or copy keeps its own terms. Existing grants are not withdrawn.

[GPLv3 §13](https://spdx.org/licenses/GPL-3.0-only.html) and
[AGPLv3 §13](https://spdx.org/licenses/AGPL-3.0-only.html) permit this
combination without changing the license of the GPL-covered portions.
Distribute the exact corresponding source, build scripts and notices with
a binary release, not just a binary and an unpinned reference to a branch.
A modified version supporting remote interaction over a computer network
must prominently offer those users access to the corresponding source at
no charge, including the combined GPLv3 portions as specified in §13. This
offline instrument has no network interface. AGPL does not forbid sales.
