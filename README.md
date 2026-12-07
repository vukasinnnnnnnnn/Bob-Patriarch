# Bob Patriarch

Paraphonic Matriarch-style synth plugin (VST3 + Standalone), built with JUCE 8.

## Build (Windows)
**Option A - no setup, GitHub builds it for you**
1. Create a new GitHub repo, upload everything in this folder (keep `.github/`).
2. Open the *Actions* tab -> "Build Bob Patriarch (Windows)" -> wait for green.
3. Download the artifact `BobPatriarch-win-x64`: contains `Bob Patriarch.vst3` (folder),
   `Bob Patriarch.dll` (the same binary), and the standalone `.exe`.

**Option B - local**: install Visual Studio 2022 (Desktop C++), CMake, Git, run `build-windows.bat`.

## Install
Copy the `Bob Patriarch.vst3` folder to `C:\Program Files\Common Files\VST3\`.
(Most DAWs only scan `.vst3`; the `.dll` copy is the identical binary.)

## What's in it
4 paraphonic VCOs (32'-2', tri/saw/pulse, PW, fine tune, level), noise, glide,
two 24 dB ladder filters (LP/BP/HP, spacing, series/parallel-stereo, drive, env amount, key track),
filter + amp ADSR, LFO (tri/saw/square/S&H) to pitch & cutoff, stereo/ping-pong delay,
arpeggiator (up/down/up-down/random, host tempo), pitch bend, mod wheel (CC1 -> LFO pitch).

Not included: the 90-point patch bay, 256-step sequencer, Moog artwork/trademarks.
