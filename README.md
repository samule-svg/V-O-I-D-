# Thesia

A stereo chorus plugin with a live chromesthesia map (VST3, plus AU on Mac, plus a standalone app), built with JUCE.

> Formerly "Simple Chorus". It keeps the same plugin ID, so existing sessions load Thesia with their settings.
> Delete the old `Simple Chorus.vst3` / `.component` after installing, so your DAW doesn't list both.

## Controls
**Modulation**
- **Rate**: how fast the chorus wobbles (0.05–5 Hz)
- **Depth**: how far the pitch wobbles (0–10 ms of delay swing)
- **Delay**: base delay time (5–30 ms). Short values sound tighter, long values sound wider and more doubled.
- **Feedback**: feeds the chorus back into itself for a flanger-ish, resonant sound (−90 % to +90 %)
- **Width**: stereo spread, set by the LFO phase difference between left and right (0–180°)

**Tone** (shapes only the chorus voices; your dry signal is never touched)
- **Drive**: warm tanh saturation with automatic level compensation. Runs 2× oversampled with
  anti-derivative anti-aliasing, so it stays smooth instead of harsh.
- **Low Cut**: 12 dB/oct high-pass, 20 Hz (Off) to 1 kHz. Keeps the chorus out of the bass.
- **Mid Cut**: scoops up to 18 dB out of the mids, making room for vocals or a lead.
- **Mid Freq**: where the Mid Cut scoop sits, 200 Hz to 5 kHz (default 800 Hz). Try ~300 Hz to
  clear mud, ~1 kHz for vocals, ~3 kHz to soften harshness.
- **High Cut**: 12 dB/oct low-pass, 1 kHz to 20 kHz (Off). Darker, more vintage chorus.
- **Mix**: dry/wet balance. At 0 % the output is exactly your input.

**Harmony** (the HARMONY column of a Whammy-style pedal)
- Adds a pitch-shifted harmony note on top of your unchanged signal, like a second guitar,
  before the chorus (so the chorus thickens the harmony too). Works on chords as well as single notes.
- **Intervals**: click one of the nine pairs. Each pair is *heel* / *toe*:

  | # | Heel | Toe | Semitones |
  |---|------|-----|-----------|
  | 1 | Octave down | Octave up | −12 / +12 |
  | 2 | 5th down | 4th down | −7 / −5 |
  | 3 | 4th down | 3rd down | −5 / −3 |
  | 4 | 5th up | 7th up | +7 / +11 |
  | 5 | 5th up | 6th up | +7 / +9 |
  | 6 | 4th up | 5th up | +5 / +7 |
  | 7 | 3rd up | 4th up | +4 / +5 |
  | 8 | ♭3rd up | 3rd up | +3 / +4 |
  | 9 | 2nd up | 3rd up | +2 / +4 |

- **Pedal**: stands in for the treadle. Heel plays the first interval, toe the second, and in
  between the harmony bends smoothly from one to the other. Map it to an expression pedal or
  MIDI controller in your DAW to play it with your foot.
- **On**: switches the harmony in and out (click-free).
- The harmony voice runs ~32 ms behind the dry signal (phase-vocoder pitch shifting); the dry
  signal itself is never delayed.

**Unison** (after Harmony, before the chorus)
- Stacks 2–8 slightly detuned copies of your sound across the stereo field, like a synth's unison
  or a studio micro-pitch doubler. **On** switch at the top right of the section.
- **Voices**: how many copies (2–8). **Detune**: the outer voices sit this many cents flat and sharp
  (0–50), the rest evenly between. **Spread**: stereo width of the voices. **Blend**: from your
  original sound (0 %) to only the unison voices (100 %). The level stays about the same whatever
  the voice count.

**Output** (the very end of the chain)
- **Master**: output level, −24 to +12 dB.
- **Mix**: global dry/wet. Blends your completely untouched input (0 %) with everything Thesia does
  (100 %): harmony, unison, chorus and tone together. The chorus's own Mix knob still sets the
  chorus balance inside that.

Signal flow: input → Harmony → Unison → Chorus (Drive, Low/Mid/High Cut, chorus Mix) → global Mix → Master.

## Presets
Pick a preset from the menu at the top right of the window (or your DAW's preset menu); the
arrows step through them. All presets are level-matched to the dry signal, so switching doesn't
jump in volume, and none of them change the tuning reference you set on the map.

- **Harmony (50)**: built around the Harmony panel. Every interval pair at heel and toe, plus
  musical in-between bends (the bluesy quarter-tone third, tritones, the minor 7th), each with
  chorus, tone and unison settings to suit.
- **Full plugin (50)**: each uses at least four of the five sections. Studio choruses, vintage
  BBD, flangers, rotary speakers, doublers, twelve-string, shoegaze walls, ambient pads, lo-fi
  and telephone effects, and more.
- **Init**: every knob at its default.

To change or add presets, edit `tools/presets.py`, then run:
```
python3 tools/presets.py
g++ -std=c++17 -O2 -ISource tools/LevelMatch.cpp -o levelmatch && ./levelmatch > tools/preset_levels.json
python3 tools/presets.py
```
The second step re-measures every preset's loudness and sets its Master so it plays at the dry level.

Double-click any knob to reset it, or click its value to type one in (e.g. `1.2k`, `off`).

## Chromesthesia map
The bottom of the plugin window turns the sound into colour, live:

- **Note wheel (left):** one segment per note, arranged around the circle of fifths
  (C red, G orange, D yellow, A green, E cyan, B blue ...). A segment glows brighter the louder
  that note is in the output, and the centre shows the strongest note. Notes that sound good together
  sit next to each other, so a major chord lights up a tight cluster of neighbouring colours.
- **Colour spectrogram (right):** time scrolls right to left, pitch runs bottom to top (lines mark each C),
  brightness shows loudness, and every pitch is painted in its note's colour. Turn up Depth or Feedback and
  watch the chorus smear and shimmer the colours.

- **Chromatic circle (right): tuning reference.** The 12 notes in chromatic order (C, C#, D … B),
  in the same colours, glowing with what's playing. Drag the circle round to set A4 anywhere from
  415 Hz to 466 Hz (one segment = one semitone; hold Shift for fine steps, scroll to nudge, double-click
  for 440). The centre shows A4 in Hz and its offset in cents. A needle shows how sharp or flat the
  strongest note is against the reference (green when within 5 cents): play an A and turn the circle
  until the needle sits centred. The reference only changes how the map names and colours notes, not
  the sound, and it's saved with your session.

The map shows the plugin's output (after the chorus) and uses no audio-thread locks, so it can't cause dropouts.

Works on mono tracks, stereo tracks, and mono-in/stereo-out (widens a mono source such as a guitar or vocal into stereo).

## Download a ready-built plugin
Every push to `main` builds the plugin on GitHub for Windows and Mac.

1. Open the **Actions** tab of this repository and click the latest green **Build plugin** run.
2. Under **Artifacts**, download `Thesia-Windows` or `Thesia-macOS`, then unzip it (and unzip the zip inside it).
3. Copy the plugin to the folder listed under **Install** below.

Pushing a tag like `v1.0.0` also creates a GitHub Release with both zips attached.

**Mac note:** the plugin isn't code-signed, so macOS may block it. After copying it, run this in Terminal:
```
xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Thesia.vst3" ~/Library/Audio/Plug-Ins/Components/"Thesia.component"
```

## Build it yourself

### What you need
- **CMake 3.22+**: https://cmake.org/download
- **Git** (CMake uses it to download JUCE automatically)
- **Windows:** Visual Studio 2022 Community with the "Desktop development with C++" workload
- **Mac:** Xcode (or just the command line tools: `xcode-select --install`)

### Build
Open a terminal (on Windows, use "Developer PowerShell for VS 2022") inside this folder and run:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The first run downloads JUCE, so it takes a few minutes.

### Install
The built plugin will be in `build/Thesia_artefacts/Release/`.

- **Windows:** copy `VST3/Thesia.vst3` to `C:\Program Files\Common Files\VST3\`
- **Mac (VST3):** copy `VST3/Thesia.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
- **Mac (AU, for Logic/GarageBand):** copy `AU/Thesia.component` to `~/Library/Audio/Plug-Ins/Components/`

Then rescan plugins in your DAW. It shows up under the "MyPlugins" manufacturer.

To try it without a DAW, run the standalone app in the `Standalone/` folder.

## Tests
The chorus DSP (`Source/ChorusEngine.h`) and the note analysis behind the chromesthesia map
(`Source/ChromaAnalyzer.h`) have unit tests in `tests/` that check timing accuracy,
stability at max feedback, click-free knob moves, stereo width, and more. They run automatically on GitHub
before every build. To run them yourself after building: `ctest --test-dir build -C Release`
