// Unit tests for the chromesthesia map's note analysis. No JUCE needed.

#include "ChromaAnalyzer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", std::string (msg).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

static double noteHz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

static void feedTones (ChromaAnalyzer& a, double sr, const std::vector<double>& freqs, float amp, int samples)
{
    std::vector<float> buf ((size_t) samples, 0.0f);
    for (size_t i = 0; i < buf.size(); ++i)
        for (double f : freqs)
            buf[i] += amp * (float) std::sin (2.0 * 3.141592653589793 * f * (double) i / sr);
    a.pushSamples (buf.data(), (int) buf.size());
}

static void testPitchClassOf()
{
    std::puts ("frequencies map to the right note names");
    CHECK (ChromaAnalyzer::pitchClassOf (440.0f) == 9, "440 Hz is A");
    CHECK (ChromaAnalyzer::pitchClassOf (261.63f) == 0, "261.63 Hz is C");
    CHECK (ChromaAnalyzer::pitchClassOf (27.5f) == 9, "27.5 Hz (lowest piano A) is A");
    CHECK (ChromaAnalyzer::pitchClassOf (4186.0f) == 0, "4186 Hz (highest piano C) is C");
    CHECK (ChromaAnalyzer::pitchClassOf (452.0f) == 9, "452 Hz is still nearest to A");
    CHECK (ChromaAnalyzer::pitchClassOf (454.0f) == 10, "454 Hz is nearest to A#");
    const int veryLow = ChromaAnalyzer::pitchClassOf (5.0f);
    CHECK (veryLow >= 0 && veryLow < 12, "sub-audio frequencies still give a valid note");
    for (int midi = 21; midi <= 108; ++midi)
        CHECK (ChromaAnalyzer::pitchClassOf ((float) noteHz (midi)) == midi % 12,
               "every piano key gets its own note, key " + std::to_string (midi));
}

static void testColours()
{
    std::puts ("each note has its own colour; fifths are neighbours");
    std::set<float> hues;
    for (int pc = 0; pc < 12; ++pc)
    {
        const float h = ChromaAnalyzer::hueOf (pc);
        CHECK (h >= 0.0f && h < 1.0f, "hue must be in 0..1");
        hues.insert (h);
        // A perfect fifth up (7 semitones) is exactly one colour step around the wheel
        const float next = ChromaAnalyzer::hueOf (pc + 7);
        const float diff = std::fmod (next - h + 1.0f, 1.0f);
        CHECK (std::abs (diff - 1.0f / 12.0f) < 1.0e-6f, "a fifth up should be the next colour");
    }
    CHECK (hues.size() == 12, "all 12 notes must have different colours");
    CHECK (ChromaAnalyzer::hueOf (0) == 0.0f, "C is red");
    CHECK (std::string (ChromaAnalyzer::noteName (9)) == "A", "note name 9 is A");
    CHECK (std::string (ChromaAnalyzer::noteName (-3)) == "A", "negative indexes wrap safely");
}

static void testSilence()
{
    std::puts ("silence lights up nothing");
    ChromaAnalyzer a;
    a.setSampleRate (48000.0);
    feedTones (a, 48000.0, {}, 0.0f, a.getFftSize());
    a.analyse();
    for (int pc = 0; pc < 12; ++pc)
        CHECK (a.getChroma (pc) == 0.0f, "no colour in silence");
    CHECK (a.getLevelDbAt (1000.0f) <= ChromaAnalyzer::floorDb + 1.0f, "level is at the floor");
}

static void testSingleNotes()
{
    std::puts ("every single note is detected, across octaves and sample rates");
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int midi = 45; midi <= 96; ++midi)   // A2 (110 Hz) .. C7 (2093 Hz)
        {
            ChromaAnalyzer a;
            a.setSampleRate (sr);
            feedTones (a, sr, { noteHz (midi) }, 0.5f, a.getFftSize());
            a.analyse();
            const int got = a.getDominantPitchClass();
            CHECK (got == midi % 12, "sr " + std::to_string ((int) sr) + " key " + std::to_string (midi)
                                     + " expected " + ChromaAnalyzer::noteName (midi) + " got " + ChromaAnalyzer::noteName (got));
        }
}

static void testChord()
{
    std::puts ("a C major chord lights up C, E and G most");
    ChromaAnalyzer a;
    a.setSampleRate (48000.0);
    feedTones (a, 48000.0, { noteHz (60), noteHz (64), noteHz (67) }, 0.25f, a.getFftSize());
    a.analyse();

    std::vector<int> order (12);
    for (int i = 0; i < 12; ++i) order[(size_t) i] = i;
    std::sort (order.begin(), order.end(), [&] (int x, int y) { return a.getChroma (x) > a.getChroma (y); });
    std::set<int> top3 (order.begin(), order.begin() + 3);
    CHECK (top3 == std::set<int> ({ 0, 4, 7 }), "top three notes should be C, E, G");
    CHECK (a.getChroma (order[3]) < a.getChroma (order[2]) * 0.8f, "other notes should be clearly dimmer");
}

static void testLevels()
{
    std::puts ("levels read correctly in dB");
    ChromaAnalyzer a;
    a.setSampleRate (48000.0);
    const double f = 64.0 * 48000.0 / 8192.0;   // 375 Hz: exactly on an FFT bin
    feedTones (a, 48000.0, { f }, 1.0f, a.getFftSize());
    a.analyse();
    const float db = a.getLevelDbAt ((float) f);
    CHECK (std::abs (db) < 0.5f, "full-scale sine should read about 0 dB, got " + std::to_string (db));
    CHECK (a.getChroma (ChromaAnalyzer::pitchClassOf ((float) f)) > 0.95f, "full-scale note should be nearly full brightness");

    ChromaAnalyzer quiet;
    quiet.setSampleRate (48000.0);
    feedTones (quiet, 48000.0, { f }, 0.01f, quiet.getFftSize());   // -40 dB
    quiet.analyse();
    const float qdb = quiet.getLevelDbAt ((float) f);
    CHECK (std::abs (qdb + 40.0f) < 1.0f, "-40 dB sine should read about -40 dB, got " + std::to_string (qdb));
    CHECK (quiet.getChroma (ChromaAnalyzer::pitchClassOf ((float) f)) < 0.5f, "a quiet note should glow dimly");
}

static void testNoSmearing()
{
    std::puts ("a loud note doesn't smear colour across the whole spectrum");
    ChromaAnalyzer a;
    a.setSampleRate (48000.0);
    feedTones (a, 48000.0, { 1003.7 }, 1.0f, a.getFftSize());   // loud, between FFT bins
    a.analyse();
    const float far = a.getLevelDbAt (3000.0f);
    CHECK (far < -90.0f, "nothing should show up 2 kHz away, got " + std::to_string (far) + " dB");
}

static void testPeakColouring()
{
    std::puts ("every pixel of a note's line gets that note's colour (no stripes)");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int midi : { 43, 55, 60, 67, 79, 91 })
        {
            ChromaAnalyzer a;
            a.setSampleRate (sr);
            const double f = noteHz (midi);
            feedTones (a, sr, { f }, 0.5f, a.getFftSize());
            a.analyse();
            // Rows across the visible width of the line (where it's within 30 dB of its peak)
            const float peakDb = a.getLevelDbAt ((float) f);
            for (double cents = -60.0; cents <= 60.0; cents += 5.0)
            {
                const float hz = (float) (f * std::pow (2.0, cents / 1200.0));
                if (a.getLevelDbAt (hz) < peakDb - 30.0f)
                    continue;
                const int pc = ChromaAnalyzer::pitchClassOf (a.getPeakHzNear (hz));
                CHECK (pc == midi % 12, "sr " + std::to_string ((int) sr) + " key " + std::to_string (midi)
                                        + " at " + std::to_string ((int) cents) + " cents coloured as "
                                        + ChromaAnalyzer::noteName (pc));
            }
            CHECK (std::abs (a.getPeakHzNear ((float) f) - (float) f) < (float) f * 0.003f,
                   "peak frequency should be found within 5 cents");
        }
    ChromaAnalyzer silent;
    silent.analyse();
    CHECK (silent.getPeakHzNear (1000.0f) > 0.0f, "silence gives a sane frequency");
    CHECK (silent.getPeakHzNear (1.0f) == 1.0f && silent.getPeakHzNear (1.0e6f) == 1.0e6f, "out-of-range is passed through");
}

static void testFadeOut()
{
    std::puts ("colours fade smoothly when the sound stops");
    ChromaAnalyzer a;
    a.setSampleRate (48000.0);
    feedTones (a, 48000.0, { 440.0 }, 0.5f, a.getFftSize());
    a.analyse();
    const float start = a.getChroma (9);
    feedTones (a, 48000.0, {}, 0.0f, a.getFftSize());
    a.analyse();
    const float after1 = a.getChroma (9);
    CHECK (after1 > 0.0f && after1 < start, "should dim, not vanish instantly");
    for (int i = 0; i < 60; ++i) a.analyse();
    CHECK (a.getChroma (9) < 0.01f, "should be dark after about 2 seconds");
}

static void testOutOfRangeLookups()
{
    std::puts ("odd inputs are handled safely");
    ChromaAnalyzer a;
    a.setSampleRate (0.0);          // ignored
    a.setSampleRate (-5.0);         // ignored
    CHECK (a.getSampleRate() == 44100.0, "bad sample rates are ignored");
    a.analyse();
    CHECK (a.getLevelDbAt (-10.0f) == ChromaAnalyzer::floorDb, "negative frequency");
    CHECK (a.getLevelDbAt (1.0e6f) == ChromaAnalyzer::floorDb, "frequency above Nyquist");
    CHECK (a.getChroma (25) == a.getChroma (1), "note index wraps");

    // Changing sample rate mid-stream must not crash or read out of bounds
    for (double sr : { 48000.0, 192000.0, 22050.0, 96000.0 })
    {
        a.setSampleRate (sr);
        feedTones (a, sr, { 440.0 }, 0.5f, 1000);
        a.analyse();
        CHECK (a.getLevelDbAt (440.0f) <= 0.5f, "level stays sane after rate change");
    }
    CHECK (ChromaAnalyzer().getFftSize() == 8192 && [] { ChromaAnalyzer x; x.setSampleRate (96000.0); return x.getFftSize(); }() == 16384,
           "FFT size grows with sample rate");
}


static void testReferencePitch()
{
    std::puts ("the reference pitch (A4) moves every note name with it");
    // Pure helpers
    CHECK (ChromaAnalyzer::pitchClassOf (432.0f, 432.0f) == 9, "432 Hz is A when A4 = 432");
    CHECK (std::abs (ChromaAnalyzer::centsFromNearestNote (432.0f, 440.0f) + 31.77f) < 0.05f,
           "432 Hz is 31.8 cents flat of A440");
    CHECK (std::abs (ChromaAnalyzer::centsFromNearestNote (445.0f, 440.0f) - 19.56f) < 0.05f,
           "445 Hz is 19.6 cents sharp of A440");
    CHECK (std::abs (ChromaAnalyzer::cFrequency (4) - 261.626f) < 0.01f, "C4 is 261.63 Hz at A440");
    CHECK (std::abs (ChromaAnalyzer::cFrequency (4, 432.0f) - 256.87f) < 0.01f, "C4 is 256.87 Hz at A432");

    // A tone 60 cents above A440 reads as A# at 440, but as A once A4 is set to that tone
    const float tone = 440.0f * std::pow (2.0f, 0.6f / 12.0f);
    CHECK (ChromaAnalyzer::pitchClassOf (tone, 440.0f) == 10, "+60 cents reads as A# at A440");
    CHECK (ChromaAnalyzer::pitchClassOf (tone, tone) == 9, "and as A when A4 = that tone");

    // Whole analyzer: a band tuned to A = 452 Hz (+47 cents), playing every note A2..C7.
    // At 440 these sit right on note boundaries; with the reference set they are exact.
    const double sr = 48000.0, ref = 452.0;
    for (int midi = 45; midi <= 96; ++midi)
    {
        ChromaAnalyzer a;
        a.setSampleRate (sr);
        a.setReferenceHz ((float) ref);
        const double f = ref * std::pow (2.0, (midi - 69) / 12.0);
        feedTones (a, sr, { f }, 0.5f, a.getFftSize());
        a.analyse();
        CHECK (a.getDominantPitchClass() == midi % 12, "A=452: key " + std::to_string (midi) + " named "
                                                       + ChromaAnalyzer::noteName (a.getDominantPitchClass()));
        const float c = a.getDominantCents();
        CHECK (std::isfinite (c) && std::abs (c) < 3.0f, "A=452: key " + std::to_string (midi)
                                                          + " should read in tune, got " + std::to_string (c) + " cents");
    }

    // Reading how far off a note is: play 445 Hz against A440 -> about +19.6 cents
    for (double f : { 445.0, 222.5, 890.0 })
    {
        ChromaAnalyzer a;
        a.setSampleRate (sr);
        feedTones (a, sr, { f }, 0.5f, a.getFftSize());
        a.analyse();
        const float c = a.getDominantCents();
        CHECK (std::isfinite (c) && std::abs (c - 19.56f) < 1.5f,
               std::to_string ((int) f) + " Hz should read +19.6 cents, got " + std::to_string (c));
    }

    // Limits and silence
    ChromaAnalyzer a;
    a.setReferenceHz (300.0f);
    CHECK (a.getReferenceHz() == ChromaAnalyzer::minReferenceHz, "reference is clamped low");
    a.setReferenceHz (900.0f);
    CHECK (a.getReferenceHz() == ChromaAnalyzer::maxReferenceHz, "reference is clamped high");
    a.analyse();
    CHECK (std::isnan (a.getDominantCents()), "no cents reading in silence");
}

int main()
{
    testPitchClassOf();
    testColours();
    testSilence();
    testSingleNotes();
    testChord();
    testLevels();
    testNoSmearing();
    testPeakColouring();
    testFadeOut();
    testReferencePitch();
    testOutOfRangeLookups();

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
