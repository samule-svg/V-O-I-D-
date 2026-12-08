#pragma once

// Quantum jumps: the pitch of the sound is the energy level of an atom, and the atom makes
// sudden, random quantum jumps between its levels. No JUCE dependency, so it can be unit-
// tested (see tests/QuantumEngineTests.cpp).
//
// The atom has five levels (0 = ground). Their energies follow one of three textbook ladders,
// scaled so the top level is 1:
//   Oscillator  E_n ~ n           evenly spaced; only one-step jumps are allowed (the selection rule)
//   Hydrogen    E_n ~ 1 - 1/n^2   the Rydberg ladder: a big first step, levels crowding at the top
//   Box         E_n ~ n^2         a particle in a box: the steps widen as you climb
// Level n plays the sound Step x E_n semitones higher, through the same phase-vocoder shifter
// as the Harmony panel (so every note of a chord lands exactly on pitch; ~32 ms latency).
// Jumps are instantaneous: the pitch leaps at the next 10 ms frame, it never glides.
//
// Jumps follow Einstein's rates. Falling from n to m happens at A = Rate x (dE / dE_first)^3
// (spontaneous emission grows with the cube of the energy released), capped at 200 jumps a
// second so the pitch stays a pitch rather than a buzz. Pump keeps the atom
// excited: each upward jump happens at Pump^(n - m) times the matching downward rate, so the
// atom spends a fraction proportional to Pump^n of its time in level n (detailed balance with
// the pump as a bath). Pump 0 = the atom falls to the ground state and stays there.
//
// Every downward jump emits a photon: a short tone whose frequency is proportional to the
// energy released (E = h f), from about 70 Hz for the smallest steps to 3 kHz for the largest.
// The sound is what excites the atom, so photons are as loud as the sound feeding it: play
// harder and they glow brighter; in silence there are none.
//
//   Atom: Oscillator / Hydrogen / Box   Step 0..12 semitones   Rate 0.05..20 jumps/s
//   Pump 0..1   Photon 0..1   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "HarmonyEngine.h"

class QuantumEngine
{
public:
    static constexpr int   numLevels = 5;
    enum Atom { oscillator = 0, hydrogen = 1, box = 2, numAtoms = 3 };
    static constexpr float maxStepSemitones = 12.0f;
    static constexpr float minRateHz = 0.05f, maxRateHz = 20.0f;
    static constexpr double photonTopHz = 3000.0;    // photon frequency when the whole ladder is released at once
    static constexpr double photonSeconds = 0.12;    // how long a photon rings
    static constexpr double maxTransitionRate = 200.0;   // jumps per second, for any one transition
    static constexpr int   maxChannels = 2;

    struct Params
    {
        bool  enabled = false;
        int   atom = hydrogen;
        float stepSemitones = 7.0f;
        float rateHz = 1.5f;
        float pump = 0.5f;
        float photon = 0.3f;
        float mix = 0.5f;
    };

    // ---- The physics, as plain functions -------------------------------------------------------

    // Energy of level n (0 = ground .. numLevels-1 = top), scaled 0..1
    static double energy (int atom, int n)
    {
        const double q = (double) (n + 1), top = (double) numLevels;
        switch (atom)
        {
            case oscillator: return (double) n / (top - 1.0);
            case box:        return (q * q - 1.0) / (top * top - 1.0);
            default:         return (1.0 - 1.0 / (q * q)) / (1.0 - 1.0 / (top * top));
        }
    }

    static bool allowed (int atom, int from, int to) { return from != to && (atom != oscillator || std::abs (from - to) == 1); }

    // Rate of the jump from 'from' to 'to' (per second)
    static double jumpRate (int atom, int from, int to, double rateHz, double pump)
    {
        if (! allowed (atom, from, to))
            return 0.0;
        const int hi = std::max (from, to), lo = std::min (from, to);
        const double dE = energy (atom, hi) - energy (atom, lo), dFirst = energy (atom, 1) - energy (atom, 0);
        const double down = std::min (maxTransitionRate, rateHz * std::pow (dE / dFirst, 3.0));
        return to < from ? down : down * std::pow (pump, (double) (hi - lo));
    }

    static double pitchRatio (int atom, int n, double stepSemitones)
    {
        return std::pow (2.0, stepSemitones * energy (atom, n) / 12.0);
    }

    static double photonHz (int atom, int from, int to) { return photonTopHz * std::abs (energy (atom, from) - energy (atom, to)); }

    // ---- Audio ---------------------------------------------------------------------------------

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        HarmonyEngine::Params on;
        on.enabled = true;
        shifter.setParams (on);
        shifter.prepare (sr, channels);
        shifter.snapToTarget();
        prepared = true;
        mixStep = (float) (1.0 / (0.03 * sr));
        photonDecay = std::exp (-1.0 / (photonSeconds / 4.6 * sr));   // ~ -40 dB after photonSeconds
        envAttack = 1.0 - std::exp (-1.0 / (0.005 * sr));
        envRelease = 1.0 - std::exp (-1.0 / (0.25 * sr));
        reset();
    }

    void reset()
    {
        shifter.reset();
        levelNow = 0;
        rng = 0x2545F4914F6CDD1DULL;
        photonAmp = 0.0;
        inputLevel = 0.0;
        jumps = 0;
        current = target;
        mixLevel = target.enabled ? 1.0f : 0.0f;
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.atom = std::clamp (p.atom, 0, numAtoms - 1);
        target.stepSemitones = std::clamp (finiteOr (p.stepSemitones, 7.0f), 0.0f, maxStepSemitones);
        target.rateHz = std::clamp (finiteOr (p.rateHz, 1.5f), minRateHz, maxRateHz);
        target.pump = std::clamp (finiteOr (p.pump, 0.0f), 0.0f, 1.0f);
        target.photon = std::clamp (finiteOr (p.photon, 0.0f), 0.0f, 1.0f);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        current = target;
        mixLevel = target.enabled ? 1.0f : 0.0f;
    }

    // For tests: put the atom in a given level (it keeps jumping from there)
    void forceLevel (int n) { levelNow = std::clamp (n, 0, numLevels - 1); }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (! prepared)
            return;
        numChannels = std::min (numChannels, channels);

        for (int i = 0; i < numSamples; ++i)
        {
            step (mixLevel, target.enabled ? 1.0f : 0.0f);
            step (current.mix, target.mix);
            step (current.photon, target.photon);
            current.atom = target.atom;
            current.stepSemitones = target.stepSemitones;   // steps are quantised: they change at once
            current.rateHz = target.rateHz;
            current.pump = target.pump;

            maybeJump();   // the atom lives on whether or not you are listening

            // How loud the sound feeding the atom is (sets how bright its photons are)
            {
                float x = channelData[0][i];
                if (numChannels > 1)
                    x = 0.5f * (x + channelData[1][i]);
                const double a = std::isfinite (x) ? std::abs ((double) x) : 0.0;
                inputLevel += (a > inputLevel ? envAttack : envRelease) * (a - inputLevel);
            }

            // The photon: a decaying tone at its own frequency
            float photonSample = 0.0f;
            if (photonAmp > 1.0e-5)
            {
                photonPhase += photonInc;
                if (photonPhase > 6.283185307179586) photonPhase -= 6.283185307179586;
                photonSample = (float) (photonAmp * std::sin (photonPhase));
                photonAmp *= photonDecay;
            }

            if (mixLevel <= 0.0f && ! target.enabled)
            {
                shifterIdle = true;   // off: the shifter rests and the audio is untouched
                continue;
            }
            if (shifterIdle)
            {
                shifter.reset();
                shifterIdle = false;
            }

            // The shifter adds its shifted copy to what it is given: give it the input, keep the difference
            shifter.setFreeShift ((float) getPitchSemitones());
            float frame[maxChannels] = { 0.0f, 0.0f };
            float* frames[maxChannels] = { &frame[0], &frame[1] };
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float x = channelData[ch][i];
                frame[ch] = std::isfinite (x) ? x : 0.0f;
            }
            float dry[maxChannels] = { frame[0], frame[1] };
            shifter.process (frames, numChannels, 1);

            const float w = current.mix * mixLevel;
            const float photonOut = photonSample * current.photon * (float) inputLevel * mixLevel;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float wet = frame[ch] - dry[ch];
                channelData[ch][i] = channelData[ch][i] * (1.0f - w) + wet * w + photonOut;
            }
        }
    }

    // For the panel's level diagram and readout
    int getLevel() const { return levelNow; }
    int getJumpCount() const { return jumps; }            // counts every jump
    int getLastJumpFrom() const { return lastFrom; }
    int getLastJumpTo() const { return lastTo; }
    double getPitchSemitones() const { return (double) current.stepSemitones * energy (current.atom, levelNow); }
    int getAtom() const { return current.atom; }

private:
    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    void step (float& v, float t) const
    {
        const float d = t - v;
        v = std::abs (d) <= mixStep ? t : v + std::copysign (mixStep, d);
    }

    double uniform()
    {
        rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
        return (double) ((rng * 0x2545F4914F6CDD1DULL) >> 11) * (1.0 / 9007199254740992.0);
    }

    // A continuous-time Markov chain, simulated exactly (Gillespie): within each sample the atom
    // waits an exponentially distributed time before each jump, so several jumps can happen in
    // one sample when the rates are high
    void maybeJump()
    {
        double timeLeft = 1.0 / sr;
        for (int guard = 0; guard < 16; ++guard)
        {
            std::array<double, numLevels> rates {};
            double total = 0.0;
            for (int to = 0; to < numLevels; ++to)
            {
                rates[(size_t) to] = jumpRate (current.atom, levelNow, to, (double) current.rateHz, (double) current.pump);
                total += rates[(size_t) to];
            }
            if (total <= 0.0)
                return;
            double u = uniform();
            while (u <= 1.0e-300) u = uniform();
            const double wait = -std::log (u) / total;
            if (wait > timeLeft)
                return;
            timeLeft -= wait;
            jumpTo (rates, total);
        }
    }

    void jumpTo (const std::array<double, numLevels>& rates, double total)
    {
        double pick = uniform() * total;
        int to = 0;
        for (; to < numLevels - 1; ++to)
        {
            pick -= rates[(size_t) to];
            if (pick < 0.0 && rates[(size_t) to] > 0.0)
                break;
        }
        if (rates[(size_t) to] <= 0.0)
            return;

        if (to < levelNow)   // falling: emit a photon carrying the energy away
        {
            photonInc = 6.283185307179586 * photonHz (current.atom, levelNow, to) / sr;
            photonAmp = 1.0;
        }
        lastFrom = levelNow;
        lastTo = to;
        levelNow = to;
        ++jumps;
    }

    Params target, current;
    HarmonyEngine shifter;
    double sr = 44100.0;
    double photonAmp = 0.0, photonPhase = 0.0, photonInc = 0.0, photonDecay = 0.0;
    double inputLevel = 0.0, envAttack = 0.0, envRelease = 0.0;
    std::uint64_t rng = 0x2545F4914F6CDD1DULL;
    float mixStep = 0.0f, mixLevel = 0.0f;
    int channels = 2, levelNow = 0, jumps = 0, lastFrom = 0, lastTo = 0;
    bool prepared = false, shifterIdle = true;
};
