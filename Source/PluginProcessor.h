#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ChorusEngine.h"
#include "HarmonyEngine.h"
#include "ChromaAnalyzer.h"
#include "UnisonEngine.h"
#include "OutputStage.h"
#include "PropagationEngine.h"
#include "ShapiroEngine.h"
#include "ThermoEngine.h"
#include "PhononEngine.h"
#include "QuantumEngine.h"
#include "HeisenbergEngine.h"
#include "StringEngine.h"
#include "QEDEngine.h"
#include "SabineEngine.h"
#include "BohrEngine.h"
#include "ParamInfo.h"
#include "FactoryPresets.h"

class ChorusAudioProcessor : public juce::AudioProcessor
{
public:
    ChorusAudioProcessor();
    ~ChorusAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // How long sound can still come out after the input stops: only the sections that are on
    // count, with their current Decay and Lifetime (a ringing mode needs ~8 of them to fall 70 dB)
    double getTailLengthSeconds() const override;
    static double maxTailSeconds();   // everything on, at its longest

    // Factory presets: program 0 is "Init" (all defaults), then the 100 presets
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    juce::String getProgramCategory (int index) const;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // For the chromesthesia map (UI thread only): copies out audio the plugin has
    // played since the last call. Returns how many samples were copied.
    int readVisualiserSamples (float* dest, int maxSamples);
    void discardVisualiserSamples();
    double getVisualiserSampleRate() const { return vizSampleRate.load(); }

    // Live physics readouts for the Propagation and Shapiro panels (any thread)
    struct PhysicsReadout
    {
        float propagationDelayMs = 0.0f, propagationPitchCents = 0.0f;
        float shapiroDelayMs = 0.0f, shapiroGapMs = 0.0f, shapiroMiss = 0.0f;
        float thermoParticleK = 0.0f;   // the particles' own (kinetic) temperature
    };
    PhysicsReadout getPhysicsReadout() const;

    // What the Propagation map and the Shapiro lens diagram draw (any thread)
    struct PhysicsScene
    {
        float sourceX = 0.0f, heardFromL = 0.0f, heardFromR = 0.0f;   // metres along the source's path
        float distance = 10.0f, travel = 20.0f, speed = 343.0f;
        bool stereo = true;
        float drift = 0.0f, impact = 0.5f;                            // Einstein radii
    };
    PhysicsScene getPhysicsScene() const;

    // The Phonons view: how strongly each mode rings, and the crystal's current settings
    struct PhononScene
    {
        std::array<float, PhononEngine::numModes> level {};
        float topHz = 1200.0f, massRatio = 2.5f;
    };
    PhononScene getPhononScene() const;

    // The Quantum Jumps view: the level the atom is in, its latest jump, how many jumps so far
    struct QuantumScene
    {
        int level = 0, lastFrom = 0, lastTo = 0, jumps = 0, atom = QuantumEngine::hydrogen;
        float pitchSemitones = 0.0f;
    };
    QuantumScene getQuantumScene() const;

    // The Heisenberg view: the latest grain's displacement in time (s) and speed, and how many so far
    struct HeisenbergScene { float timeOffset = 0.0f, speed = 1.0f; int emitted = 0; };
    HeisenbergScene getHeisenbergScene() const;

    // The String Theory view: every resonator's note and how strongly it rings, and the settings
    struct StringScene
    {
        std::array<float, StringEngine::numSlots> hz {}, level {};
        float tensionHz = 110.0f, radius = 0.7f;
        int dimensions = 1;
    };
    StringScene getStringScene() const;

    // The QED view: the loudest incoming partials (Hz, sine amplitude) and the current settings
    struct QEDScene
    {
        std::array<float, QEDEngine::numShown> hz {}, level {};
        int count = 0;
        float massHz = 2000.0f, angleDeg = 90.0f, apertureDeg = 15.0f, coupling = 0.5f;
        bool stereo = true;
    };
    QEDScene getQEDScene() const;

    // The Sabine view: how loud the reverberation is right now (dB), to draw its decay
    float getRoomLevelDb() const { return roomLevelDb.load(); }

    // The Bohr view: each line's pitch and how strongly it rings right now
    struct BohrScene { std::array<float, BohrEngine::numLines> hz {}, level {}; };
    BohrScene getBohrScene() const;

    // The Thermodynamics view: each particle's position (about +-1 = three typical swings at 3000 K) and how many are active
    std::array<float, ThermoEngine::maxParticles> getParticlePositions (int& activeCount) const;

    // Window size chosen by the user, as a fraction of the full design size (0 = not set yet).
    // Saved with the project. Message thread only.
    float getUiScale() const { return (float) apvts.state.getProperty ("uiScale", 0.0f); }
    void setUiScale (float scale) { apvts.state.setProperty ("uiScale", scale, nullptr); }

    // Which page of the window is showing (0 = Sound, 1 = Physics), saved with the project
    int getUiPage() const { return (int) apvts.state.getProperty ("uiPage", 0); }
    void setUiPage (int pageIndex) { apvts.state.setProperty ("uiPage", pageIndex, nullptr); }

private:
    ChorusEngine::Params readParams() const;

    std::array<std::atomic<float>*, ParamInfo::count> raw {};   // value pointers, in ParamInfo order
    int currentProgram = 0;
    ParamInfo::Values currentValues() const;

    void pushVisualiserSamples (const juce::AudioBuffer<float>& buffer, int numChannels);

    HarmonyEngine::Params readHarmonyParams() const;

    ChorusEngine engine;
    HarmonyEngine harmony;   // runs before the chorus, so the chorus thickens the harmony too
    UnisonEngine unison;     // after harmony, before the chorus
    OutputStage output;      // global Mix (against the untouched input) and Master
    juce::AudioBuffer<float> dryCopy;   // the untouched input, for the global Mix

    UnisonEngine::Params readUnisonParams() const;
    OutputStage::Params readOutputParams() const;

    PropagationEngine propagation;   // after the chorus: the sound travels to you
    ShapiroEngine shapiro;           // then passes a heavy mass on the way
    ThermoEngine thermo;             // after the chorus, before Propagation: Brownian motion
    std::atomic<float> thermoKelvin { 0.0f };
    std::array<std::atomic<float>, ThermoEngine::maxParticles> particlePos {};
    std::atomic<int> particleCount { 0 };
    std::atomic<float> sceneSourceX { 0.0f }, sceneHeardL { 0.0f }, sceneHeardR { 0.0f }, sceneDistance { 10.0f },
                       sceneTravel { 20.0f }, sceneSpeed { 343.0f }, sceneDrift { 0.0f }, sceneImpact { 0.5f };
    std::atomic<bool> sceneStereo { true };
    PhononEngine phonons;            // after Thermodynamics: the crystal rings
    QuantumEngine quantum;           // then the quantum jumps in pitch
    HeisenbergEngine heisenberg;     // then every grain is measured, and disturbed
    std::atomic<float> heisTime { 0.0f }, heisSpeed { 1.0f };
    std::atomic<int> heisEmitted { 0 };
    StringEngine strings;            // then the string rings
    std::array<std::atomic<float>, StringEngine::numSlots> stringHz {}, stringLevel {};
    std::atomic<float> stringTension { 110.0f }, stringRadius { 0.7f };
    std::atomic<int> stringDims { 1 };
    QEDEngine qed;                   // then the sound scatters off electrons
    std::array<std::atomic<float>, QEDEngine::numShown> qedHz {}, qedLevel {};
    std::atomic<int> qedCount { 0 };
    std::atomic<float> qedMass { 2000.0f }, qedAngle { 90.0f }, qedAperture { 15.0f }, qedCoupling { 0.5f };
    SabineEngine room;               // then the sound fills a room (after QED, before Propagation)
    std::atomic<float> roomLevelDb { -120.0f };
    BohrEngine atom;                 // the atom glows (after QED, before the room)
    std::array<std::atomic<float>, BohrEngine::numLines> bohrHz {}, bohrLevel {};
    std::array<std::atomic<float>, PhononEngine::numModes> phononLevel {};
    std::atomic<float> phononTop { 1200.0f }, phononRatio { 2.5f }, quantumPitch { 0.0f };
    std::atomic<int> quantumLevel { 0 }, quantumFrom { 0 }, quantumTo { 0 }, quantumJumps { 0 }, quantumAtom { 1 };
    std::atomic<float> propDelayMs { 0.0f }, propPitchCents { 0.0f }, shapDelayMs { 0.0f }, shapGapMs { 0.0f }, shapMiss { 0.0f };

    // Lock-free hand-off of output audio from the audio thread to the UI
    static constexpr int vizFifoSize = 1 << 16;
    juce::AbstractFifo vizFifo { vizFifoSize };
    std::vector<float> vizBuffer = std::vector<float> ((size_t) vizFifoSize, 0.0f);
    std::atomic<double> vizSampleRate { 44100.0 };
    std::atomic<bool> snapPending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessor)
};
