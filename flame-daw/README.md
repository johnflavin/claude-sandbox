# Getting FLAME into a DAW's MP3 export

[FLAME](https://github.com/marcoarment/flame) is not a new codec. It is a patched
`libmp3lame` (LAME 4.1 beta 1 plus Forecast's quantizer) with the same C API as stock
LAME 3.100. That makes it a drop-in replacement for any app that loads LAME as a
separate library. REAPER, Audacity and TwistedWave all do that, so you can swap it in.

Tested 2026-12-19 against REAPER 7.86, Audacity 4.0.2, TwistedWave (current download)
and FLAME `1a4f065`. REAPER ran for real under Linux. Audacity was tested through a
harness that makes its exact LAME calls. The Mac bundles were inspected but not run
(no Mac available).

## The three conditions FLAME needs

FLAME only changes the output when all three hold. Otherwise the file is encoded by
stock-LAME code even though FLAME is loaded.

1. **CBR.** VBR and ABR use LAME's unchanged code.
2. **The output sample rate stays 44.1 or 48 kHz.** If the host asks LAME to
   downsample, FLAME steps aside.
3. **The host gives `lame_encode_flush()` a large enough buffer.** FLAME holds 48 frames
   (~1.25 s) of lookahead and emits them all at the final flush. Stock LAME's docs said
   7,200 bytes is always enough; FLAME's header now says a smaller buffer "loses the
   end of the stream". Measured flush sizes at 44.1 kHz: 7.9 KB at 48 kbps, 10.5 KB
   at 64, 13.1 KB at 80, 15.8 KB at 96, 21.1 KB at 128 (stock LAME: ~1 KB).

| | Open source? | How it gets LAME | Swap FLAME in? | Flush buffer | Catches |
|---|---|---|---|---|---|
| **REAPER 7.86** | No | Loads `<app>/Plugins/libmp3lame.{dylib,dll,so.0}` at runtime, then falls back to the system copy | Yes: replace that file | 65,536 B, fine | REAPER halves the sample rate when kbps ≤ 32 × channels, so **stereo 64k bypasses FLAME**. Stereo ≥ 80k and mono ≥ 40k work. Pick "Constant bitrate (CBR)" in the MP3 options. |
| **Audacity 4.0.2** | Yes (GPL) | Linked at launch: `Frameworks/libmp3lame.0.dylib` (Mac), `lib/libmp3lame.so.0` (AppImage) | Yes. On Mac **without touching the app**: it allows `DYLD_LIBRARY_PATH` | ~1.1 MB, fine | None found. Its default "Constant" mode at the project rate is exactly what FLAME wants. |
| **TwistedWave** | No | Linked at launch: `Frameworks/libmp3lame.0.dylib` (LAME 3.101 beta 3) | Yes: replace that file | **12,320 B** | Safe at **≤ 64 kbps** (44.1 kHz) or ≤ 80 kbps (48 kHz). Above that the flush fails, and TwistedWave doesn't check the error. Use the compatibility build below for higher rates. |
| Ardour | Yes (GPL) | Pipes to an external `ffmpeg_harvid` binary | Indirectly: a different ffmpeg or a wrapper script | n/a | Not tried |
| Forecast (Overcast) | No | FLAME is built in | Nothing to do | n/a | A separate app: export WAV, then encode there |

None of these has a plugin system for new MP3 encoders. REAPER's extension SDK can
register new render formats, but swapping the library is far less work. LAME is LGPL,
and the LGPL requires that users can replace the library, which is why every app here
ships it as a separate file.

Stock LAME also quietly downsamples whenever the host leaves the output rate unset:
24 kHz for 64k stereo, 32 kHz for 80–96k. TwistedWave leaves it unset. FLAME keeps
44.1/48 kHz. So in TwistedWave the jump at 64k stereo is especially large.

## Recipes

### 0. Build FLAME on a Mac

```sh
xcode-select --install                      # once, if you don't have the command-line tools
git clone https://github.com/marcoarment/flame.git && cd flame
chmod +x lame/configure lame/config.guess lame/config.sub lame/install-sh lame/missing lame/depcomp lame/compile

# Command-line encoder: static and self-contained; --disable-decoder avoids needing mpg123
(cd lame && sh configure --disable-shared --enable-static --disable-decoder && make)
cp lame/frontend/lame /usr/local/bin/flame  # rename so it can't be mistaken for stock lame

# Universal library for swapping into apps
./build-dylib.sh                            # writes ./libmp3lame.dylib
codesign --force --sign - libmp3lame.dylib  # install_name_tool in the script invalidates the signature
```

### 1. REAPER without modifying REAPER: `reaper/Render and encode with FLAME.lua`

Set REAPER's render format to WAV (or FLAC) at 44.1/48 kHz, render once to fix the
settings, then run this script as an action. It renders with the last settings and
encodes each rendered file with the FLAME CLI at CBR (64 kbps by default; edit the top
of the script). It also avoids REAPER's 64k-stereo downsampling. Tested in REAPER 7.86
(Linux): 44.1 kHz stereo 64k output, FLAME-tagged, same quality as the CLI.

### 2. Library swap (all three Mac apps)

Quit the app and **back up the original** first. You'll need to redo this after every
update of the app, since updates replace the bundle. On recent macOS, Terminal needs
*App Management* permission (System Settings → Privacy & Security) to change another
developer's app. That permission isn't needed for the Audacity `DYLD_LIBRARY_PATH` route.

```sh
# REAPER: (Windows: REAPER\Plugins\libmp3lame.dll; Linux: REAPER/Plugins/libmp3lame.so.0)
P=/Applications/REAPER.app/Contents/Plugins
cp "$P/libmp3lame.dylib" ~/libmp3lame.reaper-original.dylib
cp libmp3lame.dylib "$P/libmp3lame.dylib"

# TwistedWave (direct-download version; leave the App Store version alone):
F=/Applications/TwistedWave.app/Contents/Frameworks
cp "$F/libmp3lame.0.dylib" ~/libmp3lame.twistedwave-original.dylib
cp libmp3lame.dylib "$F/libmp3lame.0.dylib"

# Audacity: no bundle changes. Launch it from Terminal with FLAME first in the search path.
mkdir -p ~/flame-lib && cp libmp3lame.dylib ~/flame-lib/libmp3lame.0.dylib
DYLD_LIBRARY_PATH=~/flame-lib "/Applications/Audacity 4.app/Contents/MacOS/audacity"
```

REAPER and TwistedWave are signed with `disable-library-validation`, so macOS will load
an ad-hoc-signed dylib in them. Replacing a file does break the app bundle's signature
seal. An already-approved app normally still launches, but if macOS objects, restore
the backup. Audacity is additionally signed with `allow-dyld-environment-variables`,
which is why the environment-variable route works for it and not for the other two.

**Check which encoder made a file:** `strings -n4 file.mp3 | grep -m1 LAME` prints
`LAME4.1b` for FLAME and `LAME3.100` / `LAME3.101b3` for stock.

### 3. Compatibility build (for TwistedWave above 64k, or FFmpeg above 96k)

Shortening the lookahead shrinks the final flush. In `lame/include/lame.h` change
`#define LAME_FLAME_LOOKAHEAD_FRAMES 48` to `16`, then rebuild. On the test clip, 16
frames scored the same as 48 (LSD 27.84 vs 27.78 at 64k) while the 128 kbps flush
fell from 21.1 KB to 7.8 KB. The lookahead mainly helps with sudden hard passages,
such as a theme song kicking in, which a voice-only clip doesn't exercise.

## What was measured

34 s of CC0 spoken word ("Where the Mind Is Without Fear", archive.org), 44.1 kHz
stereo. `tools/lsd.py` reports log-spectral distance (lower is better) and the share
of energy above 12 kHz kept. It is a crude, non-perceptual check, not a listening test.

| Encode | LSD dB | >12 kHz kept |
|---|---|---|
| Stock LAME 64k / 80k / 96k / 128k (FFmpeg) | 39.93 / 33.84 / 27.62 / 22.00 | 0 / 21 / 72 / 85 % |
| FLAME 64k / 80k / 96k | 27.78 / 25.37 / 24.24 | 83 / 86 / 76 % |
| REAPER built-in MP3 + FLAME, stereo 64k (downsampled to 22 kHz) | 38.92 | 0 % |
| REAPER built-in MP3 + FLAME, stereo 80k | 25.37 | 86 % |
| REAPER + FLAME script, stereo 64k | 27.80 | 83 % |

FLAME at 64k matches stock LAME at ~96k on this measure, in line with FLAME's own
benchmarks (64k ≈ 87k stock). For mono 64k the difference was small; 64 kbps is
already plenty for one channel.

Other checks:
- FLAME exports every symbol of stock LAME 3.100, plus 26 more, with identical enums
  and prototypes. That includes the decoder-less build.
- FFmpeg 6.1, compiled against stock LAME, produced **bit-identical** audio to the
  FLAME CLI once FLAME's library was swapped under it. At 128k it lost the last 1.36 s,
  because its ~21 KB flush buffer is too small.
- REAPER's LAME calls were traced with gdb, and its MP3 render config was decoded.
  `RENDER_CFG` is `l3pm` followed by int32 fields: +4 kbps, +8 flags (low 16 bits
  1000 = stereo instead of joint, 0x40000 = ReplayGain), +0xC quality, +0x10 VBR
  quality (−1 = CBR), +0x1C VBR max.
- LAME's `-q` setting barely matters with FLAME: q0 = q2, and q5/q7 are within 0.1 dB.

## Files

- `reaper/Render and encode with FLAME.lua`: the REAPER action from recipe 1
- `tools/lsd.py`: the comparison above (`python3 lsd.py original.wav a.mp3 b.mp3 …`)
- `tools/audacity_harness.c`: replays Audacity 4's exact CBR LAME calls
- `tools/flush_probe.c`: reports how big `lame_encode_flush()` output is for a given setting
- `tools/lookahead_test.c`: encodes with a chosen FLAME lookahead
