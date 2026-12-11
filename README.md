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

**Phonons** (a crystal's quantised vibrations: after Thermodynamics)
- Your sound makes a crystal ring. The crystal has two kinds of atom joined by springs, and it can only vibrate
  at its own normal modes (phonons): a low *acoustic* branch and a high *optical* branch, following the real
  dispersion relation of a two-atom chain. **On** switch at the top right of the panel.
- **Frequency**: the top of the crystal's range (100 Hz–8 kHz). **Mass Ratio**: how much heavier one atom is than
  the other. At 1 : 1 the two branches meet; above it a **band gap** opens, a range of pitches the crystal
  cannot ring at all (the same physics that makes semiconductors). Real crystals: salt is about 1.5 : 1,
  gallium arsenide 1.07 : 1.
- **Temperature**: which vibrations are excited, by Bose-Einstein statistics. Hot crystals share the energy
  equally between all their modes; as they cool, the high modes "freeze out" and only the low ones ring.
- **Lifetime**: how long each mode rings (50 ms to 5 s). **Mix**: blend with what went in.
- The view shows the dispersion curves with the band gap shaded; each of the 32 modes lights up as it rings.
  The readout shows where the gap is and how many modes are ringing.

**Quantum Jumps** (the pitch leaps between energy levels: after Phonons)
- The sound's pitch is the energy level of an atom with 5 levels, and the atom makes sudden, random quantum
  jumps between them, so the sound leaps between quantised pitches and never glides.
  **On** switch and **Atom** menu at the top right.
- **Atom**: the energy ladder. **Oscillator**: evenly spaced, and only one-step jumps are allowed (the selection
  rule). **Hydrogen**: the Rydberg ladder, a big first step with the levels crowding together at the top.
  **Box**: a particle in a box, with the steps widening as it climbs.
- **Step**: how many semitones the top level is above the ground level (0–12).
- **Rate**: how often the atom jumps (0.05–20 a second). Like real atoms, bigger drops happen faster
  (Einstein's emission rate grows with the cube of the energy released).
- **Pump**: how excited the atom is kept. At 0 it falls to the ground level and stays; at 100 % it visits every
  level equally. It spends a share proportional to Pump^n of its time in level n.
- **Photon**: every downward jump emits a photon, a short tone whose pitch is proportional to the energy
  released (E = hf). Photons are as loud as the sound feeding the atom, so silence stays silent.
- **Mix**: blend with what went in. The pitch shifting uses the same phase vocoder as the Harmony panel, so
  chords stay in tune (about 32 ms behind the dry sound).
- The view shows the energy levels and the level the atom has been in over the last five seconds: the
  "telegraph signal" seen in real quantum-jump experiments, with sparks where photons were emitted.

**Heisenberg** (the uncertainty principle: after Quantum Jumps)
- Sound has its own exact version of Heisenberg's principle, the Gabor limit: a sound can't be both sharply
  placed in time and sharply defined in pitch (a click has no clear pitch; a pure tone has no clear moment).
- Your sound is broken into tiny wave packets (grains), each with the Gaussian shape that sits exactly at that
  limit. Each grain is then "measured", and measuring disturbs it: it lands displaced at random in time (by up
  to the time spread) and in pitch (by up to the pitch spread), and the product of the two never changes.
  **On** switch at the top right.
- **Focus**: what you measure precisely. Towards **Time**, grains are short, crisp and land where they
  should, but their pitch scatters into a shimmering cloud. Towards **Pitch**, grains stay in tune but smear in
  time into a blur. In between, the two trade off; the product stays the same.
- **Planck**: the size of "hbar" in this sound world. 1 x is the minimum uncertainty; turn it up and everything
  gets fuzzier in both directions.
- **Density**: how many grains overlap at any moment (1–16). **Spread**: how wide they scatter across the
  stereo field. **Mix**: blend with what went in.
- The readout shows the current time spread, pitch spread (in cents) and their product. The view shows phase
  space (time across, pitch up): the uncertainty ellipse keeps the same area and squeezes as you turn Focus,
  with each recent grain plotted where the measurement threw it.

**String Theory** (a closed string with curled-up extra dimensions: after Heisenberg)
- Your sound makes a closed string ring, the kind string theory says everything is made of, in a world with
  extra dimensions curled up into circles. **On** switch at the top right of the panel.
- Its notes are the string's states, from the real closed-string mass formula
  M² = (n/R)² + (wR)² + 2(N + Ñ − 2): a string can travel around the extra dimensions (momentum n),
  wrap around them (winding w) and wiggle (oscillators N, Ñ), and only states that pass the "level matching"
  rule N − Ñ = n·w exist. Lighter states, and notes shared by many states, ring louder.
- **Tension**: the string scale, i.e. its base pitch. **Radius**: the size of the extra dimensions.
  **Dimensions**: how many are curled up (1–6; superstrings have 6): more of them, a denser spectrum.
  **Decay**: how long it rings. **Mix**: blend with what went in.
- Two famous results are there for real. **T-duality**: radius R sounds *exactly* like radius 1/R (momentum
  and winding swap places), so the Radius knob is a mirror around its middle. The presets "T-Dual Pair A" and
  "B" (and, less obviously, "Winding Modes" and "Kaluza-Klein Tower") sound identical. **The self-dual
  radius**: at exactly R = 1, extra states become massless (the enhanced symmetry) and drop out of the sound.
- The view plots every note against the radius: a mirror image about R = 1, with your radius and its dual
  marked and the notes ringing now lit.

**QED** (Compton scattering off electrons: after String Theory)
- Your sound scatters off electrons, the basic process of quantum electrodynamics. Every partial is a stream
  of photons; each photon that bounces off an electron hands it some energy and comes out lower in pitch, by
  Compton's exact formula 1/f' = 1/f + (1 − cos θ)/Mass. **On** switch at the top right of the panel.
- **Mass**: the electron's Compton frequency (m c²/h). Far below it, notes barely move (the classical
  limit); near it they drop a long way. High notes drop further than low ones, so chords bend rather than
  transpose, and nothing can come out above Mass / (1 − cos θ). **Angle**: where the detector sits (0° =
  straight ahead, no shift; 180° = bounced straight back, the biggest shift). **Aperture**: in stereo there are
  two detectors, left at Angle + Aperture and right at Angle − Aperture, so each side hears its own shift.
  **Coupling**: the optical depth τ of the electron cloud. Light that scatters n times shifts n times; how
  often that happens follows Poisson statistics, so thick clouds smear each note into a falling ladder of
  copies (up to four). **Mix**: blend with what went in.
- How much light reaches each detector comes from the Klein-Nishina formula, QED's first result: higher-energy
  light scatters less, and mostly forward, so the scattered sound darkens as it shifts.
- The scattered sound arrives about 32 ms late (one analysis frame of the phase vocoder that moves the
  partials).
- The view shows the scattering itself: the incoming wave, the outgoing waves (visibly longer) heading to the
  detectors, the recoiling electron at its exact angle, and the Klein-Nishina pattern of where light goes.
  Beside it, a map of where every pitch lands after 1 to 4 scatterings, with the partials playing now marked.

**Bohr Model** (the atom's spectral lines: after QED, on the ATOM page)
- Your sound makes a hydrogen-like atom glow, and you hear its spectral lines. **On** switch at the top right
  of the panel.
- Bohr's rule: the electron's angular momentum comes in whole units, m v r = nħ. With the Coulomb force
  holding it in orbit, that gives:
  - the allowed orbits r = n² a₀ / Z (a₀ = 0.0529 nm)
  - speeds v = Z α c / n (2188 km/s in hydrogen's ground state)
  - energies E = −13.6 Z² / n² eV
  - orbit frequencies f = 2 R c Z² / n³
- A jump between orbits emits one photon with hν = E(upper) − E(lower): the Rydberg formula
  1/λ = R Z² (1/n₁² − 1/n₂²). R includes the nucleus's recoil, so the wavelengths match the measured ones to
  a few parts per million (H-alpha 656.47 nm).
- **Charge**: the nucleus (Z = 1 hydrogen, 2 ionised helium, up to 10, Ne⁹⁺): lines go up as Z².
  **Series**: the level the jumps end on: Lyman (1, ultraviolet), Balmer (2, visible), Paschen (3), Brackett
  (4), Pfund (5) (infrared). **Rydberg**: the pitch scale, i.e. what R c becomes in sound, so every line keeps
  its exact place relative to the others. **Temperature**: of the glowing gas. **Decay**: how long the lines
  ring. **Mix**: blend with what went in.
- Twelve lines of the series ring, each as bright as the physics says:
  - how many atoms sit in its upper level (Boltzmann, g = 2n², at Temperature)
  - how likely the jump is (Kramers' 1923 oscillator strength)
  - how many photons per second (the Einstein A coefficient)
  - each photon's energy
  Each line rings for a time set by its upper level's radiative lifetime.
- The panel works the formulas through for your atom, including the correspondence principle: high up, the
  jump n → n−1 sounds at the orbit's own frequency. A table lists every line with:
  - its real wavelength and colour, and its pitch
  - its oscillator strength and Einstein A
  - its brightness
- The view shows:
  - the atom, with its orbits (r ∝ n²), each electron going round at its true relative speed (∝ 1/n³), and the
    jumps ringing now as photons in their real colours
  - the energy ladder
  - the lines in sound, coloured by their real light, with the orbit frequencies marked where the lines crowd

**Sabine** (a real room's reverberation, from Sabine's equation: after QED, on the ROOM page)
- Plays your sound in a room you build, and makes it ring exactly as long as **Sabine's equation** says.
  **On** switch at the top right of the panel.
- The equation: **T60 = (24 ln 10 / c) · V / A**, with **A = Σ Sᵢαᵢ + 4mV**.
  - **T60** is the reverberation time: how long the sound takes to die away by 60 dB (to a millionth of its
    energy) once the source stops.
  - **V** is the room's volume. Bigger rooms ring longer, because sound travels further between bounces and so
    bounces (and loses energy) less often.
  - **Sᵢαᵢ**: each surface's area times its absorption coefficient α, the share of the sound energy it soaks
    up at each bounce (0 = a perfect mirror, 1 = an open window). α depends on frequency, so the equation is
    worked out separately in six octave bands, 125 Hz to 4 kHz.
  - **4mV** is the air's own absorption (m per metre, energy). It matters in big rooms and at high frequencies,
    and depends on temperature and humidity. It is computed from the ISO 9613-1 formula, which the tests check
    against the standard's published table.
  - **c** is the speed of sound, 331.3 √(1 + T/273.15) m/s. At 20 °C, 24 ln 10 / c = **0.161**: the famous
    constant of the textbook form T60 = 0.161 V / A. Colder air slows sound and lengthens the reverberation.
  - Where it comes from: in a diffuse room the sound energy E obeys V dE/dt = P − (cA/4) E. With the source off
    it falls as exp(−cAt/4V), and 60 dB (a factor 10⁶) takes 4V ln 10⁶ / (cA) = 24 ln 10 · V / (cA).
  - Sabine assumed the absorption is spread thinly over many bounces. **Eyring's** correction,
    −S ln(1 − mean α) in place of Σ Sᵢαᵢ, is more accurate in very absorbent rooms. Both are shown; Sabine's
    is what you hear.
- **Length / Width / Height**: the room (2–50 × 2–40 × 2–20 m). **Walls / Floor / Ceiling**: 12 materials
  with standard absorption tables (concrete, brick, plaster, glass, gypsum board, wood panel, wood floor,
  marble/tile, carpet, curtains, acoustic tile, a seated audience). **Humidity** and **Temperature**: the air.
  **Distance**: how far you stand from the source. **Mix**: blend with what went in.
- What you hear:
  - The direct sound first.
  - Then the early reflections, by the image-source method: every bounce off the walls, floor and ceiling up
    to two deep (24 of them), each arriving from its mirror-image source. Each is delayed by its extra path,
    weakened by distance, filtered by the surfaces it hit, and panned by where it comes from.
  - Then the reverberation: a 16-line feedback delay network whose decay in each octave band is set to the
    T60 the equation gives for that band.
- The balance is the room's own. The reverberant energy against the direct sound is 16πr²/A; at the
  **critical distance** √(A/16π) the two are equal, and further away the room takes over.
- The panel writes the equation out with your room's numbers (at 1 kHz):
  - the speed of sound and the constant
  - the volume and surface area
  - each surface's contribution to A, and the air's
  - the resulting T60, and Eyring's
  - the critical distance and your direct-to-room ratio
  - the Schroeder frequency (2000 √(T60/V)), below which single room modes ring
- The view shows:
  - the room in perspective, with the source, you, the direct path and the six first reflections
  - the reverberation decaying live against Sabine's predicted slope
  - T60 in each octave band (Sabine's bars, Eyring's lines)
  - where the absorption comes from in each band (walls, floor, ceiling, air)

**Propagation** (finite speed of sound: after Sabine)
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
Phonons → Quantum Jumps → Heisenberg → String Theory → QED → Bohr → Sabine → Propagation → Shapiro → global Mix → Master.

**Six pages:** the tabs at the top switch between **SOUND** (Modulation, Tone, Unison, Harmony, Output),
**PHYSICS** (Thermodynamics, Propagation, Shapiro Delay), **QUANTUM** (Phonons, Quantum Jumps, Heisenberg)
**THEORY** (String Theory, QED), **ROOM** (Sabine) and **ATOM** (Bohr Model). Presets and the chromesthesia map are on both,
everything keeps playing whichever page is showing, and the window remembers the page you left it on.
On the Physics page each panel has a live view next to its knobs:
- **Brownian motion** (Thermodynamics): the particles jiggling in their traps, glowing in the colour of the
  bath temperature.
- **Top view** (Propagation): the source's path, where the source is now (filled dot), and where it was when
  it made the sound each ear is hearing right now (rings, with the path that sound took to you). With a slow
  Speed of sound you can watch the two drift apart.
- **Sky view through the lens** (Shapiro): the mass, its Einstein ring, the source, and its two lensed
  images, sized by how bright they are.

**Window size:** drag the bottom-right corner to make the window bigger or smaller (50 % to 150 %; it keeps
its shape). It first opens at a size that fits your screen, and remembers the size you choose with the project.

## Presets
Pick one of the 250 presets from the menu at the top right of the window (or your DAW's preset menu); the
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
- **Phonons (15)**: diamond, salt, gallium arsenide, silicon, ice and graphite crystals, band-gap bells, a
  superconductor chill and more.
- **Quantum (15)**: hydrogen, a harmonic ladder, a particle in a box, the Lyman leap, photon rain, a neon sign,
  a laser pump, the quantum Zeno freeze and more.
- **Heisenberg (15)**: measured in time, measured in pitch, minimum uncertainty, Gabor blur, a Planck storm,
  squeezed light, an electron microscope, a fuzzy choir and more.
- **String (15)**: a closed string, the self-dual radius, a T-dual pair, a ten-dimensional superstring,
  a Kaluza-Klein tower, winding modes, a Calabi-Yau choir, a cosmic string and more.
- **Bohr (15)**: hydrogen's Lyman, Balmer, Paschen, Brackett and Pfund series, ionised helium and its Pickering
  series, a lithium ion, a cool nebula and a hot star, a Rydberg atom, spectral bells and more.
- **Sabine (15)**: Harvard's Fogg lecture hall (the room Sabine was asked to fix in 1895) before and after his
  cushions, Boston Symphony Hall (the first hall designed with his equation, 1900), a living room, a tiled
  bathroom, a concrete stairwell, a stone cathedral, a recording booth, a desert hall and a tropical one (the
  air at work) and more.
- **QED (15)**: Compton's 1923 experiment, the classical Thomson limit, backscatter, two detectors, thick
  Comptonizing clouds, light electrons and heavy muons, a gamma-ray burst and more.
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
click-free knob moves, stereo width, and more. The physics panels' tests check the physics against independent derivations (a separate retarded-time
solver, the textbook lens equations, equipartition and Newton's law of cooling, the chain's dynamical
matrix, Bose-Einstein statistics, detailed balance and exponential dwell times, the Gabor limit, level matching and T-duality, and for QED the Compton shift
solved from energy and momentum conservation and the Klein-Nishina cross-section integrated numerically,
and for Sabine the ISO 9613 air-absorption table, a worked example by hand, image sources against plain geometry,
and the reverberation time measured from the sound itself, octave by octave, against the equation, and for Bohr
measured hydrogen and helium wavelengths, the Bohr radius from first principles, the correspondence principle,
Kramers' strengths against the exact quantum values and Einstein A coefficients against the tabulated rates), so a wrong delay, Doppler
shift, temperature, mode or jump rate fails the build. They run automatically on GitHub before every build. To run them yourself
after building: `ctest --test-dir build -C Release`

The whole-plugin tests (`tests/PluginHostTests.cpp`) run the real plugin at every sample rate from 44.1 to
192 kHz with block sizes from 1 to 8192 samples, on mono, stereo and mono-to-stereo tracks, through all 250
presets, random automation of every parameter, save and recall (including projects saved by older
versions), and the editor. Then they load the built `Thesia.vst3` the way a DAW does and check it again.
GitHub runs them on Linux; to run them yourself:
```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DTHESIA_BUILD_HOST_TESTS=ON
cmake --build build --config Release
build/ThesiaHostTests_artefacts/Release/ThesiaHostTests build/Thesia_artefacts/Release/VST3/Thesia.vst3 editor.png
```
