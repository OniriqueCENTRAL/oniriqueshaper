// Onirique Shaper — l'écran
#include "ShaperDisplay.h"

namespace onirique
{

using namespace theme;

namespace
{
    constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;
    constexpr float kCurveRange = 18.0f;    // la courbe : ±18 dB d'un bord à l'autre, la course des bandes
    constexpr float kActionRange = 24.0f;   // ce qui est coupé ou poussé : 24 dB sur toute la hauteur
    constexpr float kSpectrumFloor = -96.0f;

    const char* const kShortNames[shaper::kNumBands] = { "LC", "1", "2", "3", "HC" };

    float hzAt (int i, int points) { return 20.0f * std::pow (1000.0f, (float) i / (float) (points - 1)); }
}

//==============================================================================
ShaperDisplay::ShaperDisplay (ShaperProcessor& p) : processor (p)
{
    settings = processor.readSettings();
    startTimerHz (30);
}

ShaperDisplay::~ShaperDisplay()
{
    processor.listenBand = -1;
}

void ShaperDisplay::select (int band)
{
    band = jlimit (0, shaper::kNumBands - 1, band);

    // Changer de bande arrête l'écoute de l'autre.
    if (processor.listenBand.load() >= 0 && processor.listenBand.load() != band)
        setListening (-1);

    processor.selectedBand = band;
    repaint();
}

void ShaperDisplay::setListening (int band)
{
    processor.listenBand = band;
    repaint();
}

void ShaperDisplay::timerCallback()
{
    settings = processor.readSettings();

    const auto& engine = processor.getEngine();
    const int bins = engine.getDisplayBins();

    if (bins > 0 && engine.getFrameCount() != lastFrame)
    {
        lastFrame = engine.getFrameCount();

        // La fenêtre ou l'oversample a changé : de nouveaux bins.
        if ((int) inputDb.size() != bins || binHz != engine.getDisplayBinHz())
        {
            binHz = engine.getDisplayBinHz();
            inputDb.assign ((size_t) bins, kSpectrumFloor);
            gainDb.assign ((size_t) bins, 0.0f);
            outputDb.assign ((size_t) bins, kSpectrumFloor);
        }

        const float* in = engine.getInputDb();
        const float* gain = engine.getGainDb();
        float most = 0.0f;

        for (int k = 0; k < bins; ++k)
        {
            const float db = jmax (kSpectrumFloor, in[k]);
            inputDb[(size_t) k] += (db - inputDb[(size_t) k]) * (db > inputDb[(size_t) k] ? 0.7f : 0.25f);
            gainDb[(size_t) k] += (gain[k] - gainDb[(size_t) k]) * (std::abs (gain[k]) > std::abs (gainDb[(size_t) k]) ? 0.8f : 0.3f);
            outputDb[(size_t) k] = jmax (kSpectrumFloor, inputDb[(size_t) k] + gainDb[(size_t) k]);   // ce qui sort
            if (std::abs (gainDb[(size_t) k]) > std::abs (most))
                most = gainDb[(size_t) k];
        }

        deepest += (most - deepest) * (std::abs (most) > std::abs (deepest) ? 1.0f : 0.15f);
    }

    repaint();
}

//==============================================================================
Rectangle<float> ShaperDisplay::plotArea() const
{
    return { 49.0f, 35.0f, 962.0f, 416.0f };   // dans la façade : 262, 88
}

float ShaperDisplay::xForHz (float hz) const
{
    const auto plot = plotArea();
    const auto t = std::log (jlimit (kMinHz, kMaxHz, hz) / kMinHz) / std::log (kMaxHz / kMinHz);
    return plot.getX() + t * plot.getWidth();
}

float ShaperDisplay::hzForX (float x) const
{
    const auto plot = plotArea();
    const auto t = jlimit (0.0f, 1.0f, (x - plot.getX()) / plot.getWidth());
    return kMinHz * std::pow (kMaxHz / kMinHz, t);
}

float ShaperDisplay::yForCurveDb (float db) const
{
    const auto plot = plotArea();
    return plot.getCentreY() - db / kCurveRange * plot.getHeight() * 0.5f;
}

float ShaperDisplay::curveDbForY (float y) const
{
    const auto plot = plotArea();
    return (plot.getCentreY() - y) / (plot.getHeight() * 0.5f) * kCurveRange;
}

float ShaperDisplay::yForSpectrumDb (float db) const
{
    const auto plot = plotArea();
    const auto t = jlimit (0.0f, 1.0f, (db - kSpectrumFloor) / -kSpectrumFloor);
    return plot.getBottom() - t * plot.getHeight();
}

Point<float> ShaperDisplay::nodePosition (int band) const
{
    const auto& b = settings.bands[band];
    // Une coupe n'a pas de sensibilité à elle : son point suit la courbe.
    const auto db = isCut (band) ? shaper::sensitivityDb (settings, b.freq) : b.sens;
    return { xForHz (b.freq), yForCurveDb (jlimit (-kCurveRange, kCurveRange, db)) };
}

int ShaperDisplay::nodeAt (Point<float> p) const
{
    int best = -1;
    float bestDistance = 14.0f;

    for (int b = 0; b < shaper::kNumBands; ++b)
    {
        const auto d = nodePosition (b).getDistanceFrom (p);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = b;
        }
    }
    return best;
}

std::array<float, ShaperDisplay::kPoints> ShaperDisplay::sample (const std::vector<float>& values, bool tilt) const
{
    std::array<float, kPoints> out;
    out.fill (tilt ? kSpectrumFloor : 0.0f);
    const int last = (int) values.size() - 1;
    if (last < 1)
        return out;

    const float spread = std::pow (2.0f, 1.0f / 24.0f);   // ±1/24 d'octave : 1/12 en tout
    for (int i = 0; i < kPoints; ++i)
    {
        const float hz = hzAt (i, kPoints);
        const int k0 = jlimit (0, last, (int) std::ceil (hz / spread / (float) binHz));
        const int k1 = jlimit (0, last, (int) std::floor (hz * spread / (float) binHz));
        if (k1 <= k0)
        {
            const auto pos = jlimit (0.0f, (float) last - 1.0f, hz / (float) binHz);
            const auto k = (int) pos;
            out[(size_t) i] = values[(size_t) k] + (values[(size_t) k + 1] - values[(size_t) k]) * (pos - (float) k);
        }
        else
        {
            float sum = 0.0f;
            for (int k = k0; k <= k1; ++k)
                sum += values[(size_t) k];
            out[(size_t) i] = sum / (float) (k1 - k0 + 1);
        }
        // Une pente de +4,5 dB par octave, pour que le spectre se lise comme on l'entend.
        if (tilt)
            out[(size_t) i] += 4.5f * std::log2 (hz / 1000.0f);
    }
    return out;
}

Path ShaperDisplay::smoothPath (const std::array<float, kPoints>& ys, bool closeToBottom, float bottom) const
{
    std::array<Point<float>, kPoints> pt;
    for (int i = 0; i < kPoints; ++i)
        pt[(size_t) i] = { xForHz (hzAt (i, kPoints)), ys[(size_t) i] };

    Path p;
    p.preallocateSpace (kPoints * 7 + 8);
    if (closeToBottom) { p.startNewSubPath (pt[0].x, bottom); p.lineTo (pt[0]); }
    else p.startNewSubPath (pt[0]);
    for (int i = 0; i < kPoints - 1; ++i)
    {
        const auto& p0 = pt[(size_t) jmax (0, i - 1)];
        const auto& p1 = pt[(size_t) i];
        const auto& p2 = pt[(size_t) i + 1];
        const auto& p3 = pt[(size_t) jmin (kPoints - 1, i + 2)];
        p.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
    }
    if (closeToBottom) { p.lineTo (pt[(size_t) kPoints - 1].x, bottom); p.closeSubPath(); }
    return p;
}

//==============================================================================
void ShaperDisplay::paint (Graphics& g)
{
    const auto plot = plotArea();
    paintGrid (g, plot);
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (plot.toNearestInt());
        paintSpectrum (g, plot);
        paintCurve (g, plot);
    }
    paintReadouts (g, plot);
}

void ShaperDisplay::paintGrid (Graphics& g, Rectangle<float> plot)
{
    const auto small = sobre::mono (11.5f);

    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        sobre::vline (g, xForHz (hz), plot.getY(), plot.getBottom(), Colour (0xff1d1a1d));
        sobre::write (g, hz < 1000.0f ? String ((int) hz) : String ((int) (hz / 1000.0f)) + "k", xForHz (hz), plot.getBottom() + 18.0f, small, sobre::dim);
    }

    // La sensibilité à gauche ; à droite, dans la couleur de l'action, ce que Shaper coupe ou pousse.
    for (int db = 12; db >= -12; db -= 6)
    {
        const auto y = yForCurveDb ((float) db);
        sobre::hline (g, plot.getX(), plot.getRight(), y, db == 0 ? sobre::axis : sobre::grid);
        sobre::write (g, (db > 0 ? "+" : "") + String (db), plot.getX() - 10.0f, y + 4.0f, small, sobre::dim, Justification::right);

        const auto line = (12 - db) / 6 + 1;
        sobre::write (g, settings.boost ? "+" + String (4 * (6 - line)) : String (-4 * line), plot.getRight() + 10.0f, y + 4.0f, small,
                      onirique::look::tint (0xffff7a87), Justification::left);
    }
}

void ShaperDisplay::paintSpectrum (Graphics& g, Rectangle<float> plot)
{
    if (inputDb.empty())
        return;

    std::array<float, kPoints> yIn, yOut;
    const auto in = sample (inputDb), out = sample (outputDb);
    for (int i = 0; i < kPoints; ++i)
    {
        yIn[(size_t) i] = yForSpectrumDb (in[(size_t) i]);
        yOut[(size_t) i] = yForSpectrumDb (out[(size_t) i]);
    }

    // La sortie en surface, l'entrée en trait : l'écart entre les deux, c'est ce que Shaper enlève (ou ajoute).
    const auto body = onirique::look::tint (0xffe08a94);
    g.setGradientFill (ColourGradient (body.withAlpha (0.42f), 0.0f, plot.getCentreY() - 40.0f, body.withAlpha (0.05f), 0.0f, plot.getBottom(), false));
    g.fillPath (smoothPath (yOut, true, plot.getBottom()));
    g.setColour (Colour (0xff8a8184));
    g.strokePath (smoothPath (yIn, false, 0.0f), PathStrokeType (1.3f, PathStrokeType::curved));

    // Ce qui est coupé, pendu au haut de l'écran ; ce qui est poussé, monté du bas. L'échelle est à droite.
    const auto gain = sample (gainDb, false);
    const float edge = settings.boost ? plot.getBottom() : plot.getY();
    std::array<float, kPoints> yGain;
    for (int i = 0; i < kPoints; ++i)
        yGain[(size_t) i] = edge + (settings.boost ? -1.0f : 1.0f) * jmin (kActionRange, std::abs (gain[(size_t) i])) / kActionRange * plot.getHeight();
    const auto change = smoothPath (yGain, false, 0.0f);
    Path area (change);
    area.lineTo (plot.getRight(), edge);
    area.lineTo (plot.getX(), edge);
    area.closeSubPath();
    const auto accent = sobre::accent();
    g.setGradientFill (ColourGradient (accent.withAlpha (0.6f), 0.0f, edge, accent.withAlpha (0.2f), 0.0f, plot.getCentreY(), false));
    g.fillPath (area);
    g.setColour (accent);
    g.strokePath (change, PathStrokeType (1.8f, PathStrokeType::curved));
}

void ShaperDisplay::paintCurve (Graphics& g, Rectangle<float> plot)
{
    // La bande écoutée : sa zone éclairée.
    if (const int listening = processor.listenBand.load(); listening >= 0)
    {
        Path zone;
        zone.startNewSubPath (plot.getX(), plot.getBottom());
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
            zone.lineTo (x, plot.getBottom() - shaper::bandCoverage (settings, listening, hzForX (x)) * plot.getHeight());
        zone.lineTo (plot.getRight(), plot.getBottom());
        zone.closeSubPath();
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillPath (zone);
    }

    std::array<float, kPoints> ys;
    for (int i = 0; i < kPoints; ++i)
        ys[(size_t) i] = yForCurveDb (jmax (-kCurveRange - 2.0f, shaper::sensitivityDb (settings, hzAt (i, kPoints))));
    g.setColour (Colours::white);
    g.strokePath (smoothPath (ys, false, 0.0f), PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
}

void ShaperDisplay::paintReadouts (Graphics& g, Rectangle<float> plot)
{
    // Les points ; celui choisi, plein.
    for (int pass = 0; pass < 2; ++pass)
        for (int b = 0; b < shaper::kNumBands; ++b)
        {
            const bool chosen = b == getSelected(), on = settings.bands[b].on, hot = b == hovered || b == dragging;
            if (chosen != (pass == 1))
                continue;

            const auto c = nodePosition (b);
            const auto disc = [&c] (float r) { return Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c); };
            if (chosen)
            {
                g.setColour (sobre::accent().withAlpha (0.25f));
                g.fillEllipse (disc (17.0f));
            }
            const auto r = hot ? 12.0f : 10.5f;
            g.setColour (chosen && on ? sobre::accent() : sobre::ground);
            g.fillEllipse (disc (r));
            g.setColour (on ? Colours::white : hot ? sobre::dim : sobre::low);
            g.drawEllipse (disc (r), 2.0f);
            g.setFont (sobre::text (isCut (b) ? 9.5f : 11.5f));
            g.drawText (kShortNames[b], disc (r), Justification::centred, false);
        }

    // La légende, au-dessus de l'écran.
    float x = plot.getRight() - 352.0f;
    for (const auto& [name, colour, width] : { std::tuple { "Sensitivity", Colours::white, 86.0f }, { settings.boost ? "Boost" : "Cut", sobre::accent(), 46.0f },
                                               { "Output", onirique::look::tint (0xffb8747c), 66.0f }, { "Input", Colour (0xff8a8184), 50.0f } })
    {
        g.setColour (colour);
        g.fillRoundedRectangle (x, plot.getY() - 16.0f, 14.0f, 3.0f, 1.5f);
        sobre::write (g, name, x + 20.0f, plot.getY() - 10.0f, sobre::text (12.0f), sobre::dim, Justification::left);
        x += width + 28.0f;
    }

    // La plus forte action du moment.
    const auto y = settings.boost ? plot.getBottom() - 14.0f : plot.getY() + 26.0f;
    const auto value = (deepest > 0.05f ? "+" : "") + String (std::abs (deepest) < 0.05f ? 0.0f : deepest, 1) + " dB";
    const auto figures = sobre::mono (16.0f);
    sobre::write (g, value, plot.getX() + 10.0f, y, figures, sobre::ink, Justification::left);
    sobre::write (g, settings.boost ? "max boost" : "max cut", plot.getX() + 24.0f + GlyphArrangement::getStringWidth (figures, value), y,
                  sobre::text (12.5f), sobre::dim, Justification::left);
}

//==============================================================================
void ShaperDisplay::setParam (const String& id, float value)
{
    if (auto* p = processor.state.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ShaperDisplay::gesture (int band, bool begin)
{
    for (auto* what : { "freq", "sens", "q" })
        if (auto* p = processor.state.getParameter (ShaperProcessor::bandId (band, what)))
            begin ? p->beginChangeGesture() : p->endChangeGesture();
}

void ShaperDisplay::mouseMove (const MouseEvent& e)
{
    const auto now = nodeAt (e.position);
    if (now != hovered)
    {
        hovered = now;
        setMouseCursor (hovered >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void ShaperDisplay::mouseExit (const MouseEvent&)
{
    hovered = -1;
    repaint();
}

void ShaperDisplay::mouseDown (const MouseEvent& e)
{
    const auto node = nodeAt (e.position);

    if (node < 0)
        return;

    select (node);
    dragging = node;
    dragStartY = e.position.y;
    dragStartQ = settings.bands[node].q;
    gesture (node, true);

    // Alt en glissant : on écoute la bande le temps du geste.
    if (e.mods.isAltDown())
    {
        altListening = true;
        setListening (node);
    }
}

void ShaperDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0)
        return;

    const auto plot = plotArea();

    // Cmd (Ctrl) en glissant : la largeur, vers le haut plus étroite.
    if (e.mods.isCommandDown() && ! isCut (dragging))
    {
        const auto q = jlimit (0.1f, 10.0f, dragStartQ * std::pow (2.0f, (dragStartY - e.position.y) / 60.0f));
        setParam (ShaperProcessor::bandId (dragging, "q"), q);
    }
    else
    {
        setParam (ShaperProcessor::bandId (dragging, "freq"), hzForX (jlimit (plot.getX(), plot.getRight(), e.position.x)));
        if (! isCut (dragging))
            setParam (ShaperProcessor::bandId (dragging, "sens"),
                      jlimit (-18.0f, 18.0f, curveDbForY (jlimit (plot.getY(), plot.getBottom(), e.position.y))));
    }

    settings = processor.readSettings();
    repaint();
}

void ShaperDisplay::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        gesture (dragging, false);
    dragging = -1;

    if (altListening)
    {
        altListening = false;
        setListening (-1);
    }
}

void ShaperDisplay::mouseDoubleClick (const MouseEvent& e)
{
    const auto node = nodeAt (e.position);
    if (node < 0)
        return;

    if (auto* p = processor.state.getParameter (ShaperProcessor::bandId (node, "on")))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void ShaperDisplay::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    auto node = nodeAt (e.position);
    if (node < 0)
        node = plotArea().contains (e.position) ? getSelected() : -1;
    if (node < 0 || isCut (node))
        return;

    const auto id = ShaperProcessor::bandId (node, "q");
    if (auto* p = processor.state.getParameter (id))
    {
        const auto q = processor.state.getRawParameterValue (id)->load();
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (jlimit (0.1f, 10.0f, q * std::pow (1.25f, wheel.deltaY * 4.0f))));
        p->endChangeGesture();
    }
}

String ShaperDisplay::descriptionAt (Point<int> at) const
{
    if (nodeAt (at.toFloat()) >= 0)
        return fr ("Cliquez pour montrer ses réglages sous l'écran ; glissez pour la fréquence et la sensibilité ; Cmd (Ctrl) en glissant ou la molette pour la largeur ; Alt en glissant pour l'écouter ; double-clic pour l'éteindre ou la rallumer.");

    if (plotArea().contains (at.toFloat()))
        return fr ("Pendu au haut de l'écran : ce que Shaper coupe en ce moment, fréquence par fréquence (en boost, ce qu'il pousse, monté du bas) ; l'échelle est à droite. Le trait gris : le spectre qui entre ; la surface : celui qui sort. La ligne blanche : la courbe de sensibilité, une pondération de la détection et non un EQ ; son échelle est à gauche.");

    return {};
}

} // namespace onirique
