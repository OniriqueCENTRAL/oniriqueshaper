// Onirique Shaper — le plugin
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "dsp/ShaperEngine.h"
#include "License/LicenseGuard.h"
#include "ui/OniriquePresets.h"

namespace onirique
{
using namespace juce;

class ShaperProcessor : public AudioProcessor
{
public:
    ShaperProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override;
    using AudioProcessor::processBlock;

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}

    void getStateInformation (MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** Les réglages tels que les paramètres les donnent (aussi pour l'écran). */
    shaper::Settings readSettings() const;

    const shaper::ShaperEngine& getEngine() const noexcept { return engine; }

    /** Les identifiants des paramètres : les mêmes noms que spiff (« band2 freq », « decay lf/hf »...). */
    static String bandId (int band, const char* what) { return "band" + String (band) + " " + what; }

    /** La bande écoutée, ou -1. Un état de l'interface, pas un paramètre (comme dans spiff). */
    std::atomic<int> listenBand { -1 };

    //==============================================================================
    // Presets : ceux d'usine (Presets.h) et ceux de l'utilisateur, dans la banque commune (OniriquePresets.h).
    // Jusqu'à la 1.0.5, ceux de l'utilisateur étaient des fichiers .preset dans Documents/Onirique/Shaper/Presets :
    // ils y restent, et chacun est repris une fois dans la banque. Tout fichier XML dont les
    // <PARAM id="..." value="..."/> portent nos identifiants convient.
    static File formerPresetFolder();
    void importFormerPresets();

    /** Un fichier .preset, en réglages pour la banque ; rien si ce n'en est pas un. */
    static ValueTree readFormerPreset (const File&);

    AudioProcessorValueTreeState state;
    PresetBank presets;

    /** La bande dont la fenêtre montre les réglages. */
    int selectedBand = 1;

    // Licence ONIRIQUE : fiche « brumebox » sur CENTRAL, réservée aux fondateurs.
    license::Guard license { "brumebox" };

private:
    static AudioProcessorValueTreeState::ParameterLayout createLayout();

    shaper::ShaperEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperProcessor)
};

} // namespace onirique
