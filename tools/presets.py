#!/usr/bin/env python3
"""Thesia factory presets.

Edit the lists below, then run:   python3 tools/presets.py
to regenerate Source/FactoryPresets.h. Any parameter not listed keeps its default.
Values are in knob units (Hz, ms, %, dB, cents); switches are 1/0.

Harmony intervals (pedal 0 = heel, 100 = toe, in between bends smoothly):
  0 oct down / oct up      1 5th down / 4th down   2 4th down / m3 down
  3 5th up / maj7 up       4 5th up / 6th up       5 4th up / 5th up
  6 3rd up / 4th up        7 b3rd up / 3rd up      8 2nd up / 3rd up

'master' values are set by tools/level_match (run it after changing a preset) so
every preset plays at about the same loudness as the dry signal.
"""

import json, os, sys

def H(interval, pedal=0, **kw):
    """Harmony on with an interval and pedal position."""
    return dict(harmony=1, harmonyinterval=interval, harmonypedal=pedal, **kw)

def U(voices=4, detune=12, spread=70, blend=50, **kw):
    """Unison on."""
    return dict(unison=1, unisonvoices=voices, unisondetune=detune, unisonspread=spread, unisonblend=blend, **kw)

def PR(distance=10, speed=343, travel=20, rate=0.1, mix=50, **kw):
    """Propagation on: a source 'distance' m away travelling +-'travel' m at 'rate' Hz; sound at 'speed' m/s."""
    d = dict(mix=0)   # chorus off unless the preset asks for it, so the physics is heard on its own
    d.update(propagation=1, propdistance=distance, propspeed=speed, proptravel=travel, proprate=rate, propmix=mix, **kw)
    return d

def SH(mass=500, impact=0.5, rate=0.2, lens=50, mix=50, **kw):
    """Shapiro on: a lens of 'mass' suns passing 'impact' Einstein radii from the line of sight."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(shapiro=1, shapiromass=mass, shapiroimpact=impact, shapirorate=rate, shapirolens=lens, shapiromix=mix, **kw)
    return d

def TH(kelvin=300, damping=0.3, spring=2, particles=4, mix=50, **kw):
    """Thermodynamics on: 'particles' in a heat bath at 'kelvin', with the given damping and trap frequency."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(thermo=1, thermotemp=kelvin, thermodamping=damping, thermospring=spring, thermoparticles=particles, thermomix=mix, **kw)
    return d

def PH(top=1200, ratio=2.5, kelvin=300, life=0.6, mix=35, **kw):
    """Phonons on: a crystal whose band tops out at 'top' Hz, with mass ratio 'ratio'."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(phonon=1, phonontop=top, phononratio=ratio, phonontemp=kelvin, phononlife=life, phononmix=mix, **kw)
    return d

OSC, HYD, BOX = 0, 1, 2
def QJ(atom=HYD, step=7, rate=1.5, pump=50, photon=30, mix=50, **kw):
    """Quantum Jumps on: an atom (OSC / HYD / BOX) whose levels span 'step' semitones."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(quantum=1, quantumatom=atom, quantumstep=step, quantumrate=rate, quantumpump=pump,
             quantumphoton=photon, quantummix=mix, **kw)
    return d

def HE(focus=50, planck=5, density=4, spread=70, mix=50, **kw):
    """Heisenberg on: Focus 0 = measured in time .. 100 = measured in pitch; Planck x the minimum uncertainty."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(heis=1, heisfocus=focus, heisplanck=planck, heisdensity=density, heisspread=spread, heismix=mix, **kw)
    return d

def ST(tension=110, radius=0.7, dims=1, decay=1.2, mix=40, **kw):
    """String Theory on: a closed string at 'tension' Hz, extra dimensions of radius 'radius' (1 = self-dual)."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(string=1, stringtension=tension, stringradius=radius, stringdims=dims, stringdecay=decay, stringmix=mix, **kw)
    return d

def QE(mass=2000, angle=90, aperture=15, coupling=0.5, mix=50, **kw):
    """QED on: Compton scattering off electrons of Compton frequency 'mass' Hz, detectors at 'angle' -+ 'aperture' degrees."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(qed=1, qedmass=mass, qedangle=angle, qedaperture=aperture, qedcoupling=coupling, qedmix=mix, **kw)
    return d

MATERIALS = ["Concrete", "Brick", "Plaster", "Glass", "Gypsum Board", "Wood Panel", "Wood Floor", "Marble / Tile",
             "Carpet", "Curtains", "Acoustic Tile", "Audience"]

def SA(length=12, width=8, height=4, walls="Plaster", floor="Wood Floor", ceiling="Plaster", distance=4,
       humidity=50, temp=20, mix=40, **kw):
    """Sabine on: a room length x width x height (m), its three surfaces, where you listen from."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(sabine=1, sabinelength=length, sabinewidth=width, sabineheight=height,
             sabinewalls=MATERIALS.index(walls), sabinefloor=MATERIALS.index(floor), sabineceiling=MATERIALS.index(ceiling),
             sabinedistance=distance, sabinehumidity=humidity, sabinetemp=temp, sabinemix=mix, **kw)
    return d

SERIES = ["Lyman", "Balmer", "Paschen", "Brackett", "Pfund"]

def BO(charge=1, series="Balmer", rydberg=4000, temp=10000, decay=1.0, mix=40, **kw):
    """Bohr on: a hydrogen-like atom of nuclear charge 'charge'; its 'series' lines, scaled so R c = 'rydberg' Hz."""
    d = dict(mix=0)   # chorus off unless the preset asks for it
    d.update(bohr=1, bohrcharge=charge, bohrseries=SERIES.index(series), bohrrydberg=rydberg, bohrtemp=temp,
             bohrdecay=decay, bohrmix=mix, **kw)
    return d

def P(name, *parts, **kw):
    d = {}
    for p in parts:
        d.update(p)
    d.update(kw)
    return (name, d)

# ---------------------------------------------------------------------------------
# 50 presets built around the Harmony panel: every interval pair, at heel, toe and
# musically useful in-between bends, each with chorus/tone/unison to suit it.
# ---------------------------------------------------------------------------------
HARMONY = [
    # Octaves (setting 1)
    P("Octave Down Sub",        H(0, 0),   mix=30, rate=0.5, depth=2, highcut=8000),
    P("Octave Up Sparkle",      H(0, 100), mix=45, rate=1.2, depth=2.5, lowcut=200, highcut=12000),
    P("Octave Shimmer Wash",    H(0, 100), U(4, 8, 90, 40), feedback=0.45, delay=22, depth=6, rate=0.3, mix=60, highcut=9000),
    P("Organ Octaves",          H(0, 0),   drive=25, mix=35, rate=4.5, depth=1.5),
    P("Pedal Centre Doubler",   H(0, 50),  mix=40, rate=0.6, depth=2),            # halfway = unison pitch: a doubled voice
    P("Octave Up Fuzz",         H(0, 100), drive=70, lowcut=150, highcut=9000, mix=45),
    P("Sub Octave Bass Double", H(0, 0),   highcut=2500, mix=35, depth=1, rate=0.3),
    P("Octave Down Ambient",    H(0, 0),   U(6, 12, 80, 40), feedback=0.5, delay=28, depth=8, rate=0.15, mix=65, highcut=6000),

    # 5th down / 4th down (setting 2)
    P("Power Fifth Below",      H(1, 0),   drive=30, lowcut=60, mix=25),
    P("Fourth Below Choir",     H(1, 100), U(6, 15, 80, 50), mix=50, rate=0.4, depth=4),
    P("Low Drone Fifth",        H(1, 0),   feedback=0.3, delay=25, mix=55, highcut=4000),
    P("Dark Fourth Pad",        H(1, 100), highcut=3000, midcut=6, midfreq=900, mix=60, depth=6, rate=0.2),
    P("Tritone Below Grit",     H(1, 50),  drive=40, mix=35, lowcut=80),         # halfway = tritone below

    # 4th down / minor 3rd down (setting 3)
    P("Fourth Below Clean",     H(2, 0),   mix=30),
    P("Minor Third Below",      H(2, 100), mix=35, rate=0.7),
    P("Melancholy Lower",       H(2, 100), U(4, 10, 70, 35), feedback=0.2, mix=50, highcut=7000),
    P("Cello Fourths",          H(2, 0),   drive=20, highcut=5000, lowcut=80, depth=3, rate=0.4),
    P("Major Third Below",      H(2, 50),  mix=35, rate=0.5, depth=2.5),         # halfway = major 3rd below

    # 5th up / major 7th up (setting 4)
    P("Fifth Up Lead",          H(3, 0),   mix=30, drive=15),
    P("Major Seventh Dream",    H(3, 100), mix=55, feedback=0.35, delay=18, depth=5, rate=0.25, highcut=10000),
    P("Seventh Heaven Pad",     H(3, 100), U(6, 18, 100, 50), mix=60, depth=5, rate=0.3),
    P("Fifth Stack Wide",       H(3, 0),   U(4, 12, 100, 45), width=180, mix=45),
    P("Dominant Seventh",       H(3, 75),  mix=40, rate=0.8, depth=2.5),         # 3/4 = minor 7th

    # 5th up / 6th up (setting 5)
    P("Country Sixths",         H(4, 100), mix=30, drive=10, rate=1, depth=1.5),
    P("Fifth Lead Harmony",     H(4, 0),   mix=35, depth=2),
    P("Steel Swell",            H(4, 0),   feedback=0.2, highcut=8000, mix=45, rate=0.35, depth=3),
    P("Sixth Shimmer",          H(4, 100), U(4, 10, 80, 30), feedback=0.4, delay=20, mix=55),
    P("Augmented Haze",         H(4, 50),  depth=5, rate=0.3, mix=50),           # halfway = augmented 5th

    # 4th up / 5th up (setting 6)
    P("Fourth Up Bright",       H(5, 0),   mix=30, lowcut=120),
    P("Fifth Up Classic",       H(5, 100), mix=35),
    P("Quartal Pad",            H(5, 0),   U(6, 14, 90, 45), depth=5, rate=0.3, mix=55),
    P("Fifth Power Drive",      H(5, 100), drive=55, lowcut=90, midcut=4, midfreq=1500, mix=40),
    P("Tritone Tension",        H(5, 50),  mix=40, feedback=0.25),               # halfway = tritone above
    P("Parallel Fifths Blend",  H(5, 100), globalmix=60, mix=40, depth=2.5),

    # 3rd up / 4th up (setting 7)
    P("Major Third Up",         H(6, 0),   mix=35),
    P("Fourth Up Sus",          H(6, 100), mix=35, rate=0.9),
    P("Third Choir",            H(6, 0),   U(8, 12, 100, 50), mix=55),
    P("Sweet Thirds Vintage",   H(6, 0),   highcut=6000, drive=15, rate=0.6, depth=3.5, mix=50),
    P("Telephone Harmony",      H(6, 0),   lowcut=600, highcut=2500, drive=35, mix=55),
    P("Sus Fourth Lead Stack",  H(6, 100), U(2, 8, 100, 35), drive=20, mix=40, rate=0.7),

    # minor 3rd up / major 3rd up (setting 8)
    P("Minor Third Up",         H(7, 0),   mix=35),
    P("Blues Third Bend",       H(7, 50),  mix=40, drive=20),                    # halfway = the bluesy quarter-tone third
    P("Major Third Bright",     H(7, 100), mix=35, rate=1),
    P("Minor Third Pad",        H(7, 0),   U(6, 16, 90, 50), feedback=0.3, delay=20, mix=60, highcut=9000),
    P("Neo-Soul Thirds",        H(7, 0),   midcut=5, midfreq=600, depth=3, rate=0.5, mix=45),

    # 2nd up / 3rd up (setting 9)
    P("Second Up Cluster",      H(8, 0),   mix=35),
    P("Third Up Simple",        H(8, 100), mix=35),
    P("Sus2 Shimmer",           H(8, 0),   U(4, 10, 80, 30), feedback=0.45, delay=24, depth=6, rate=0.2, mix=60),
    P("Gospel Glide",           H(8, 50),  mix=40, rate=0.8),                    # halfway = minor 3rd up
    P("Cluster Haze",           H(8, 0),   U(8, 30, 100, 60), mix=65, highcut=7000),
]

# ---------------------------------------------------------------------------------
# 50 presets that use the whole plugin: each one engages at least four of the five
# sections (Modulation, Tone, Harmony, Unison, Output).
# ---------------------------------------------------------------------------------
FULL = [
    P("Lush Studio Chorus",     U(4, 8, 80, 30), rate=0.7, depth=4, delay=14, feedback=0.1, width=120, mix=50, drive=8, lowcut=80, highcut=14000),
    P("80s Dimension",          U(2, 6, 100, 35), rate=0.5, depth=2.5, delay=9, width=180, mix=50, highcut=11000, lowcut=120),
    P("Vintage BBD",            U(2, 4, 50, 20), rate=0.9, depth=3.5, delay=12, feedback=0.15, drive=30, highcut=7000, lowcut=60, mix=50),
    P("Jet Flanger",            U(2, 3, 50, 20), rate=0.2, depth=2, delay=5, feedback=0.8, width=150, drive=20, mix=55, midcut=3, midfreq=1500),
    P("Negative Flange",        U(2, 5, 50, 20), feedback=-0.75, delay=5, depth=2.5, rate=0.3, mix=50, highcut=12000, drive=15),
    P("Vibrato Wobble",         U(3, 6, 40, 25), rate=5, depth=4, delay=6, mix=100, highcut=9000, drive=10),
    P("Leslie Fast",            U(2, 8, 100, 30), rate=4.8, depth=2, width=180, drive=35, lowcut=100, highcut=9000, mix=60),
    P("Leslie Slow",            U(2, 8, 100, 30), rate=0.8, depth=2.5, width=180, drive=35, lowcut=100, highcut=9000, mix=55),
    P("Supersaw Stack",         H(0, 100), U(8, 25, 100, 70), rate=0.3, depth=2, mix=40, highcut=15000),
    P("Hyper Detune",           U(8, 50, 100, 80), rate=0.2, depth=3, mix=40, lowcut=100),
    P("Vocal Doubler",          U(2, 10, 70, 45), depth=1.5, rate=0.3, delay=18, mix=25, lowcut=150, highcut=12000),
    P("Choir of Fifths",        H(5, 100), U(6, 16, 100, 50), rate=0.4, depth=5, feedback=0.2, mix=55, highcut=9000),
    P("Octave Organ Rotary",    H(0, 0), U(2, 6, 70, 25), rate=4.5, depth=2, width=180, drive=30, lowcut=60, highcut=8000, mix=55),
    P("Shoegaze Wall",          H(0, 100), U(8, 30, 100, 60), rate=0.25, depth=8, delay=25, feedback=0.5, mix=70, drive=45, highcut=7000, lowcut=120),
    P("Dream Pop Shimmer",      H(3, 100), U(4, 12, 90, 40), feedback=0.35, delay=20, depth=6, rate=0.3, mix=60, highcut=10000),
    P("Lo-Fi Tape Wobble",      U(2, 20, 70, 25), rate=1.5, depth=1, delay=8, mix=70, drive=40, lowcut=150, highcut=4500, midcut=3, globalmix=80),
    P("AM Radio Ghost",         H(8, 0), U(2, 15, 70, 30), lowcut=700, highcut=3000, drive=50, mix=60, rate=2, depth=2),
    P("Telephone Chorus",       U(2, 12, 70, 30), lowcut=900, highcut=3200, mix=50, drive=30, rate=1, depth=2),
    P("Bass Safe Chorus",       U(2, 6, 60, 25), lowcut=250, highcut=9000, mix=45, rate=0.6, depth=3),
    P("Bass Octave Thickener",  H(0, 0), U(2, 5, 30, 20), highcut=3000, mix=35, rate=0.4, depth=1.5),
    P("Ambient Swell",          H(0, 100), U(6, 20, 90, 45), rate=0.1, depth=9, delay=28, feedback=0.6, width=180, mix=70, highcut=6000, lowcut=150, globalmix=85),
    P("Frozen Lake",            H(1, 100), U(8, 15, 100, 50), rate=0.05, depth=10, delay=30, feedback=0.7, mix=75, highcut=5000, midcut=6, midfreq=1500),
    P("Crystal Fifths",         H(5, 100), U(4, 10, 100, 35), rate=1.2, depth=2, delay=7, feedback=0.3, highcut=16000, lowcut=300, mix=50),
    P("Gritty Harmony Lead",    H(4, 0), U(2, 8, 70, 25), drive=60, lowcut=120, midcut=5, midfreq=2500, highcut=8000, mix=40, rate=0.9, depth=2),
    P("Neo Soul Keys",          H(7, 100), U(3, 7, 70, 30), rate=0.6, depth=3, width=140, mix=45, midcut=4, midfreq=700, highcut=10000),
    P("Funk Clean Double",      U(2, 9, 100, 40), rate=1.1, depth=1.8, delay=7, mix=40, lowcut=180, highcut=12000),
    P("Grunge Detune",          H(1, 0), U(4, 30, 70, 50), drive=70, lowcut=90, highcut=7500, mix=50, rate=0.4, depth=4),
    P("Synthwave Pad",          H(0, 100), U(8, 20, 100, 55), rate=0.35, depth=5, width=180, feedback=0.25, mix=60, highcut=11000, drive=15),
    P("Ensemble Strings",       U(6, 12, 100, 45), rate=1.4, depth=2.5, delay=10, width=160, mix=65, lowcut=120, highcut=9000, midcut=3, midfreq=1000),
    P("Wide Stereo Spread",     U(8, 10, 100, 50), width=180, rate=0.5, depth=3, mix=50, lowcut=100),
    P("Mono Compatible Thick",  U(4, 8, 20, 35), width=30, rate=0.7, depth=2, mix=40, highcut=14000),
    P("Underwater",             H(2, 100), U(2, 18, 70, 30), rate=0.6, depth=7, delay=20, feedback=0.4, mix=70, highcut=1800, lowcut=60),
    P("Space Station",          H(3, 75), U(4, 25, 90, 40), rate=3, depth=6, delay=26, feedback=-0.6, width=180, mix=65, drive=25, highcut=9000, midcut=6, midfreq=1200),
    P("Metallic Comb",          U(2, 2, 50, 20), rate=0.1, depth=0.5, delay=5, feedback=0.85, mix=55, lowcut=200, drive=20),
    P("Haunted Choir",          H(2, 0), U(8, 35, 100, 60), rate=0.2, depth=7, delay=24, feedback=0.45, mix=65, highcut=5000, lowcut=150),
    P("Blues Bend Chorus",      H(7, 50), U(2, 6, 70, 20), rate=0.8, depth=3, mix=45, drive=30, midcut=3, midfreq=900),
    P("Gospel Organ Swell",     H(5, 0), U(3, 6, 70, 25), rate=4, depth=2, width=180, mix=55, drive=25, highcut=8500),
    P("Twelve String",          H(0, 100), U(2, 7, 60, 35), rate=0.9, depth=1.5, delay=8, mix=35, lowcut=120, highcut=15000),
    P("Nashville Shimmer",      H(0, 100), U(2, 5, 70, 25), highcut=14000, lowcut=250, mix=40, rate=1, depth=2),
    P("Chorus Fuzz",            U(2, 12, 70, 30), drive=85, lowcut=100, highcut=6500, mix=55, rate=0.7, depth=4, feedback=0.2),
    P("Cinematic Low Brass",    H(0, 0), U(4, 10, 60, 40), drive=35, lowcut=40, highcut=4000, rate=0.3, depth=2, mix=40),
    P("Celestial Sevenths",     H(3, 100), U(8, 14, 100, 50), feedback=0.55, delay=25, depth=7, rate=0.15, mix=70, highcut=8000, globalmix=85),
    P("Detuned Piano",          U(3, 14, 70, 45), rate=0.5, depth=1, mix=30, highcut=12000),
    P("Glassy Arps",            H(8, 100), U(2, 6, 100, 25), rate=2, depth=1.5, delay=6, mix=40, lowcut=300, highcut=16000),
    P("Warm Pad Thickener",     U(6, 15, 70, 45), rate=0.25, depth=6, delay=18, feedback=0.2, width=160, mix=55, highcut=7000, drive=15, lowcut=80),
    P("Subtle Glue",            U(2, 4, 70, 15), rate=0.4, depth=1.5, mix=25, drive=10, highcut=15000, globalmix=70),
    P("Parallel Crush",         U(4, 20, 70, 40), drive=100, lowcut=200, highcut=5000, mix=80, rate=1, depth=3, globalmix=35),
    P("Octave Halo",            H(0, 100), U(4, 10, 70, 35), feedback=0.7, delay=28, depth=5, rate=0.1, mix=65, highcut=9000, lowcut=300),
    P("Chiptune Thirds",        H(6, 0), U(2, 3, 70, 20), drive=50, lowcut=400, highcut=6000, rate=5, depth=0.5, mix=50),
    P("Everything At Once",     H(4, 100), U(8, 22, 100, 50), rate=0.6, depth=6, delay=20, feedback=0.4, width=180, mix=60, drive=40, lowcut=100, midcut=5, midfreq=1200, highcut=9000, globalmix=90),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Propagation panel: real speeds of sound (air 343, helium 1007,
# water 1481 m/s) and impossible slow ones, still sources and fly-bys. Delays stay
# under 0.8 s so the level matching measures the delayed sound too.
# ---------------------------------------------------------------------------------
PROPAGATION = [
    P("Passing Siren",          PR(8, 343, 60, 0.08, 60)),
    P("Race Car Flyby",         PR(4, 343, 60, 0.4, 65)),
    P("Stadium Echo",           PR(60, 343, 0, 0.1, 35)),
    P("Canyon Call",            PR(100, 343, 0, 0.1, 40)),
    P("Underwater Sonar",       PR(100, 1481, 50, 0.05, 50), mix=30, depth=1.5, highcut=3000),
    P("Helium Room",            PR(5, 1007, 20, 0.4, 50)),
    P("Slow Sound World",       PR(4, 40, 8, 0.2, 60)),
    P("Doppler Vibrato",        PR(1, 100, 3, 1.0, 100)),
    P("Orbiting Speaker",       PR(2, 343, 10, 0.5, 50)),
    P("Distant Thunder",        PR(100, 343, 30, 0.02, 45), mix=40, drive=30, highcut=6000),
    P("Wide Spaced Pair",       PR(1, 40, 5, 0.03, 50)),
    P("Tape Flyby",             PR(5, 200, 40, 0.15, 55)),
    P("Train Horn Pass",        PR(15, 343, 70, 0.05, 65)),
    P("Ghost Approach",         PR(30, 120, 80, 0.03, 40), U(4, 10, 80, 35), mix=35, depth=5, rate=0.2),
    P("Close Whoosh",           PR(1, 343, 50, 0.5, 60)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Shapiro panel: from a gentle grazing pass to black-hole lensing
# with two images. Mass in suns, impact in Einstein radii.
# ---------------------------------------------------------------------------------
SHAPIRO = [
    P("Solar Grazing",          SH(100, 1.0, 0.1, 0, 50)),
    P("Black Hole Flyby",       SH(5000, 0.1, 0.05, 70, 60)),
    P("Einstein Ring",          SH(2000, 0.0, 0.02, 100, 60)),
    P("Lensed Echo",            SH(3000, 0.3, 0.03, 100, 50)),
    P("Gravity Wobble",         SH(300, 0.5, 1.0, 30, 50)),
    P("Neutron Flutter",        SH(50, 0.2, 2.0, 50, 50)),
    P("Galaxy Drift",           SH(4000, 1.5, 0.01, 20, 45)),
    P("Twin Images",            SH(1500, 0.15, 0.05, 100, 50)),
    P("Spacetime Chorus",       SH(200, 0.4, 0.6, 60, 50), rate=0.4, depth=4, mix=40),
    P("Event Horizon",          SH(5000, 0.0, 0.2, 100, 70), mix=30, highcut=9000),
    P("Faint Companion",        SH(800, 0.8, 0.1, 100, 40)),
    P("Microlensing",           SH(20, 0.05, 0.3, 100, 50)),
    P("Slow Transit",           SH(1000, 0.6, 0.02, 50, 55)),
    P("Pulsar Timing",          SH(150, 0.3, 1.5, 40, 45)),
    P("Quasar Mirage",          SH(2500, 0.2, 0.08, 80, 60), U(6, 12, 90, 40)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Thermodynamics panel: from absolute zero to lava, gentle doublers
# to boiling ensembles. Temperature in kelvin (300 = room, 373 = boiling water).
# ---------------------------------------------------------------------------------
THERMO = [
    P("Room Temperature",       TH(300, 0.3, 2, 4, 50)),
    P("Absolute Zero",          TH(0, 0.5, 2, 3, 35)),
    P("Liquid Nitrogen",        TH(77, 0.2, 1.5, 4, 50)),
    P("Ice Crystal",            TH(150, 0.08, 6, 6, 45), highcut=14000),
    P("Boiling Point",          TH(373, 0.15, 4, 6, 55)),
    P("Steam Engine",           TH(500, 0.1, 9, 4, 50), drive=20),
    P("Lava Flow",              TH(1500, 2.5, 0.8, 6, 60), highcut=7000),
    P("Surface of Venus",       TH(740, 0.6, 1.2, 8, 60)),
    P("Viscous Honey",          TH(800, 5.0, 1.0, 4, 55)),
    P("Superfluid Shimmer",     TH(40, 0.05, 3, 8, 55)),
    P("Brownian Doubler",       TH(300, 0.7, 1.5, 2, 45)),
    P("Thermal Ensemble",       TH(600, 0.4, 2.5, 8, 60), width=150, mix=25, depth=2),
    P("Heat Haze",              TH(1100, 0.9, 0.6, 5, 55), lowcut=120),
    P("Kettle Whistle",         TH(373, 0.05, 14, 3, 50), lowcut=300),
    P("White Dwarf Glow",       TH(3000, 1.2, 3, 8, 50), highcut=10000),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Phonons panel: real crystals (diamond, salt, gallium arsenide,
# silicon, ice) and imaginary ones. Ratio = heavier atom / lighter atom.
# ---------------------------------------------------------------------------------
PHONONS = [
    P("Glass Lattice",          PH(2400, 1.0, 300, 1.2, 35)),
    P("Diamond Ring",           PH(6000, 1.0, 1000, 2.0, 30)),
    P("Salt Crystal",           PH(1800, 1.54, 300, 0.8, 40)),
    P("Gallium Arsenide",       PH(1500, 1.07, 300, 1.0, 35)),
    P("Band Gap Bells",         PH(1200, 6.0, 600, 2.5, 40)),
    P("Cold Crystal",           PH(1000, 2.5, 20, 1.5, 40)),
    P("Hot Metal Shimmer",      PH(3000, 1.3, 1000, 0.4, 35)),
    P("Frozen Bass Lattice",    PH(300, 3.0, 50, 3.0, 40)),
    P("Silicon Chime",          PH(2000, 1.0, 640, 1.5, 35)),
    P("Ice Phonons",            PH(800, 8.0, 100, 2.0, 40)),
    P("Graphite Hum",           PH(450, 1.0, 300, 4.0, 30)),
    P("Optical Branch Pad",     PH(4000, 8.0, 1000, 5.0, 35)),
    P("Quick Crystal Tick",     PH(5000, 2.0, 400, 0.08, 45)),
    P("Superconductor Chill",   PH(700, 1.8, 4, 2.5, 40)),
    P("Lattice Reverb",         PH(1600, 2.2, 800, 3.5, 30)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Quantum Jumps panel: atoms with evenly spaced (OSC), Rydberg
# (HYD) or particle-in-a-box (BOX) levels, from slow telegraph flips to photon rain.
# ---------------------------------------------------------------------------------
QUANTUM = [
    P("Hydrogen Atom",          QJ(HYD, 7, 1.5, 50, 30, 50)),
    P("Harmonic Ladder",        QJ(OSC, 12, 2, 60, 20, 50)),
    P("Particle in a Box",      QJ(BOX, 12, 1, 50, 30, 50)),
    P("Lyman Leap",             QJ(HYD, 12, 0.6, 30, 50, 60)),
    P("Rydberg Flicker",        QJ(HYD, 3, 12, 80, 10, 45)),
    P("Nearly Ground State",    QJ(HYD, 7, 3, 5, 60, 40)),
    P("Excited Ensemble",       QJ(OSC, 5, 6, 90, 20, 50)),
    P("Photon Rain",            QJ(BOX, 5, 8, 70, 100, 30)),
    P("Slow Telegraph",         QJ(OSC, 2, 0.2, 50, 30, 55)),
    P("Octave Tunnel",          QJ(BOX, 12, 0.5, 40, 0, 70)),
    P("Microtonal Steps",       QJ(OSC, 2, 3, 60, 10, 50)),
    P("Neon Sign",              QJ(HYD, 4, 10, 60, 40, 45)),
    P("Quantum Arpeggio",       QJ(BOX, 12, 6, 70, 20, 60)),
    P("Laser Pump",             QJ(HYD, 9, 4, 100, 50, 55)),
    P("Zeno Freeze",            QJ(HYD, 7, 0.05, 50, 20, 50)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Heisenberg panel: measured in time (crisp, pitch-scattered) to
# measured in pitch (in tune, smeared in time), at the minimum uncertainty and far above it.
# ---------------------------------------------------------------------------------
HEISENBERG = [
    P("Uncertainty Cloud",      HE(50, 5, 4, 70, 50)),
    P("Measured in Time",       HE(0, 5, 6, 70, 50)),
    P("Measured in Pitch",      HE(100, 5, 4, 70, 50)),
    P("Minimum Uncertainty",    HE(50, 1, 4, 60, 45)),
    P("Quantum Shimmer",        HE(10, 15, 8, 100, 45)),
    P("Gabor Blur",             HE(90, 10, 8, 90, 55)),
    P("Wave Packet Rain",       HE(25, 8, 2, 100, 50)),
    P("Planck Storm",           HE(5, 30, 12, 100, 40)),
    P("Sharp Clicks",           HE(0, 1, 1, 50, 40)),
    P("Smeared Memory",         HE(100, 30, 10, 80, 60)),
    P("Particle or Wave",       HE(40, 3, 3, 60, 50)),
    P("Squeezed Light",         HE(70, 2, 6, 50, 45)),
    P("Electron Microscope",    HE(15, 3, 10, 40, 45)),
    P("Fuzzy Choir",            HE(65, 12, 12, 100, 55)),
    P("Tunnel Echo",            HE(95, 20, 3, 70, 50)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the String Theory panel. "T-Dual Pair A" and "B" sit at radii 0.5 and
# 2.0: by T-duality they sound exactly the same.
# ---------------------------------------------------------------------------------
STRINGS = [
    P("Closed String",          ST(110, 0.7, 1, 1.2, 40)),
    P("Self-Dual Radius",       ST(110, 1.0, 1, 1.5, 40)),
    P("T-Dual Pair A",          ST(130.8, 0.5, 1, 1.2, 40)),
    P("T-Dual Pair B",          ST(130.8, 2.0, 1, 1.2, 40)),
    P("Superstring Ten",        ST(80, 0.8, 6, 2.0, 40)),
    P("Bosonic Hum",            ST(55, 0.6, 2, 3.0, 35)),
    P("Compact Universe",       ST(220, 0.3, 3, 1.0, 40)),
    P("Large Extra Dimension",  ST(65, 3.5, 2, 2.5, 35)),
    P("Winding Modes",          ST(150, 2.5, 1, 1.0, 40)),
    P("Kaluza-Klein Tower",     ST(150, 0.4, 1, 1.0, 40)),
    P("Calabi-Yau Choir",       ST(98, 0.9, 6, 3.5, 35)),
    P("Graviton Whisper",       ST(300, 1.05, 4, 0.4, 35)),
    P("Brane Bells",            ST(440, 0.75, 3, 2.0, 30)),
    P("Planck Scale Pluck",     ST(800, 0.5, 2, 0.15, 45)),
    P("Cosmic String",          ST(40, 1.6, 5, 5.0, 30)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the QED panel: from the classical Thomson limit (heavy electrons, barely a
# shift) to hard backscatter and thick clouds that smear every note into a falling ladder.
# ---------------------------------------------------------------------------------
QED = [
    P("Compton 1923",           QE(2000, 90, 15, 0.5, 50)),
    P("Thomson Limit",          QE(20000, 90, 10, 0.5, 50)),
    P("Backscatter",            QE(1500, 180, 0, 0.3, 55)),
    P("Forward Glow",           QE(800, 25, 20, 0.6, 45)),
    P("Two Detectors",          QE(2500, 90, 45, 0.4, 55)),
    P("Thick Cloud",            QE(3000, 70, 20, 3.0, 50)),
    P("Comptonized",            QE(1200, 120, 30, 4.0, 45)),
    P("Light Electrons",        QE(300, 100, 25, 0.8, 45)),
    P("Heavy Muons",            QE(12000, 150, 15, 1.0, 50)),
    P("Klein-Nishina Dark",     QE(600, 160, 10, 0.4, 50)),
    P("Fine Structure",         QE(5000, 60, 5, 0.73, 40)),
    P("Positronium Haze",       QE(1000, 135, 40, 2.0, 40)),
    P("Gamma Ray Burst",        QE(400, 180, 0, 2.5, 55)),
    P("Feynman Diagram",        QE(2200, 110, 35, 1.2, 45), rate=0.6, depth=2, delay=12, mix=30),
    P("Vacuum Glow",            QE(4000, 45, 60, 1.5, 35)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Sabine panel: real kinds of rooms, including the two that started it
# all - Harvard's Fogg lecture hall (unusable, until Sabine hung cushions) and Boston
# Symphony Hall, the first hall designed with his equation (1900).
# ---------------------------------------------------------------------------------
SABINE = [
    P("Fogg Lecture Hall",      SA(20, 18, 9, "Plaster", "Wood Floor", "Plaster", 8, mix=45)),
    P("Fogg With Cushions",     SA(20, 18, 9, "Plaster", "Audience", "Plaster", 8, mix=40)),
    P("Symphony Hall 1900",     SA(38, 23, 18.5, "Plaster", "Audience", "Plaster", 15, mix=40)),
    P("Living Room",            SA(6, 4.5, 2.6, "Gypsum Board", "Carpet", "Gypsum Board", 2.5, mix=30)),
    P("Tiled Bathroom",         SA(3, 2.4, 2.5, "Marble / Tile", "Marble / Tile", "Plaster", 1.5, humidity=95, mix=40)),
    P("Concrete Stairwell",     SA(4, 3, 20, "Concrete", "Concrete", "Concrete", 6, mix=45)),
    P("Stone Cathedral",        SA(50, 30, 20, "Brick", "Marble / Tile", "Brick", 18, temp=12, mix=45)),
    P("Recording Booth",        SA(2.5, 2, 2.2, "Curtains", "Carpet", "Acoustic Tile", 1, mix=35)),
    P("School Gym",             SA(30, 20, 8, "Brick", "Wood Floor", "Concrete", 10, mix=40)),
    P("Wooden Chapel",          SA(16, 9, 7, "Wood Panel", "Wood Floor", "Wood Panel", 6, mix=40)),
    P("Glass Atrium",           SA(25, 25, 15, "Glass", "Marble / Tile", "Glass", 10, mix=40)),
    P("Open-Plan Office",       SA(30, 18, 3, "Gypsum Board", "Carpet", "Acoustic Tile", 8, mix=30)),
    P("Desert Hall",            SA(40, 30, 15, "Concrete", "Concrete", "Concrete", 12, humidity=10, temp=40, mix=40)),
    P("Tropical Hall",          SA(40, 30, 15, "Concrete", "Concrete", "Concrete", 12, humidity=100, temp=30, mix=40)),
    P("Parking Garage",         SA(50, 40, 3, "Concrete", "Concrete", "Concrete", 15, temp=8, mix=40)),
]

# ---------------------------------------------------------------------------------
# 15 presets for the Bohr panel: hydrogen's series, ionised helium (its 468.6 nm line is the
# one that convinced people Bohr was right), hot stars and cool nebulae.
# ---------------------------------------------------------------------------------
BOHR = [
    P("Hydrogen Balmer",        BO(1, "Balmer", 4000, 10000, 1.0, 40)),
    P("Lyman Ultraviolet",      BO(1, "Lyman", 1200, 15000, 0.8, 40)),
    P("Paschen Infrared",       BO(1, "Paschen", 12000, 10000, 1.2, 40)),
    P("Brackett Glow",          BO(1, "Brackett", 15000, 20000, 1.5, 35)),
    P("Pfund Deep Red",         BO(1, "Pfund", 18000, 30000, 2.0, 35)),
    P("Ionised Helium",         BO(2, "Paschen", 3000, 30000, 1.0, 40)),
    P("Pickering Series",       BO(2, "Brackett", 4000, 40000, 1.2, 40)),
    P("Lithium Ion",            BO(3, "Balmer", 500, 50000, 1.0, 40)),
    P("Cool Nebula",            BO(1, "Balmer", 3000, 4000, 2.5, 35)),
    P("Hot Star",               BO(1, "Balmer", 3000, 80000, 0.6, 40)),
    P("Rydberg Atom",           BO(1, "Pfund", 8000, 100000, 4.0, 35)),
    P("Spectral Bells",         BO(1, "Balmer", 6000, 20000, 3.0, 35)),
    P("Plasma Shimmer",         BO(4, "Brackett", 2000, 90000, 0.3, 40)),
    P("Quantum Harp",           BO(1, "Lyman", 800, 60000, 1.8, 40)),
    P("Old Quantum Theory",     BO(1, "Balmer", 4000, 10000, 1.0, 40), rate=0.5, depth=2, delay=12, mix=25),
]

HERE = os.path.dirname(os.path.abspath(__file__))
LEVELS = os.path.join(HERE, "preset_levels.json")   # master trims written by level matching

def all_presets():
    return ([("Harmony", n, v) for n, v in HARMONY] + [("Full", n, v) for n, v in FULL]
            + [("Propagation", n, v) for n, v in PROPAGATION] + [("Shapiro", n, v) for n, v in SHAPIRO]
            + [("Thermodynamics", n, v) for n, v in THERMO]
            + [("Phonons", n, v) for n, v in PHONONS] + [("Quantum", n, v) for n, v in QUANTUM]
            + [("Heisenberg", n, v) for n, v in HEISENBERG] + [("String", n, v) for n, v in STRINGS]
            + [("QED", n, v) for n, v in QED] + [("Sabine", n, v) for n, v in SABINE]
            + [("Bohr", n, v) for n, v in BOHR])

def generate():
    trims = json.load (open (LEVELS)) if os.path.exists (LEVELS) else {}
    out = []
    out.append ("#pragma once\n")
    out.append ("// GENERATED by tools/presets.py - edit that file, not this one.\n")
    out.append ("// 50 Harmony + 50 Full-plugin + 15 each of Propagation, Shapiro, Thermodynamics, Phonons, Quantum, Heisenberg, String, QED, Sabine, Bohr.")
    out.append ("// Unlisted parameters use their defaults;")
    out.append ("// the tuning reference is never touched by presets.\n")
    out.append ("#include <vector>\n")
    out.append ("struct PresetValue { const char* id; float value; };")
    out.append ("struct FactoryPreset { const char* name; const char* category; std::vector<PresetValue> values; };\n")
    out.append ("inline const std::vector<FactoryPreset>& factoryPresets()\n{")
    out.append ("    static const std::vector<FactoryPreset> list {")
    for cat, name, values in all_presets():
        v = dict (values)
        if name in trims:
            v["master"] = trims[name]
        items = ", ".join ('{ "%s", %sf }' % (k, repr (float (x))) for k, x in v.items())
        out.append ('        { "%s", "%s", { %s } },' % (name, cat, items))
    out.append ("    };")
    out.append ("    return list;")
    out.append ("}\n")
    path = os.path.join (HERE, "..", "Source", "FactoryPresets.h")
    open (path, "w").write ("\n".join (out))
    print ("wrote %s (%d presets, %d level-matched)" % (os.path.relpath (path), len (all_presets()), len (trims)))

if __name__ == "__main__":
    generate()
