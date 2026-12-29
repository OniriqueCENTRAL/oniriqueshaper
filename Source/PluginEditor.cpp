// Onirique Shaper — l'interface
#include "PluginEditor.h"
#include "ui/OniriqueWindowSize.h"

#include <BinaryData.h>

namespace onirique
{

namespace
{
    using namespace facade;
    using theme::fr;
    using ComboAttachment = AudioProcessorValueTreeState::ComboBoxAttachment;

    constexpr float kColumnX = 212.0f, kBandY = 548.0f, kFootY = 714.0f;

    /** Un menu relié à son paramètre, ses choix écrits comme l'hôte les écrit. */
    std::unique_ptr<ComboAttachment> fill (ComboBox& box, State& state, const String& id)
    {
        box.clear (dontSendNotification);
        if (auto* parameter = dynamic_cast<AudioParameterChoice*> (state.getParameter (id)))
            for (int i = 0; i < parameter->choices.size(); ++i)
                box.addItem (parameter->choices[i], i + 1);
        return std::make_unique<ComboAttachment> (state, id, box);
    }

    //==============================================================================
    /** Cut ou boost, delta, la quantité, puis la détection. */
    struct Column final : Component
    {
        explicit Column (ShaperProcessor& p) : processor (p), mode (*p.state.getParameter ("gain mode"), { "Cut", "Boost" })
        {
            auto& s = p.state;
            mode.setTip (fr ("Cut baisse les transitoires, Boost les pousse, seulement aux fréquences qui les composent."));
            delta.follow (s, "delta");
            delta.setTip (fr ("Delta : la différence entre le son traité et l'original, pour entendre à quoi Shaper réagit. MIX mélange alors l'original et le delta."));
            depth.setTip (fr ("Depth : la quantité de traitement, cut et boost ayant chacun la sienne. Shaper ne dépend pas du niveau d'entrée : il agit selon ce réglage où qu'il soit dans la chaîne."));
            sensitivity.setTip (fr ("Sensitivity : plus haut, plus de transitoires détectées ; plus bas, seulement les plus fortes. Pour l'entendre : DELTA, beaucoup de DEPTH, puis ce réglage."));
            decay.setTip (fr ("Decay : le temps qu'une coupe ou un boost met à revenir. À 0, seul le tout début de la transitoire est touché ; au-dessus, la queue aussi. Sous 5 : le plus naturel."));
            sharpness.setTip (fr ("Sharpness : la largeur (le q) de chaque coupe ou boost. Bas : plus naturel sur les percussions ; haut : pour les sons harmoniques et larges, comme le piano."));
            decayLfHf.setTip (fr ("Decay LF/HF : sous 5, les graves reviennent plus lentement que les aigus ; au-dessus, l'inverse ; à 5, pareil partout."));
            decayLfHf.slider.getProperties().set ("bipolar", true);

            sensitivity.follow (s, "sensitivity");
            decay.follow (s, "decay");
            sharpness.follow (s, "sharpness");
            decayLfHf.follow (s, "decay lf/hf");

            mode.setBounds (18, 74 - 53, 176, 30);
            delta.setBounds (18, 112 - 53, 176, 30);
            for (Component* c : std::initializer_list<Component*> { &mode, &delta, &depth, &sensitivity, &decay, &sharpness, &decayLfHf })
                addAndMakeVisible (c);
        }

        void place()
        {
            depth.place (106.0f, 262.0f - 53.0f, 46.0f, 16.0f);
            sensitivity.place (60.0f, 470.0f - 53.0f, 24.0f);
            decay.place (152.0f, 470.0f - 53.0f, 24.0f);
            sharpness.place (60.0f, 612.0f - 53.0f, 24.0f);
            decayLfHf.place (152.0f, 612.0f - 53.0f, 24.0f);
        }

        /** Depth suit le mode : cut depth ou boost depth. */
        void bind()
        {
            if (const auto now = mode.current(); now != bound)
            {
                bound = now;
                depth.follow (processor.state, now == 1 ? "boost depth" : "cut depth");
            }
        }

        void paint (Graphics& g) override
        {
            sobre::hline (g, 24.0f, 188.0f, 370.0f - 53.0f);
            sobre::write (g, "Detection", 24.0f, 396.0f - 53.0f, sobre::text (13.0f), sobre::dim, Justification::left);
        }

        ShaperProcessor& processor;
        Choice mode;
        Toggle delta { "Delta" };
        Dial depth { "Depth" }, sensitivity { "Sensitivity" }, decay { "Decay" }, sharpness { "Sharpness" }, decayLfHf { "Decay LF/HF" };
        int bound = -1;
    };

    //==============================================================================
    /** Les réglages de la bande choisie, sous l'écran. */
    struct Band final : Component
    {
        Band (ShaperProcessor& p, ShaperDisplay& d) : processor (p), display (d)
        {
            power.draw = [this] (Graphics& g, Rectangle<float> r, bool over)
            {
                facade::power (g, r.getCentre(), 17.0f, sobre::accent(), isOn(), over);
            };
            power.onClick = [this] { setPlain (*processor.state.getParameter (id ("on")), isOn() ? 0.0f : 1.0f); };
            power.setTip (fr ("Allume ou éteint la bande choisie."));

            const auto arrow = [] (float direction)
            {
                return [direction] (Graphics& g, Rectangle<float> r, bool over)
                {
                    const auto c = r.getCentre().translated (direction * -1.0f, 0.0f);
                    Path p;
                    p.startNewSubPath (c.x - direction * 2.5f, c.y - 5.0f);
                    p.lineTo (c.x + direction * 2.5f, c.y);
                    p.lineTo (c.x - direction * 2.5f, c.y + 5.0f);
                    g.setColour (over ? sobre::ink : sobre::dim);
                    g.strokePath (p, PathStrokeType (1.7f, PathStrokeType::curved, PathStrokeType::rounded));
                };
            };
            previous.draw = arrow (-1.0f);
            next.draw = arrow (1.0f);
            previous.onClick = [this] { display.select ((band + shaper::kNumBands - 1) % shaper::kNumBands); bind(); };
            next.onClick = [this] { display.select ((band + 1) % shaper::kNumBands); bind(); };
            previous.setTip (fr ("Bande précédente."));
            next.setTip (fr ("Bande suivante."));

            shape.setTooltip (fr ("La forme de la bande, ou la pente de la coupe."));
            listen.setTip (fr ("Listen : fait entendre ce qui change dans la zone de cette bande."));
            listen.onClick = [this] { display.setListening (listen.getToggleState() ? band : -1); };

            freq.setTip (fr ("Freq : la place de la bande."));
            sens.setTip (fr ("Sens : plus (au-dessus de 0) ou moins (en dessous) de traitement ici, jusqu'à rien à −18 dB."));
            q.setTip (fr ("Q : la largeur de la bande ; plus haut, plus étroite."));
            sens.slider.getProperties().set ("bipolar", true);
            sens.shown = [] (double v) { return (v > 0.05 ? "+" : "") + String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };

            const int x = 213, y = 549;
            power.setBounds (260 - 19 - x, 622 - 19 - y, 38, 38);
            previous.setBounds (430 - x, 607 - y, 28, 30);
            next.setBounds (458 - x, 607 - y, 28, 30);
            shape.setBounds (506 - x, 607 - y, 132, 30);
            listen.setBounds (650 - x, 607 - y, 76, 30);
            for (Component* c : std::initializer_list<Component*> { &power, &previous, &next, &shape, &listen, &freq, &sens, &q })
                addAndMakeVisible (c);
        }

        void place()
        {
            freq.place (822.0f - 213.0f, 628.0f - 549.0f, 29.0f, 13.5f);
            sens.place (962.0f - 213.0f, 628.0f - 549.0f, 29.0f, 13.5f);
            q.place (1102.0f - 213.0f, 628.0f - 549.0f, 29.0f, 13.5f);
        }

        String id (const char* what) const { return ShaperProcessor::bandId (band, what); }
        bool isOn() const                  { return processor.state.getRawParameterValue (id ("on"))->load() > 0.5f; }

        void bind()
        {
            listen.setToggleState (processor.listenBand.load() == display.getSelected(), dontSendNotification);

            if (const auto on = band >= 0 && isOn(); on != wasOn)
            {
                wasOn = on;
                repaint();
            }

            if (display.getSelected() == band)
                return;

            band = display.getSelected();
            wasOn = isOn();
            auto& s = processor.state;
            shapeAttachment.reset();
            shapeAttachment = fill (shape, s, id ("mode"));
            freq.follow (s, id ("freq"));
            sens.release();
            q.release();
            const bool cut = ShaperDisplay::isCut (band);
            if (! cut)
            {
                sens.follow (s, id ("sens"));
                q.follow (s, id ("q"));
            }
            sens.setVisible (! cut);
            q.setVisible (! cut);
            repaint();
        }

        void paint (Graphics& g) override
        {
            const char* names[shaper::kNumBands] = { "Low cut", "Band 1", "Band 2", "Band 3", "High cut" };
            if (band >= 0)
                sobre::write (g, names[band], 290.0f - 213.0f, 628.0f - 549.0f, sobre::text (18.0f), wasOn ? sobre::ink : sobre::low, Justification::left);
            sobre::box (g, previous.getBounds().getUnion (next.getBounds()).toFloat(), previous.isMouseOver() || next.isMouseOver());
        }

        ShaperProcessor& processor;
        ShaperDisplay& display;
        int band = -1;
        bool wasOn = false;
        Pad power, previous, next;
        ComboBox shape;
        Toggle listen { "Listen" };
        Dial freq { "Freq" }, sens { "Sens" }, q { "Q" };
        std::unique_ptr<ComboAttachment> shapeAttachment;
    };

    //==============================================================================
    /** Ce qui sort, la stéréo, le calcul. */
    struct Foot final : Component
    {
        explicit Foot (ShaperProcessor& p)
        {
            auto& s = p.state;
            const auto field = [&] (Field& f, const char* id, int x, int w, const char* tip)
            {
                f.follow (s, id);
                f.setTip (fr (tip));
                f.setBounds (x - 213, 22, w, 30);
                addAndMakeVisible (f);
            };
            const auto menu = [&] (ComboBox& box, const char* id, int x, int w, const char* tip)
            {
                attachments.push_back (fill (box, s, id));
                box.setTooltip (fr (tip));
                box.setBounds (x - 213, 22, w, 30);
                addAndMakeVisible (box);
            };

            field (mix, "mix", 265, 68, "Mix : le son d'origine mélangé au son traité. À 100 %, seulement le traité. Glissez vers le haut ou le bas.");
            field (out, "trim", 376, 74, "Out : le gain du son traité, pour revenir au niveau de l'original. Glissez vers le haut ou le bas.");
            menu (stereo, "stereo mode", 480, 112, "Mode stéréo : traiter la gauche et la droite, ou le mid et le side.");
            field (link, "stereo link", 642, 68, "Link : à 100 %, la détection se fait sur les deux canaux ensemble et la même réduction s'applique aux deux ; à 0 %, deux instances mono.");
            field (balance, "stereo balance", 781, 84, "Balance : la part de traitement de chaque canal. 100/100 : les deux ; 100/0 : seulement la gauche (ou le mid) ; 0/100 : seulement la droite (ou le side).");
            menu (window, "window length", 949, 98, "Window : le compromis temps / fréquence. Short : presque pas de résonance, idéal pour les clics, moins bon dans le grave. Long : plus doux, pour les sources riches. Medium : entre les deux.");
            menu (phase, "phase mode", 1106, 108, "Phase : Linear, plus précis pour les coupes chirurgicales, peut pré-sonner dans le grave ; Minimum, sans pré-écho, souvent plus naturel pour les boosts.");
        }

        void paint (Graphics& g) override
        {
            const auto label = [&] (const char* name, const Component& to)
            {
                sobre::write (g, name, (float) to.getX() - 9.0f, 41.5f, sobre::text (12.5f), sobre::dim, Justification::right);
            };
            label ("Mix", mix);
            label ("Out", out);
            label ("Link", link);
            label ("Balance", balance);
            label ("Window", window);
            label ("Phase", phase);
            sobre::vline (g, 464.0f - 213.0f, 26.0f, 48.0f);
            sobre::vline (g, 879.0f - 213.0f, 26.0f, 48.0f);
        }

        Field mix, out, link, balance;
        ComboBox stereo, window, phase;
        std::vector<std::unique_ptr<ComboAttachment>> attachments;
    };

    Image sigil() { return ImageCache::getFromMemory (BinaryData::sigil_png, BinaryData::sigil_pngSize); }
}

//==============================================================================
ShaperEditor::ShaperEditor (ShaperProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      bar (p.presets, p.state, "SHAPER", sigil(), kUnits, kUnits),
      display (p)
{
    setLookAndFeel (&look);

    front.onPaint = [] (Graphics& g)
    {
        sobre::vline (g, kColumnX, (float) kBarHeight, (float) kTotalHeight);
        sobre::hline (g, kColumnX, (float) kUnits, kBandY);
        sobre::hline (g, kColumnX, (float) kUnits, kFootY);
    };

    column = std::make_unique<Column> (p);
    band = std::make_unique<Band> (p, display);
    foot = std::make_unique<Foot> (p);
    column->setBounds (0, 53, 212, 737);
    display.setBounds (213, 53, 1077, 495);
    band->setBounds (213, 549, 1077, 165);
    foot->setBounds (213, 715, 1077, 75);

    for (Component* c : std::initializer_list<Component*> { column.get(), &display, band.get(), foot.get() })
        front.addAndMakeVisible (c);

    addAndMakeVisible (front);
    static_cast<Column*> (column.get())->place();
    static_cast<Band*> (band.get())->place();
    addAndMakeVisible (bar);
    bar.onThemeChanged = [this] { themeSeen = -1; };
    jassert (nuit::Bar::heightFor (kUnits) == kBarHeight);

    licenseOverlay = std::make_unique<license::Overlay> ("ONIRIQUE SHAPER", processor.license);
    addAndMakeVisible (*licenseOverlay);
    bar.setLicenceAction ([this] { licenseOverlay->openPage(); });

    constexpr int minWidth = kUnits * 7 / 10, maxWidth = kUnits * 2;
    const Point<int> smallest { minWidth, minWidth * kTotalHeight / kUnits }, largest { maxWidth, maxWidth * kTotalHeight / kUnits };
    setResizable (true, true);
    setResizeLimits (smallest.x, smallest.y, largest.x, largest.y);
    getConstrainer()->setFixedAspectRatio ((double) kUnits / (double) kTotalHeight);

    const auto opening = window::openingSize ({}, "ONIRIQUE SHAPER", { kUnits, kTotalHeight }, smallest, largest);
    const auto width = jmax (minWidth, jmin (opening.x, opening.y * kUnits / kTotalHeight));
    setSize (width, width * kTotalHeight / kUnits);

    timerCallback();
    startTimerHz (30);
}

ShaperEditor::~ShaperEditor()
{
    window::rememberOnThisComputer ("ONIRIQUE SHAPER", getWidth(), getHeight());
    setLookAndFeel (nullptr);
}

void ShaperEditor::timerCallback()
{
    static_cast<Column*> (column.get())->bind();
    static_cast<Band*> (band.get())->bind();

    // la couleur de l'interface (menu ⋯, ou changée dans une autre fenêtre de Shaper) : tout se redessine
    if (onirique::look::changedSince (themeSeen))
    {
        look.applyColours();
        sendLookAndFeelChange();
        facade::repaintAll (*this);
    }
}

void ShaperEditor::resized()
{
    const auto scale = (float) getWidth() / (float) kUnits;

    front.setBounds (0, 0, kUnits, kTotalHeight);
    front.setTransform (AffineTransform::scale (scale));

    bar.setPillWidth (licenseOverlay != nullptr ? licenseOverlay->pillWidth() : 0);
    bar.place (scale, getLocalBounds());

    if (licenseOverlay != nullptr)
        licenseOverlay->fit (getLocalBounds(), scale, bar.getPillArea(), Justification::centredRight);
}

void ShaperEditor::paint (Graphics& g)
{
    sobre::backdrop (g, getLocalBounds().toFloat());
}

} // namespace onirique
