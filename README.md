<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Ginny

A native Mega Drive–style instrument for [Ayaori Studio](https://github.com/Nyan33/ayaori).
Play six FM voices, substitute PCM for the sixth, or switch to three square
voices and noise. The processor, patch editor and 14 factory presets live
in one **Ginny.ayplug** folder. You do not need Furnace, an external editor,
a ROM or a separate host application.

![Ginny in Ayaori Studio, playing the eight-step Glass arpeggio](docs/images/ginny-studio.png)

*The running Linux Qt editor inside Studio, captured offscreen. The front
panel uses the original console artwork, not a live 3D scene.*

## Install and play

1. Use a matching **1.1.0 / ABI 2** platform ZIP from
   [Releases](https://github.com/Nyan33/ayaori-ginny/releases) when available,
   or [build this revision](RELINK.md). **1.0.0 is a different ABI 1 build.**
   Keep its old installation separately if you still use that host.
2. Extract the archive on a local disk. Keep the **entire** Ginny.ayplug
   directory intact. In Studio go to **Preferences → Plug-ins → Add folder…**,
   select its *parent* folder and choose **Apply and rescan**.
3. Choose **Add Instrument → Ginny**. Only approve builds you trust. Studio
   asks separately about the processor and its native editor. If you grant
   only processor access, generic controls remain available. Use **Project →
   AYPLUG → Relink / review trust…** to review your selection.
4. Click **FM 1**, choose **Glass arpeggio** in the cartridge slot, then
   hold a note in the Piano Roll. The red triangle auditions a short phrase;
   the square stops it. Open **Steps** to adjust the pattern. Arrow keys
   select a cell, **+/−** changes it, **Enter** edits the number and
   **Backspace** resets it.

Full editing requires a Studio build with the **SDK 2.2 editor-state**
extension. Older ABI 2 hosts can still play Ginny. An editor v1 host without
that extension exposes the mapped controls but not the complete step grid,
all FM parameters or PCM import. This is **not VST2/VST3**. The optional
Qt editor must match the host architecture, runtime and compatible Qt build.

## Two ways to pick a sound

The **cartridge** changes one voice. The top row selects which voice MIDI
channel 1 and the Piano Roll play. When a selector changes during a note,
the original voice still receives its release. MIDI channels 2–10 can also
play their corresponding lanes directly. Channels 11–16 are unused.

| Voice | Route | Cartridge choices |
|---|---|---|
| FM 1…5 | Selected voice; 2–5 also direct | Pure carrier, Rubber bass, Chime stack, Voltage brass, Glass arpeggio and Night organ |
| FM 6 / DAC | Selected voice or channel 6 | The same six FM sounds, or DAC kick / roll **instead of** FM 6 |
| PSG 1…3 | Selected voice or channels 7–9 | Square lead or Octave pulse |
| Noise | Selected voice or channel 10 | Hiss or Metal ring; the fourth clock follows PSG 3 |

**Project → AYPLUG** manages complete instrument snapshots, including
the other voices, the selected lane, steps, chip profile and PCM bytes.

![Project AYPLUG submenu in Studio](docs/images/ayplug-presets.png)

- **Load factory preset…** opens the read-only collection in
  `Ginny.ayplug/Presets/`. Presets 01–12 use the original voicing;
  13 and 14 demonstrate the alternate chip profiles.
- **Save new preset…** creates a user file under
  `Ginny.ayplug.data/org.ayaori.ginny/Presets/`, *next to* the package.
  Keep that folder when updating Ginny. **Load preset…** recalls the file.
- The shared `.aypreset` envelope contains Ginny's stable ID, format revision
  and SHA-256 digest. The host rejects a file for another plug-in or
  damaged data. An old raw patch is not an ABI 2 preset. Renaming it will
  not work. Projects retain their committed patch even when source PCM
  or a user preset is later moved.

## Editing the chip

The four FM operators expose ratio (0 means 0.5×), detune, attenuation,
attack, decay, sustain rate and level, release, key scaling, AM and SSG-EG.
The key mask uses bits 1 / 2 / 4 / 8. Choose a hardware algorithm 0–7,
feedback 0–7 and left/both/right routing. The **Clock** tab selects the
region, output revision, shared LFO and emulation profile. AM and pitch
depths are per channel. **Steps** edits pitch, level and timbre without
retriggering the gate.

For PCM, choose the sixth lane and insert **DAC · kick** or switch Channel 6
to DAC. Load 1–65,536 bytes of unsigned 8-bit mono raw PCM centred at 128
(`.raw` or `.pcm`, not a WAV header). The selected rate applies to MIDI 60,
transposed by key and capped at 24 kHz. Pick Once or Repeat. Switching
cartridges keeps your sample; load a *whole* factory preset to restore
the built-in drum. It is generated in source and contains no game audio.

## Furnace profiles

![Clock panel with Furnace PSG selected inside Studio](docs/images/ginny-furnace.png)

- **Legacy** is the default. It keeps Ginny's original PSG and classic FM
  voicing, with the OPN2 code pinned from Furnace.
- **Furnace PSG** selects the Nuked PSG implementation used by Furnace.
- **Furnace PSG + MSW** also selects the alternate FM output path.

Ginny uses the chip cores from [Furnace](https://github.com/tildearrow/furnace/tree/640c70db8f2b64b90b630b142c2ecc52aaa9f8ea/extern),
not its tracker, instruments, songs or user interface. There is no `.fur`
song loader or claim that arbitrary Furnace projects will null against it.

## Signal and limits

- NTSC / PAL master clock 53,693,175 / 53,203,424 Hz. OPN2 input is master/7.
  Six FM clocks per internal tick; one register slot scan spans 24 ticks.
  The driver serializes writes, respects the busy period and integrates
  a rolling 24-slot output before host-rate resampling. Glides use a 1 kHz
  driver tick. The bounded command queue reports AY_BUSY on overflow.
- Discrete YM2612 and integrated YM3438 mode are per instance. ABI 2
  exposes 187 parameters, 172 automatable. This musical interface does
  not accept raw register streams. There is no CSM or split keyboard.
- PSG input is master/15. Tone frequency is approximately
  input/(32·max(1,divider)). Analogue filtering is an approximation,
  not a measured console revision. CD and 32X are out of scope.
- Tests cover timers, stereo, LFO, all eight algorithms, step editing,
  sample replacement, preset integrity, overlapping attacks, reset and
  panic. The software-reference probes are not hardware recordings.

## Builds and licensing

[Build and relink](RELINK.md) · [Chip and SDK provenance](NOTICE) ·
[License texts](LICENSES/)

The workflow builds native x86-64 modules on Windows and Linux, tests
both the build and the extracted ZIP. A
version tag only publishes after the two packages pass validation. A
checksum detects corruption; it is **not** an independent signature.

The [root LICENSE](LICENSE) is **AGPL-3.0-only**, not a blanket change to
everything shipped together. See each file's SPDX header.

| Material | Terms |
|---|---|
| Original instrument code, factory generator, test cases and packaging | AGPL-3.0-only |
| SDK subset, legacy driver and test adapters, Qt editor, artwork, screenshots and documentation | GPL-3.0-only |
| Noto Sans Display 2.003 Bold and Bold Italic, copyright 2015 Google Inc. | SIL OFL-1.1; no font files embedded or distributed |
| Nuked OPN2 in `third_party/nuked-opn2`, including local modifications | LGPL-2.1-or-later; LGPLv3 selected for this combination |
| Nuked PSG in `third_party/nuked-psg` | GPL-2.0-or-later; GPLv3 selected for this combination |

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

## Corresponding Source

For the existing 1.1.0 release, download the [matching source](https://github.com/Nyan33/ayaori-ginny/archive/1fd3c9e414b6c775b1c6b96d6dca5cf474dcd2f8.zip),
including build scripts and the exact vendored SDK. For later releases,
use **Source code** on that release page, or the exact commit URL from
SOURCE.txt inside the installed bundle. Future platform ZIPs contain
runtime files and license notices only. Historical downloads are unchanged.
