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

**Thermodynamics** (Brownian motion: after the chorus)
- Your sound is carried by up to 8 tiny particles sitting in a heat bath. Each one jiggles with real
  thermal motion and moves a short delay as it does, so you hear a warm, organic pitch drift that never
  repeats: a "thermal chorus", with the particles spread across the stereo field. **On** switch at the top right.
- **Temperature**: 0–3000 K (you can also type Celsius, e.g. `27 C`). Hotter = more motion, growing with the
  square root of the temperature: about 10 cents of drift at room temperature (300 K), 32 cents at 3000 K.
  At 0 K (absolute zero) the particles freeze completely.
- **Damping**: how thick the bath is. Below 1 the particles ring back and forth (a wobble); above 1 they creep
  slowly, like moving through honey.
- **Spring**: how tightly each particle is held in place (0.5–20 Hz): the speed of its wobble.
- **Particles**: 1–8 particles, each with its own independent motion. **Mix**: blend with what went in.
- The physics is the Langevin equation for Brownian motion. The random kicks and the friction come from the
  same bath and balance exactly (the fluctuation-dissipation theorem), so the particles always settle at the
  bath's temperature, whatever the Damping and Spring (equipartition). Turn the temperature down and they cool
  gradually, following Newton's law of cooling; turn it up and they heat up.
- The readout shows the bath temperature, the particles' own temperature (watch it chase the bath), the pitch
  drift, and how fast real air molecules move at that temperature (about 500 m/s at room temperature). The view
  on the right shows the particles moving, glowing in the colour a hot object has at that temperature.

**Propagation** (finite speed of sound: after Thermodynamics)
- Turns your sound into a source that travels past you, and you only hear it once its sound has had
  time to reach you. **On** switch at the top right of the panel.
- **Distance**: how close the source passes (1–100 m). A still source is heard exactly Distance ÷ Speed late
  (34.3 m in air = 100 ms).
- **Speed**: the speed of sound, 40–1500 m/s (343 = air, 1007 = helium, 1481 = water; you can type
  `air`, `helium` or `water`). Slow speeds give long delays, big Doppler bends and a wide stereo image.
- **Travel**: how far the source moves to either side as it passes (0 = still). **Rate**: how often it
  passes (0.01–1 Hz).
- **Mix**: blend between what went in and what you hear from the moving source.
- The physics is the real thing, solved every sample: what you hear left the source when it was somewhere
  else (the retarded time), so approaching sounds rise in pitch and receding ones fall, by exactly
  f ÷ (1 + v/c) (the Doppler effect). Two listening points 2 m apart give true stereo: the nearer one
  hears it first and louder. Level falls as 1/distance (full level at the closest point), and far sounds
  lose their highs to air absorption.
- The source never moves faster than half the speed of sound (no sonic booms), and the pitch never bends
  more than an octave either way, so fast knob moves glide like tape instead of clicking.
- The readout shows how late you are hearing the sound right now, and the Doppler shift in cents.

**Shapiro Delay** (gravitational time delay: after Propagation)
- The sound passes close to a heavy mass on its way to you, and the curved spacetime around it slows
  it down: the Shapiro delay, the "fourth test" of general relativity. The mass drifts across the line
  of sight, so the delay swells and shrinks, bending the pitch as it goes. **On** switch at the top right.
- **Mass**: 10 to 5000 suns. One sun = 19.7 µs (4GM/c³), so 500 suns is a delay scale of ~10 ms.
- **Impact**: how close the line of sight passes the mass, in Einstein radii (0 = dead centre). Closer
  passes mean longer delays.
- **Drift**: how fast the mass drifts across the line of sight (0.01–2 Hz).
- **2nd Image**: near alignment, gravitational lensing splits the sound into two images. The second arrives
  later and fainter, with the exact delay and brightness of a point-mass lens; this sets how loud it is.
  On perfect alignment (an Einstein ring) both images are almost equally bright.
- **Mix**: blend between what went in and the lensed sound. Each stereo channel looks from a slightly
  different place (parallax), so the two sides bend differently.
- The readout shows the delay of the first image right now and how much later the second one arrives.

Signal flow: input → Harmony → Unison → Chorus (Drive, Low/Mid/High Cut, chorus Mix) → Thermodynamics →
Propagation → Shapiro → global Mix → Master.

**Window size:** drag the bottom-right corner to make the window bigger or smaller (50 % to 150 %; it keeps
its shape). It first opens at a size that fits your screen, and remembers the size you choose with the project.

## Presets
Pick one of the 145 presets from the menu at the top right of the window (or your DAW's preset menu); the
arrows step through them. All presets are level-matched to the dry signal, so switching doesn't
jump in volume, and none of them change the tuning reference you set on the map.

- **Harmony (50)**: built around the Harmony panel. Every interval pair at heel and toe, plus
  musical in-between bends (the bluesy quarter-tone third, tritones, the minor 7th), each with
  chorus, tone and unison settings to suit.
- **Full plugin (50)**: each uses at least four of the five original sections. Studio choruses, vintage
  BBD, flangers, rotary speakers, doublers, twelve-string, shoegaze walls, ambient pads, lo-fi
  and telephone effects, and more.
- **Propagation (15)**: sirens and race cars passing by, stadium and canyon echoes, sonar underwater,
  helium, a world where sound is slow, Doppler vibrato and more.
- **Shapiro (15)**: from a gentle grazing pass of the Sun to black-hole flybys, Einstein rings, lensed
  echoes, microlensing and pulsar-timing wobbles.
- **Thermodynamics (15)**: absolute zero, liquid nitrogen, room temperature, boiling point, steam, lava,
  the surface of Venus, viscous honey, superfluid shimmer, heat haze and more.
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
Every push to `main` builds the plugin on GitHub for Windows and Mac and publishes it on the
**Releases** page: https://github.com/samule-svg/V-O-I-D-/releases/latest

1. Download `Thesia-Windows.zip` or `Thesia-macOS.zip` (no GitHub account needed) and unzip it.
2. Copy the plugin to the folder listed under **Install** below, replacing any older version.

The release is named after the version in `CMakeLists.txt` (`project(Thesia VERSION ...)`): bump it to
publish a new release; otherwise each push replaces the downloads of the current one. Every build is also
kept for 90 days under the **Actions** tab (latest green **Build plugin** run → Artifacts).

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

- **Windows:** copy `VST3/Thesia.vst3` to `C:\Program Files\Common Files\VST3\` (the C++ runtime is
  built in, so it loads in FL Studio and other DAWs without installing the Visual C++ Redistributable)
- **Mac (VST3):** copy `VST3/Thesia.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
- **Mac (AU, for Logic/GarageBand):** copy `AU/Thesia.component` to `~/Library/Audio/Plug-Ins/Components/`

Then rescan plugins in your DAW. It shows up under the "MyPlugins" manufacturer.

To try it without a DAW, run the standalone app in the `Standalone/` folder.

## Tests
Every engine has unit tests in `tests/` that check timing accuracy, stability at max feedback,
click-free knob moves, stereo width, and more. The Propagation, Shapiro and Thermodynamics tests check the physics against
independent derivations (a separate retarded-time solver, the textbook lens equations, equipartition and
Newton's law of cooling), so a wrong delay, Doppler shift or temperature fails the build. They run automatically on GitHub before every build. To run them yourself
after building: `ctest --test-dir build -C Release`

The whole-plugin tests (`tests/PluginHostTests.cpp`) run the real plugin at every sample rate from 44.1 to
192 kHz with block sizes from 1 to 8192 samples, on mono, stereo and mono-to-stereo tracks, through all 145
presets, random automation of every parameter, save and recall (including projects saved by older
versions), and the editor. Then they load the built `Thesia.vst3` the way a DAW does and check it again.
GitHub runs them on Linux; to run them yourself:
```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DTHESIA_BUILD_HOST_TESTS=ON
cmake --build build --config Release
build/ThesiaHostTests_artefacts/Release/ThesiaHostTests build/Thesia_artefacts/Release/VST3/Thesia.vst3 editor.png
```
