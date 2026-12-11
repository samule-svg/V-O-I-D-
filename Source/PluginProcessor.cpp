#include "PluginProcessor.h"
#include "PluginEditor.h"

ChorusAudioProcessor::ChorusAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    // Cache every parameter's value pointer, in ParamInfo order
    for (int i = 0; i < ParamInfo::count; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (ParamInfo::specs()[(size_t) i].id);
        jassert (raw[(size_t) i] != nullptr);   // every ParamInfo ID must exist
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout ChorusAudioProcessor::createLayout()
{
    using namespace juce;
    using E = ChorusEngine;
    using Attr = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    // ---- How values are shown (and typed in) ---------------------------------
    auto fixed = [] (int decimals, const char* unit)
    {
        return [decimals, unit] (float v, int) { return String (v, decimals) + " " + unit; };
    };
    auto hz = [] (float v)
    {
        return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                            : String (roundToInt (v)) + " Hz";
    };
    // Accepts "1.2k", "1200", "1.2 kHz", "off", "+45", "-6 dB" ...
    auto parse = [] (float offValue)
    {
        return [offValue] (const String& text)
        {
            const auto t = text.trim().toLowerCase();
            if (t.startsWith ("off"))
                return offValue;
            float v = t.retainCharacters ("0123456789.-+").getFloatValue();
            if (t.containsChar ('k'))
                v *= 1000.0f;
            return v;
        };
    };
    const auto degree = String::fromUTF8 ("\xc2\xb0");

    // ---- Modulation (version 1: unchanged since the first release) ----------
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rate", 1 }, "Rate",
        NormalisableRange<float> (E::minRateHz, E::maxRateHz, 0.01f, 0.5f), 0.8f,
        Attr().withStringFromValueFunction (fixed (2, "Hz")).withValueFromStringFunction (parse (0.8f))));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
        NormalisableRange<float> (0.0f, E::maxDepthMs, 0.01f), 3.0f,
        Attr().withStringFromValueFunction (fixed (1, "ms")).withValueFromStringFunction (parse (0.0f))));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "delay", 1 }, "Delay",
        NormalisableRange<float> (E::minBaseDelayMs, E::maxBaseDelayMs, 0.01f), 12.0f,
        Attr().withStringFromValueFunction (fixed (1, "ms")).withValueFromStringFunction (parse (12.0f))));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "feedback", 1 }, "Feedback",
        NormalisableRange<float> (-E::maxFeedback, E::maxFeedback, 0.01f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  const int percent = roundToInt (v * 100.0f);
                  return (percent > 0 ? "+" : "") + String (percent) + " %";
              })
              .withValueFromStringFunction ([] (const String& t)
              {
                  return t.retainCharacters ("0123456789.-+").getFloatValue() / 100.0f;
              })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width",
        NormalisableRange<float> (0.0f, 180.0f, 1.0f), 90.0f,
        Attr().withStringFromValueFunction ([degree] (float v, int) { return String (roundToInt (v)) + degree; })
              .withValueFromStringFunction (parse (90.0f))));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })
              .withValueFromStringFunction (parse (0.0f))));

    // ---- Tone (version 2: added later, so hosts keep the old ones in place) --
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 2 }, "Drive",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return v <= 0.0f ? String ("Off") : String (roundToInt (v)) + " %"; })
              .withValueFromStringFunction (parse (0.0f))));

    NormalisableRange<float> lowCutRange (E::minLowCutHz, E::maxLowCutHz, 1.0f);
    lowCutRange.setSkewForCentre (140.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 2 }, "Low Cut",
        lowCutRange, E::minLowCutHz,
        Attr().withStringFromValueFunction ([hz] (float v, int) { return v <= E::minLowCutHz ? String ("Off") : hz (v); })
              .withValueFromStringFunction (parse (E::minLowCutHz))));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "midcut", 2 }, "Mid Cut",
        NormalisableRange<float> (0.0f, E::maxMidCutDb, 0.1f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return v <= 0.0f ? String ("Off") : "-" + String (v, 1) + " dB"; })
              .withValueFromStringFunction ([] (const String& t)
              {
                  return t.trim().toLowerCase().startsWith ("off") ? 0.0f
                       : std::abs (t.retainCharacters ("0123456789.").getFloatValue());
              })));

    // Version 3: added after Drive and the cut filters
    NormalisableRange<float> midFreqRange (E::minMidFreqHz, E::maxMidFreqHz, 1.0f);
    midFreqRange.setSkewForCentre (1000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "midfreq", 3 }, "Mid Freq",
        midFreqRange, E::defaultMidFreqHz,
        Attr().withStringFromValueFunction ([hz] (float v, int) { return hz (v); })
              .withValueFromStringFunction (parse (E::defaultMidFreqHz))));

    NormalisableRange<float> highCutRange (E::minHighCutHz, E::maxHighCutHz, 10.0f);
    highCutRange.setSkewForCentre (4500.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 2 }, "High Cut",
        highCutRange, E::maxHighCutHz,
        Attr().withStringFromValueFunction ([hz] (float v, int) { return v >= E::maxHighCutHz ? String ("Off") : hz (v); })
              .withValueFromStringFunction (parse (E::maxHighCutHz))));

    // ---- Harmony (version 4): the HARMONY column of a Whammy-style pedal --------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "harmony", 4 }, "Harmony", false));

    StringArray intervalNames;
    for (const auto& iv : HarmonyEngine::intervals())
    {
        auto describe = [] (int semis, const char* name)
        {
            return String (semis < 0 ? "Down " : "Up ") + name;
        };
        intervalNames.add (describe (iv.heelSemitones, iv.heelName) + " / " + describe (iv.toeSemitones, iv.toeName));
    }
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "harmonyinterval", 4 }, "Harmony Interval",
                                                         intervalNames, 0));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "harmonypedal", 4 }, "Harmony Pedal",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  return v <= 0.0f ? String ("Heel") : v >= 100.0f ? String ("Toe") : String (roundToInt (v)) + " %";
              })
              .withValueFromStringFunction ([] (const String& t)
              {
                  const auto l = t.trim().toLowerCase();
                  return l.startsWith ("heel") ? 0.0f : l.startsWith ("toe") ? 100.0f
                       : t.retainCharacters ("0123456789.").getFloatValue();
              })));

    // ---- Map (version 5): tuning reference used to name and colour notes --------
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "reference", 5 }, "Reference A4",
        NormalisableRange<float> (ChromaAnalyzer::minReferenceHz, ChromaAnalyzer::maxReferenceHz, 0.1f), 440.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " Hz"; })
              .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); })));

    // ---- Unison (version 6) -----------------------------------------------------
    auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    auto number = [] (const String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); };
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "unison", 6 }, "Unison", false));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "unisonvoices", 6 }, "Unison Voices",
        UnisonEngine::minVoices, UnisonEngine::maxVoices, 4,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + " voices"; })
                                     .withValueFromStringFunction ([] (const String& t) { return t.getIntValue(); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "unisondetune", 6 }, "Unison Detune",
        NormalisableRange<float> (0.0f, UnisonEngine::maxDetuneCents, 0.1f), 12.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " cents"; })
              .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "unisonspread", 6 }, "Unison Spread",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "unisonblend", 6 }, "Unison Blend",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Output (version 6): global Mix against the untouched input, and Master --
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "globalmix", 6 }, "Global Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "master", 6 }, "Master",
        NormalisableRange<float> (OutputStage::minMasterDb, OutputStage::maxMasterDb, 0.1f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  const float r = std::round (v * 10.0f) / 10.0f;
                  return (r > 0.0f ? "+" : "") + String (r, 1) + " dB";
              })
              .withValueFromStringFunction (number)));

    // ---- Propagation (version 7): finite speed of sound, a moving source, Doppler ----
    auto metres = [] (float v, int) { return v < 10.0f ? String (v, 1) + " m" : String (roundToInt (v)) + " m"; };
    auto hertz = [] (float v, int) { return v < 0.1f ? String (v, 3) + " Hz" : String (v, 2) + " Hz"; };
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "propagation", 7 }, "Propagation", false));

    NormalisableRange<float> distanceRange (PropagationEngine::minDistanceM, PropagationEngine::maxDistanceM, 0.1f);
    distanceRange.setSkewForCentre (15.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "propdistance", 7 }, "Propagation Distance",
        distanceRange, 10.0f, Attr().withStringFromValueFunction (metres).withValueFromStringFunction (number)));

    NormalisableRange<float> speedRange (PropagationEngine::minSpeed, PropagationEngine::maxSpeed, 1.0f);
    speedRange.setSkewForCentre (PropagationEngine::airSpeed);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "propspeed", 7 }, "Speed of Sound",
        speedRange, PropagationEngine::airSpeed,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " m/s"; })
              .withValueFromStringFunction ([] (const String& t)
              {
                  const auto l = t.trim().toLowerCase();   // also accepts the names of a few media
                  return l.startsWith ("air") ? PropagationEngine::airSpeed : l.startsWith ("helium") ? 1007.0f
                       : l.startsWith ("water") ? 1481.0f : t.retainCharacters ("0123456789.").getFloatValue();
              })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "proptravel", 7 }, "Propagation Travel",
        NormalisableRange<float> (0.0f, PropagationEngine::maxTravelM, 0.1f), 20.0f,
        Attr().withStringFromValueFunction ([metres] (float v, int i) { return v <= 0.0f ? String ("Still") : metres (v, i); })
              .withValueFromStringFunction ([] (const String& t)
              {
                  return t.trim().toLowerCase().startsWith ("still") ? 0.0f : t.retainCharacters ("0123456789.").getFloatValue();
              })));

    NormalisableRange<float> propRateRange (PropagationEngine::minRateHz, PropagationEngine::maxRateHz, 0.001f);
    propRateRange.setSkewForCentre (0.15f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "proprate", 7 }, "Propagation Rate",
        propRateRange, 0.1f, Attr().withStringFromValueFunction (hertz).withValueFromStringFunction (number)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "propmix", 7 }, "Propagation Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Shapiro (version 7): gravitational time delay and lensing --------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "shapiro", 7 }, "Shapiro", false));

    NormalisableRange<float> massRange (ShapiroEngine::minMassSolar, ShapiroEngine::maxMassSolar, 1.0f);
    massRange.setSkewForCentre (300.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "shapiromass", 7 }, "Shapiro Mass",
        massRange, 500.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  return v >= 1000.0f ? String (v / 1000.0f, 1) + "k suns" : String (roundToInt (v)) + " suns";
              })
              .withValueFromStringFunction ([] (const String& t)
              {
                  float v = t.retainCharacters ("0123456789.").getFloatValue();
                  return t.toLowerCase().containsChar ('k') ? v * 1000.0f : v;
              })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "shapiroimpact", 7 }, "Shapiro Impact",
        NormalisableRange<float> (0.0f, ShapiroEngine::maxImpact, 0.01f), 0.5f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " rE"; })
              .withValueFromStringFunction (number)));

    NormalisableRange<float> driftRange (ShapiroEngine::minRateHz, ShapiroEngine::maxRateHz, 0.001f);
    driftRange.setSkewForCentre (0.2f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "shapirorate", 7 }, "Shapiro Drift",
        driftRange, 0.2f, Attr().withStringFromValueFunction (hertz).withValueFromStringFunction (number)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "shapirolens", 7 }, "Shapiro Second Image",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "shapiromix", 7 }, "Shapiro Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Thermodynamics (version 8): Brownian motion in a heat bath -------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "thermo", 8 }, "Thermodynamics", false));

    NormalisableRange<float> tempRange (0.0f, ThermoEngine::maxTemperatureK, 1.0f);
    tempRange.setSkewForCentre (ThermoEngine::roomTemperatureK);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "thermotemp", 8 }, "Temperature",
        tempRange, ThermoEngine::roomTemperatureK,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " K"; })
              .withValueFromStringFunction ([] (const String& t)
              {
                  // "300", "300 K", or Celsius: "27 C" / "27 \u00b0C"
                  const auto l = t.trim().toLowerCase();
                  const float v = l.retainCharacters ("0123456789.-").getFloatValue();
                  return l.endsWithChar ('c') ? v + 273.15f : v;
              })));

    NormalisableRange<float> dampingRange (ThermoEngine::minDamping, ThermoEngine::maxDamping, 0.01f);
    dampingRange.setSkewForCentre (0.7f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "thermodamping", 8 }, "Thermal Damping",
        dampingRange, 0.3f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 2); })
              .withValueFromStringFunction (number)));

    NormalisableRange<float> springRange (ThermoEngine::minSpringHz, ThermoEngine::maxSpringHz, 0.01f);
    springRange.setSkewForCentre (3.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "thermospring", 8 }, "Thermal Spring",
        springRange, 2.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 2 : 1) + " Hz"; })
              .withValueFromStringFunction (number)));

    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "thermoparticles", 8 }, "Particles",
        ThermoEngine::minParticles, ThermoEngine::maxParticles, 4,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + (v == 1 ? " particle" : " particles"); })
                                     .withValueFromStringFunction ([] (const String& t) { return t.getIntValue(); })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "thermomix", 8 }, "Thermodynamics Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Phonons (version 9): the crystal's quantised vibrations --------------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "phonon", 9 }, "Phonons", false));

    NormalisableRange<float> phononTopRange (PhononEngine::minTopHz, PhononEngine::maxTopHz, 1.0f);
    phononTopRange.setSkewForCentre (1200.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phonontop", 9 }, "Phonon Frequency",
        phononTopRange, 1200.0f, Attr().withStringFromValueFunction ([hz] (float v, int) { return hz (v); })
                                      .withValueFromStringFunction (parse (1200.0f))));

    NormalisableRange<float> ratioRange (PhononEngine::minMassRatio, PhononEngine::maxMassRatio, 0.01f);
    ratioRange.setSkewForCentre (2.5f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phononratio", 9 }, "Phonon Mass Ratio",
        ratioRange, 2.5f, Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " : 1"; })
                                .withValueFromStringFunction (number)));

    NormalisableRange<float> phononTempRange (PhononEngine::minTemperatureK, PhononEngine::maxTemperatureK, 1.0f);
    phononTempRange.setSkewForCentre (150.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phonontemp", 9 }, "Phonon Temperature",
        phononTempRange, 300.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " K"; })
              .withValueFromStringFunction ([] (const String& t)
              {
                  const auto l = t.trim().toLowerCase();
                  const float v = l.retainCharacters ("0123456789.-").getFloatValue();
                  return l.endsWithChar ('c') ? v + 273.15f : v;
              })));

    NormalisableRange<float> lifeRange (PhononEngine::minLifetime, PhononEngine::maxLifetime, 0.001f);
    lifeRange.setSkewForCentre (0.6f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phononlife", 9 }, "Phonon Lifetime",
        lifeRange, 0.6f, Attr().withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s"; })
                               .withValueFromStringFunction ([] (const String& t)
                               {
                                   const auto l = t.trim().toLowerCase();
                                   const float v = l.retainCharacters ("0123456789.").getFloatValue();
                                   return l.contains ("ms") ? v * 0.001f : v;
                               })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phononmix", 9 }, "Phonons Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Quantum Jumps (version 9): the pitch leaps between energy levels ------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "quantum", 9 }, "Quantum Jumps", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "quantumatom", 9 }, "Atom",
        StringArray { "Oscillator", "Hydrogen", "Box" }, QuantumEngine::hydrogen));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "quantumstep", 9 }, "Quantum Step",
        NormalisableRange<float> (0.0f, QuantumEngine::maxStepSemitones, 0.01f), 7.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " st"; })
              .withValueFromStringFunction (number)));
    NormalisableRange<float> jumpRateRange (QuantumEngine::minRateHz, QuantumEngine::maxRateHz, 0.001f);
    jumpRateRange.setSkewForCentre (1.5f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "quantumrate", 9 }, "Quantum Rate",
        jumpRateRange, 1.5f, Attr().withStringFromValueFunction ([] (float v, int) { return String (v, v < 1.0f ? 2 : 1) + " /s"; })
                                   .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "quantumpump", 9 }, "Quantum Pump",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "quantumphoton", 9 }, "Photon",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "quantummix", 9 }, "Quantum Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Heisenberg (version 10): the uncertainty principle --------------------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "heis", 10 }, "Heisenberg", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "heisfocus", 10 }, "Heisenberg Focus",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  const int r = roundToInt (v);
                  return r <= 0 ? String ("Time") : r >= 100 ? String ("Pitch") : r < 50 ? "Time " + String (100 - r) + " %"
                       : r > 50 ? "Pitch " + String (r) + " %" : String ("Balanced");
              })
              .withValueFromStringFunction ([] (const String& t)
              {
                  const auto l = t.trim().toLowerCase();
                  const float v = l.retainCharacters ("0123456789.").getFloatValue();
                  return l.startsWith ("bal") ? 50.0f : l.startsWith ("time") ? (l == "time" ? 0.0f : 100.0f - v)
                       : l.startsWith ("pitch") ? (l == "pitch" ? 100.0f : v) : v;
              })));
    NormalisableRange<float> planckRange (HeisenbergEngine::minPlanck, HeisenbergEngine::maxPlanck, 0.01f);
    planckRange.setSkewForCentre (5.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "heisplanck", 10 }, "Planck",
        planckRange, 5.0f, Attr().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " x"; })
                                 .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "heisdensity", 10 }, "Heisenberg Density",
        NormalisableRange<float> (HeisenbergEngine::minDensity, HeisenbergEngine::maxDensity, 0.1f), 4.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " grains"; })
              .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "heisspread", 10 }, "Heisenberg Spread",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "heismix", 10 }, "Heisenberg Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- String Theory (version 11): a closed string with curled-up dimensions --------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "string", 11 }, "String Theory", false));
    NormalisableRange<float> tensionRange (StringEngine::minTension, StringEngine::maxTension, 0.1f);
    tensionRange.setSkewForCentre (110.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "stringtension", 11 }, "String Tension",
        tensionRange, 110.0f, Attr().withStringFromValueFunction ([hz] (float v, int) { return hz (v); })
                                    .withValueFromStringFunction (parse (110.0f))));
    NormalisableRange<float> radiusRange (StringEngine::minRadius, StringEngine::maxRadius, 0.001f);
    radiusRange.setSkewForCentre (1.0f);   // R = 1 (self-dual) in the middle; R and 1/R mirror each other
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "stringradius", 11 }, "String Radius",
        radiusRange, 0.7f, Attr().withStringFromValueFunction ([] (float v, int) { return "R " + String (v, 3); })
                                 .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "stringdims", 11 }, "Extra Dimensions",
        StringEngine::minDimensions, StringEngine::maxDimensions, 1,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + (v == 1 ? " dim" : " dims"); })
                                     .withValueFromStringFunction ([] (const String& t) { return t.getIntValue(); })));
    NormalisableRange<float> decayRange (StringEngine::minDecay, StringEngine::maxDecay, 0.001f);
    decayRange.setSkewForCentre (1.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "stringdecay", 11 }, "String Decay",
        decayRange, 1.2f, Attr().withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s"; })
                                .withValueFromStringFunction ([] (const String& t)
                                {
                                    const auto l = t.trim().toLowerCase();
                                    const float v = l.retainCharacters ("0123456789.").getFloatValue();
                                    return l.contains ("ms") ? v * 0.001f : v;
                                })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "stringmix", 11 }, "String Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- QED (version 12): Compton scattering off electrons ----------------------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "qed", 12 }, "QED", false));
    NormalisableRange<float> qedMassRange (QEDEngine::minMassHz, QEDEngine::maxMassHz, 1.0f);
    qedMassRange.setSkewForCentre (2000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "qedmass", 12 }, "Electron Mass",
        qedMassRange, 2000.0f, Attr().withStringFromValueFunction ([hz] (float v, int) { return hz (v); })
                                     .withValueFromStringFunction (parse (2000.0f))));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "qedangle", 12 }, "Scattering Angle",
        NormalisableRange<float> (0.0f, QEDEngine::maxAngleDeg, 0.1f), 90.0f,
        Attr().withStringFromValueFunction ([degree] (float v, int) { return String (roundToInt (v)) + degree; })
              .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "qedaperture", 12 }, "Detector Aperture",
        NormalisableRange<float> (0.0f, QEDEngine::maxApertureDeg, 0.1f), 15.0f,
        Attr().withStringFromValueFunction ([degree] (float v, int) { return String::charToString (0xb1) + String (roundToInt (v)) + degree; })
              .withValueFromStringFunction (number)));
    NormalisableRange<float> couplingRange (QEDEngine::minCoupling, QEDEngine::maxCoupling, 0.01f);
    couplingRange.setSkewForCentre (0.7f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "qedcoupling", 12 }, "Optical Depth",
        couplingRange, 0.5f, Attr().withStringFromValueFunction ([] (float v, int) { return String::fromUTF8 ("\xcf\x84 ") + String (v, 2); })
                                   .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "qedmix", 12 }, "QED Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Sabine (version 13): a real room's reverberation ------------------------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sabine", 13 }, "Sabine Room", false));
    auto sizeRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        r.setSkewForCentre (centre);
        return r;
    };
    auto metresText = [] (float v, int) { return String (v, v < 10.0f ? 2 : 1) + " m"; };
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabinelength", 13 }, "Room Length",
        sizeRange (SabineEngine::minLength, SabineEngine::maxLength, 12.0f), 12.0f,
        Attr().withStringFromValueFunction (metresText).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabinewidth", 13 }, "Room Width",
        sizeRange (SabineEngine::minWidth, SabineEngine::maxWidth, 8.0f), 8.0f,
        Attr().withStringFromValueFunction (metresText).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabineheight", 13 }, "Room Height",
        sizeRange (SabineEngine::minHeight, SabineEngine::maxHeight, 4.0f), 4.0f,
        Attr().withStringFromValueFunction (metresText).withValueFromStringFunction (number)));
    StringArray materialNames;
    for (const auto& m : SabineEngine::materials())
        materialNames.add (m.name);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "sabinewalls", 13 }, "Walls", materialNames, SabineEngine::plaster));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "sabinefloor", 13 }, "Floor", materialNames, SabineEngine::woodFloor));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "sabineceiling", 13 }, "Ceiling", materialNames, SabineEngine::plaster));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabinehumidity", 13 }, "Humidity",
        NormalisableRange<float> (SabineEngine::minHumidity, SabineEngine::maxHumidity, 0.1f), 50.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " % RH"; })
              .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabinetemp", 13 }, "Air Temperature",
        NormalisableRange<float> (SabineEngine::minTemperature, SabineEngine::maxTemperature, 0.1f), 20.0f,
        Attr().withStringFromValueFunction ([degree] (float v, int) { return String (v, 1) + " " + degree + "C"; })
              .withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabinedistance", 13 }, "Listening Distance",
        sizeRange (SabineEngine::minDistance, SabineEngine::maxDistance, 4.0f), 4.0f,
        Attr().withStringFromValueFunction (metresText).withValueFromStringFunction (number)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sabinemix", 13 }, "Room Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    // ---- Bohr (version 14): the atom's spectral lines ---------------------------------------
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bohr", 14 }, "Bohr Atom", false));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "bohrcharge", 14 }, "Nuclear Charge",
        BohrEngine::minZ, BohrEngine::maxZ, 1,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return "Z " + String (v) + " " + BohrEngine::elementName (v); })
                                     .withValueFromStringFunction ([] (const String& t)
                                     {
                                         // "Z 3 Li2+" or "3": the first number is the charge
                                         const auto rest = t.containsChar ('Z') ? t.fromFirstOccurrenceOf ("Z", false, false) : t;
                                         return rest.trim().getIntValue();
                                     })));
    {
        StringArray series;
        for (int n1 = 1; n1 <= BohrEngine::numSeries; ++n1)
            series.add (BohrEngine::seriesName (n1));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "bohrseries", 14 }, "Series", series, 1));
    }
    NormalisableRange<float> rydbergRange (BohrEngine::minRydberg, BohrEngine::maxRydberg, 1.0f);
    rydbergRange.setSkewForCentre (4000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "bohrrydberg", 14 }, "Rydberg",
        rydbergRange, 4000.0f, Attr().withStringFromValueFunction ([hz] (float v, int) { return hz (v); })
                                     .withValueFromStringFunction (parse (4000.0f))));
    NormalisableRange<float> kelvinRange (BohrEngine::minTemperature, BohrEngine::maxTemperature, 10.0f);
    kelvinRange.setSkewForCentre (10000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "bohrtemp", 14 }, "Gas Temperature",
        kelvinRange, 10000.0f, Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " K"; })
                                     .withValueFromStringFunction (number)));   // "K" is kelvin here, not kilo
    NormalisableRange<float> bohrDecayRange (BohrEngine::minDecay, BohrEngine::maxDecay, 0.001f);
    bohrDecayRange.setSkewForCentre (1.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "bohrdecay", 14 }, "Line Decay",
        bohrDecayRange, 1.0f, Attr().withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s"; })
                                    .withValueFromStringFunction ([] (const String& t)
                                    {
                                        const auto l = t.trim().toLowerCase();
                                        const float v = l.retainCharacters ("0123456789.").getFloatValue();
                                        return l.contains ("ms") ? v * 0.001f : v;
                                    })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "bohrmix", 14 }, "Bohr Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
        Attr().withStringFromValueFunction (percent).withValueFromStringFunction (number)));

    return { p.begin(), p.end() };
}

bool ChorusAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();

    // mono->mono, stereo->stereo, and mono->stereo (widens a mono source)
    return (in == mono && out == mono)
        || (in == stereo && out == stereo)
        || (in == mono && out == stereo);
}

ParamInfo::Values ChorusAudioProcessor::currentValues() const
{
    ParamInfo::Values v {};
    for (size_t i = 0; i < raw.size(); ++i)
        v[i] = raw[i]->load();
    return v;
}

ChorusEngine::Params ChorusAudioProcessor::readParams() const          { return ParamInfo::chorus (currentValues()); }
HarmonyEngine::Params ChorusAudioProcessor::readHarmonyParams() const  { return ParamInfo::harmonyParams (currentValues()); }
UnisonEngine::Params ChorusAudioProcessor::readUnisonParams() const    { return ParamInfo::unisonParams (currentValues()); }
OutputStage::Params ChorusAudioProcessor::readOutputParams() const     { return ParamInfo::outputParams (currentValues()); }

void ChorusAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    unison.setParams (readUnisonParams());
    unison.prepare (sampleRate, getTotalNumOutputChannels());
    output.setParams (readOutputParams());
    output.prepare (sampleRate);
    dryCopy.setSize (juce::jmax (2, getTotalNumOutputChannels()), juce::jmax (1, samplesPerBlock));
    harmony.setParams (readHarmonyParams());
    harmony.prepare (sampleRate, getTotalNumOutputChannels());
    engine.setParams (readParams());
    engine.prepare (sampleRate, getTotalNumOutputChannels());
    propagation.setParams (ParamInfo::propagationParams (currentValues()));
    propagation.prepare (sampleRate, getTotalNumOutputChannels());
    shapiro.setParams (ParamInfo::shapiroParams (currentValues()));
    shapiro.prepare (sampleRate, getTotalNumOutputChannels());
    thermo.setParams (ParamInfo::thermoParams (currentValues()));
    thermo.prepare (sampleRate, getTotalNumOutputChannels());
    phonons.setParams (ParamInfo::phononParams (currentValues()));
    phonons.prepare (sampleRate, getTotalNumOutputChannels());
    quantum.setParams (ParamInfo::quantumParams (currentValues()));
    quantum.prepare (sampleRate, getTotalNumOutputChannels());
    heisenberg.setParams (ParamInfo::heisenbergParams (currentValues()));
    heisenberg.prepare (sampleRate, getTotalNumOutputChannels());
    strings.setParams (ParamInfo::stringParams (currentValues()));
    strings.prepare (sampleRate, getTotalNumOutputChannels());
    qed.setParams (ParamInfo::qedParams (currentValues()));
    qed.prepare (sampleRate, getTotalNumOutputChannels());
    atom.setParams (ParamInfo::bohrParams (currentValues()));
    atom.prepare (sampleRate, getTotalNumOutputChannels());
    room.setParams (ParamInfo::sabineParams (currentValues()));
    room.prepare (sampleRate, getTotalNumOutputChannels());
    vizSampleRate.store (sampleRate);
}

void ChorusAudioProcessor::reset()
{
    engine.reset();
    harmony.reset();
    unison.reset();
    propagation.reset();
    shapiro.reset();
    thermo.reset();
    phonons.reset();
    quantum.reset();
    heisenberg.reset();
    strings.reset();
    qed.reset();
    room.reset();
    atom.reset();
}

void ChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    if (numIn == 1 && numOut >= 2)
    {
        // Mono in, stereo out: feed the mono signal to both sides so the chorus can widen it
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    }
    else
    {
        for (int ch = numIn; ch < numOut; ++ch)
            buffer.clear (ch, 0, numSamples);
    }

    harmony.setParams (readHarmonyParams());
    unison.setParams (readUnisonParams());
    engine.setParams (readParams());
    output.setParams (readOutputParams());
    {
        const auto values = currentValues();
        propagation.setParams (ParamInfo::propagationParams (values));
        shapiro.setParams (ParamInfo::shapiroParams (values));
        thermo.setParams (ParamInfo::thermoParams (values));
        phonons.setParams (ParamInfo::phononParams (values));
        quantum.setParams (ParamInfo::quantumParams (values));
        heisenberg.setParams (ParamInfo::heisenbergParams (values));
        strings.setParams (ParamInfo::stringParams (values));
        qed.setParams (ParamInfo::qedParams (values));
        room.setParams (ParamInfo::sabineParams (values));
        atom.setParams (ParamInfo::bohrParams (values));
    }
    if (snapPending.exchange (false))
    {
        propagation.snapToTarget();
        shapiro.snapToTarget();
        thermo.snapToTarget();
        phonons.snapToTarget();
        quantum.snapToTarget();
        heisenberg.snapToTarget();
        strings.snapToTarget();
        qed.snapToTarget();
        room.snapToTarget();
        atom.snapToTarget();
        engine.snapToTarget();
        harmony.snapToTarget();
        unison.snapToTarget();
        output.snapToTarget();
    }

    const int chans = juce::jmin (numOut, 2);

    // Keep the untouched input for the global Mix (only grows if the host sends a bigger block)
    dryCopy.setSize (juce::jmax (2, chans), numSamples, false, false, true);
    for (int ch = 0; ch < chans; ++ch)
        dryCopy.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // Harmony -> Unison -> Chorus -> Thermodynamics -> Phonons -> Quantum Jumps -> Heisenberg
    // -> String Theory -> QED -> Bohr atom -> Sabine room -> Propagation -> Shapiro -> global Mix and Master
    harmony.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    unison.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    engine.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    thermo.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    phonons.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    quantum.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    heisenberg.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    strings.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    qed.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    atom.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    room.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    propagation.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    shapiro.process (buffer.getArrayOfWritePointers(), chans, numSamples);
    output.process (buffer.getArrayOfWritePointers(), dryCopy.getArrayOfReadPointers(), chans, numSamples);

    pushVisualiserSamples (buffer, juce::jmin (numOut, 2));

    propDelayMs.store (propagation.getDelaySeconds() * 1000.0f);
    const float ratio = propagation.getPlaybackRatio();
    propPitchCents.store (ratio > 0.0f ? 1200.0f * std::log2 (ratio) : 0.0f);
    shapDelayMs.store (shapiro.getDelaySeconds() * 1000.0f);
    shapGapMs.store (shapiro.getImageGapSeconds() * 1000.0f);
    shapMiss.store (shapiro.getMissDistance());
    sceneSourceX.store ((float) propagation.getSourceX());
    sceneHeardL.store ((float) propagation.getHeardFromX (0));
    sceneHeardR.store ((float) propagation.getHeardFromX (chans > 1 ? 1 : 0));
    sceneDistance.store (propagation.getDistance());
    sceneTravel.store (propagation.getTravel());
    sceneSpeed.store (propagation.getSpeed());
    sceneStereo.store (chans > 1);
    sceneDrift.store ((float) shapiro.getDrift());
    sceneImpact.store (shapiro.getImpact());
    thermoKelvin.store ((float) thermo.getKineticTemperature());
    for (int m = 0; m < PhononEngine::numModes; ++m)
        phononLevel[(size_t) m].store (phonons.getModeLevel (m));
    phononTop.store (phonons.getCurrent().topHz);
    phononRatio.store (phonons.getCurrent().massRatio);
    quantumLevel.store (quantum.getLevel());
    quantumFrom.store (quantum.getLastJumpFrom());
    quantumTo.store (quantum.getLastJumpTo());
    quantumJumps.store (quantum.getJumpCount());
    quantumAtom.store (quantum.getAtom());
    quantumPitch.store ((float) quantum.getPitchSemitones());
    heisTime.store ((float) heisenberg.getLastTimeOffset());
    heisSpeed.store ((float) heisenberg.getLastSpeed());
    heisEmitted.store (heisenberg.getEmitted());
    for (int m = 0; m < StringEngine::numSlots; ++m)
    {
        stringHz[(size_t) m].store ((float) strings.getSlotHz (m));
        stringLevel[(size_t) m].store (strings.getSlotLevel (m));
    }
    stringTension.store (strings.getCurrent().tensionHz);
    stringRadius.store (strings.getCurrent().radius);
    stringDims.store (strings.getCurrent().dimensions);
    qedCount.store (qed.getShownCount());
    for (int k = 0; k < QEDEngine::numShown; ++k)
    {
        qedHz[(size_t) k].store ((float) qed.getShownHz (k));
        qedLevel[(size_t) k].store (qed.getShownLevel (k));
    }
    qedMass.store (qed.getCurrent().massHz);
    qedAngle.store (qed.getCurrent().angleDeg);
    qedAperture.store (qed.getCurrent().apertureDeg);
    qedCoupling.store (qed.getCurrent().coupling);
    for (int k = 0; k < BohrEngine::numLines; ++k)
    {
        bohrHz[(size_t) k].store ((float) atom.getLineHz (k));
        bohrLevel[(size_t) k].store (atom.getLineLevel (k));
    }
    roomLevelDb.store ((float) (10.0 * std::log10 (room.getLateLevel() + 1.0e-12)));
    {
        // Scaled for the view so the hottest bath (3000 K) fills about a third of a lane each way
        // at any Spring setting: the typical swing is rmsSpeed / w0
        const double w0 = 2.0 * 3.141592653589793 * (double) apvts.getRawParameterValue ("thermospring")->load();
        const double viewScale = w0 / (3.0 * ThermoEngine::rmsSpeed (ThermoEngine::maxTemperatureK));
        for (int k = 0; k < ThermoEngine::maxParticles; ++k)
            particlePos[(size_t) k].store ((float) (thermo.getPosition (k) * viewScale));
    }
    particleCount.store (thermo.getActiveParticles());
}

double ChorusAudioProcessor::getTailLengthSeconds() const
{
    auto on = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() >= 0.5f; };
    auto value = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    double tail = ChorusEngine::tailSeconds() + 0.1;   // the chorus, plus the shifters' ~32 ms
    if (on ("thermo"))      tail += ThermoEngine::maxDelaySeconds();
    if (on ("phonon"))      tail += 8.0 * value ("phononlife");
    if (on ("heis"))        tail += HeisenbergEngine::tailSeconds();
    if (on ("string"))      tail += 8.0 * value ("stringdecay");
    if (on ("qed"))         tail += QEDEngine::tailSeconds();
    if (on ("bohr"))
    {
        const auto ls = BohrEngine::lines ((int) value ("bohrcharge"), (int) value ("bohrseries") + 1, value ("bohrrydberg"),
                                           value ("bohrtemp"), value ("bohrdecay"));
        double longest = 0.0;
        for (const auto& l : ls) longest = std::max (longest, l.decay);
        tail += longest + 0.1;
    }
    if (on ("sabine"))
    {
        const auto a = SabineEngine::analyse (value ("sabinelength"), value ("sabinewidth"), value ("sabineheight"),
                                              SabineEngine::alphasOf ((int) value ("sabinewalls")), SabineEngine::alphasOf ((int) value ("sabinefloor")),
                                              SabineEngine::alphasOf ((int) value ("sabineceiling")), value ("sabinetemp"), value ("sabinehumidity"));
        tail += SabineEngine::tailSeconds (*std::max_element (a.sabine.begin(), a.sabine.end()));
    }
    if (on ("propagation")) tail += PropagationEngine::maxDelaySeconds();
    if (on ("shapiro"))     tail += ShapiroEngine::maxDelaySeconds();
    return tail;
}

double ChorusAudioProcessor::maxTailSeconds()
{
    return ChorusEngine::tailSeconds() + 0.1 + ThermoEngine::maxDelaySeconds() + 8.0 * PhononEngine::maxLifetime
         + HeisenbergEngine::tailSeconds() + 8.0 * StringEngine::maxDecay + QEDEngine::tailSeconds()
         + SabineEngine::maxTailSeconds() + 10.1
         + PropagationEngine::maxDelaySeconds() + ShapiroEngine::maxDelaySeconds();
}

ChorusAudioProcessor::PhononScene ChorusAudioProcessor::getPhononScene() const
{
    PhononScene sc;
    for (size_t m = 0; m < sc.level.size(); ++m)
        sc.level[m] = phononLevel[m].load();
    sc.topHz = phononTop.load();
    sc.massRatio = phononRatio.load();
    return sc;
}

ChorusAudioProcessor::QuantumScene ChorusAudioProcessor::getQuantumScene() const
{
    QuantumScene sc;
    sc.level = quantumLevel.load(); sc.lastFrom = quantumFrom.load(); sc.lastTo = quantumTo.load();
    sc.jumps = quantumJumps.load(); sc.atom = quantumAtom.load(); sc.pitchSemitones = quantumPitch.load();
    return sc;
}

ChorusAudioProcessor::HeisenbergScene ChorusAudioProcessor::getHeisenbergScene() const
{
    HeisenbergScene sc;
    sc.timeOffset = heisTime.load(); sc.speed = heisSpeed.load(); sc.emitted = heisEmitted.load();
    return sc;
}

ChorusAudioProcessor::StringScene ChorusAudioProcessor::getStringScene() const
{
    StringScene sc;
    for (size_t m = 0; m < sc.hz.size(); ++m)
    {
        sc.hz[m] = stringHz[m].load();
        sc.level[m] = stringLevel[m].load();
    }
    sc.tensionHz = stringTension.load(); sc.radius = stringRadius.load(); sc.dimensions = stringDims.load();
    return sc;
}

ChorusAudioProcessor::BohrScene ChorusAudioProcessor::getBohrScene() const
{
    BohrScene sc;
    for (size_t k = 0; k < sc.hz.size(); ++k)
    {
        sc.hz[k] = bohrHz[k].load();
        sc.level[k] = bohrLevel[k].load();
    }
    return sc;
}

ChorusAudioProcessor::QEDScene ChorusAudioProcessor::getQEDScene() const
{
    QEDScene sc;
    sc.count = qedCount.load();
    for (size_t k = 0; k < sc.hz.size(); ++k)
    {
        sc.hz[k] = qedHz[k].load();
        sc.level[k] = qedLevel[k].load();
    }
    sc.massHz = qedMass.load(); sc.angleDeg = qedAngle.load(); sc.apertureDeg = qedAperture.load();
    sc.coupling = qedCoupling.load(); sc.stereo = sceneStereo.load();
    return sc;
}

ChorusAudioProcessor::PhysicsScene ChorusAudioProcessor::getPhysicsScene() const
{
    PhysicsScene sc;
    sc.sourceX = sceneSourceX.load(); sc.heardFromL = sceneHeardL.load(); sc.heardFromR = sceneHeardR.load();
    sc.distance = sceneDistance.load(); sc.travel = sceneTravel.load(); sc.speed = sceneSpeed.load();
    sc.stereo = sceneStereo.load();
    sc.drift = sceneDrift.load(); sc.impact = sceneImpact.load();
    return sc;
}

std::array<float, ThermoEngine::maxParticles> ChorusAudioProcessor::getParticlePositions (int& activeCount) const
{
    std::array<float, ThermoEngine::maxParticles> out {};
    for (size_t k = 0; k < out.size(); ++k)
        out[k] = particlePos[k].load();
    activeCount = particleCount.load();
    return out;
}

ChorusAudioProcessor::PhysicsReadout ChorusAudioProcessor::getPhysicsReadout() const
{
    PhysicsReadout r;
    r.propagationDelayMs = propDelayMs.load();
    r.propagationPitchCents = propPitchCents.load();
    r.shapiroDelayMs = shapDelayMs.load();
    r.shapiroGapMs = shapGapMs.load();
    r.shapiroMiss = shapMiss.load();
    r.thermoParticleK = thermoKelvin.load();
    return r;
}

void ChorusAudioProcessor::pushVisualiserSamples (const juce::AudioBuffer<float>& buffer, int numChannels)
{
    if (numChannels <= 0)
        return;

    // If the window is closed nobody reads, the queue fills, and we simply stop writing.
    const int numSamples = juce::jmin (buffer.getNumSamples(), vizFifo.getFreeSpace());
    const auto scope = vizFifo.write (numSamples);
    const float gain = 1.0f / (float) numChannels;

    auto copy = [&] (int destStart, int count, int srcStart)
    {
        for (int i = 0; i < count; ++i)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                mono += buffer.getSample (ch, srcStart + i);
            vizBuffer[(size_t) (destStart + i)] = mono * gain;
        }
    };
    copy (scope.startIndex1, scope.blockSize1, 0);
    copy (scope.startIndex2, scope.blockSize2, scope.blockSize1);
}

int ChorusAudioProcessor::readVisualiserSamples (float* dest, int maxSamples)
{
    const auto scope = vizFifo.read (juce::jmin (maxSamples, vizFifo.getNumReady()));
    if (scope.blockSize1 > 0)
        std::copy_n (vizBuffer.data() + scope.startIndex1, scope.blockSize1, dest);
    if (scope.blockSize2 > 0)
        std::copy_n (vizBuffer.data() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
    return scope.blockSize1 + scope.blockSize2;
}

void ChorusAudioProcessor::discardVisualiserSamples()
{
    // Throw away old audio that piled up while the window was closed
    vizFifo.read (vizFifo.getNumReady());
}

int ChorusAudioProcessor::getNumPrograms()
{
    return 1 + (int) factoryPresets().size();
}

const juce::String ChorusAudioProcessor::getProgramName (int index)
{
    if (index == 0)
        return "Init";
    const auto& list = factoryPresets();
    return juce::isPositiveAndBelow (index - 1, (int) list.size()) ? juce::String (list[(size_t) index - 1].name) : juce::String();
}

juce::String ChorusAudioProcessor::getProgramCategory (int index) const
{
    const auto& list = factoryPresets();
    return juce::isPositiveAndBelow (index - 1, (int) list.size()) ? juce::String (list[(size_t) index - 1].category) : juce::String();
}

void ChorusAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;

    // Start from the defaults, then apply the preset's values
    auto values = ParamInfo::defaults();
    if (index > 0)
        for (const auto& pv : factoryPresets()[(size_t) index - 1].values)
            if (const int i = ParamInfo::indexOf (pv.id); i >= 0)
                values[(size_t) i] = pv.value;

    for (int i = 0; i < ParamInfo::count; ++i)
    {
        if (i == ParamInfo::reference)
            continue;   // presets never change the tuning you set on the map
        if (auto* param = apvts.getParameter (ParamInfo::specs()[(size_t) i].id))
            param->setValueNotifyingHost (param->convertTo0to1 (values[(size_t) i]));
    }

    currentProgram = index;
    snapPending.store (true);   // jump straight to the new sound instead of gliding
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void ChorusAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);   // remember which preset was loaded
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ChorusAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("program", 0));
            // Loaded presets should apply instantly, not glide from the old settings.
            // This runs on the UI thread, so ask the audio thread to do it.
            snapPending.store (true);
        }
}

juce::AudioProcessorEditor* ChorusAudioProcessor::createEditor()
{
    return new ChorusAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChorusAudioProcessor();
}
