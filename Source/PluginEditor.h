// Onirique Shaper — l'interface
#pragma once

#include "License/LicenseOverlay.h"
#include "PluginProcessor.h"
#include "ui/OniriqueBar.h"
#include "ui/OniriqueFacade.h"
#include "ui/ShaperDisplay.h"
#include "ui/Theme.h"

namespace onirique
{

/** La façade de Shaper, dessinée sur 1290 points et mise à l'échelle d'un bloc avec la fenêtre.

    La barre commune. À gauche : cut ou boost, delta, DEPTH, puis la détection. L'écran : le spectre, ce qui est
    coupé ou poussé, et les cinq bandes de la courbe de sensibilité ; dessous, les réglages de celle choisie. Au
    pied : la sortie, la stéréo, le calcul. Resolution et oversample restent dans les presets et l'automation. */
class ShaperEditor final : public AudioProcessorEditor,
                           private Timer
{
public:
    explicit ShaperEditor (ShaperProcessor&);
    ~ShaperEditor() override;

    static constexpr int kUnits = 1290, kBarHeight = 52, kTotalHeight = 790;

    void paint (Graphics&) override;
    void resized() override;

    ShaperDisplay& getDisplay() noexcept { return display; }

    /** Relit tout de suite le plugin, comme le ferait le minuteur (pour les captures sans boucle de messages). */
    void refreshNow() { timerCallback(); display.refreshNow(); }

private:
    void timerCallback() override;

    struct Front final : Component
    {
        std::function<void (Graphics&)> onPaint;
        void paint (Graphics& g) override { onPaint (g); }
    };

    ShaperProcessor& processor;
    theme::OniriqueLookAndFeel look;
    Front front;
    nuit::Bar bar;

    ShaperDisplay display;
    std::unique_ptr<Component> column, band, foot;
    int themeSeen = -1;

    TooltipWindow tooltips { this, 1500 };
    std::unique_ptr<license::Overlay> licenseOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperEditor)
};

} // namespace onirique
