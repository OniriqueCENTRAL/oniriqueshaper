// Onirique Shaper — l'écran : spectre, réduction, et courbe de sensibilité
#pragma once

#include "../PluginProcessor.h"
#include "OniriqueFacade.h"
#include "Theme.h"

namespace onirique
{

/** Tout ce que Shaper voit et fait, sur un seul axe des fréquences.

    Le spectre qui entre et celui qui sort ; ce qui est coupé (pendu au haut de l'écran) ou poussé (monté du
    bas) en ce moment, chiffré à droite ; et la courbe de sensibilité avec ses cinq points, chiffrée à gauche :
    le coupe-bas, trois bandes, le coupe-haut.

    Un point se glisse (fréquence et sensibilité ; les coupes, en fréquence seulement), Cmd (Ctrl) en glissant
    ou la molette règle sa largeur, Alt en glissant fait écouter la bande, un double clic l'éteint ou la rallume.
    Un clic sur un point le choisit : ses réglages sont sous l'écran. */
class ShaperDisplay final : public Component,
                           public TooltipClient,
                           private Timer
{
public:
    explicit ShaperDisplay (ShaperProcessor&);
    ~ShaperDisplay() override;

    void paint (Graphics&) override;

    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;

    /** Choisit la bande dont les réglages sont montrés. */
    void select (int band);
    int getSelected() const noexcept { return processor.selectedBand; }

    static bool isCut (int band) noexcept { return band == 0 || band == shaper::kNumBands - 1; }

    /** Relit le moteur tout de suite, comme le ferait le minuteur (pour les captures sans boucle de messages). */
    void refreshNow() { timerCallback(); }

    /** Ce qui se trouve sous un point, en mots, pour la description au survol. */
    String descriptionAt (Point<int>) const;
    String getTooltip() override { return isMouseButtonDown() ? String() : descriptionAt (getMouseXYRelative()); }

    /** N'écoute que cette bande ; -1 : tout. */
    void setListening (int band);

private:
    class BandPanel;

    void timerCallback() override;

    Rectangle<float> plotArea() const;
    float xForHz (float hz) const;
    float hzForX (float x) const;
    float yForCurveDb (float db) const;
    float curveDbForY (float y) const;
    float yForSpectrumDb (float db) const;

    Point<float> nodePosition (int band) const;
    int nodeAt (Point<float>) const;

    void setParam (const String& id, float value);
    void gesture (int band, bool begin);

    void paintGrid (Graphics&, Rectangle<float> plot);
    void paintSpectrum (Graphics&, Rectangle<float> plot);
    void paintCurve (Graphics&, Rectangle<float> plot);
    void paintReadouts (Graphics&, Rectangle<float> plot);

    /** Comme sur ONIRIQUE EQ : 384 points sur l'axe des fréquences, chacun la moyenne des bins à 1/12 d'octave
        autour (entre deux bins dans les graves), et une courbe lisse qui passe par eux. */
    static constexpr int kPoints = 384;
    std::array<float, kPoints> sample (const std::vector<float>&, bool tilt = true) const;
    Path smoothPath (const std::array<float, kPoints>& ys, bool closeToBottom, float bottom) const;

    ShaperProcessor& processor;
    shaper::Settings settings;

    std::vector<float> inputDb, gainDb, outputDb;
    double binHz = 23.4;
    uint32_t lastFrame = 0;
    float deepest = 0.0f;

    int hovered = -1, dragging = -1;
    bool altListening = false;
    float dragStartY = 0.0f, dragStartQ = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperDisplay)
};

} // namespace onirique
