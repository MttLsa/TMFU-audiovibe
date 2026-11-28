#include "SectionFilter.h"

using namespace juce;
using namespace params;

//==============================================================================
void FilterCurve::timerCallback()
{
    const std::array<float, 7> now { v ("hp_on"), v ("hp"), v ("bp_on"), v ("bp"), v ("lp_on"), v ("lp"), v ("res") };
    if (now != last) { last = now; repaint(); }
}

void FilterCurve::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (theme::outline);
    g.fillRoundedRectangle (b, 3.0f);
    const double q = 0.5 + std::pow (v ("res") * 0.01, 1.5) * 14.5;
    // same priority as the audio (only one filter at a time)
    const bool hpOn = v ("hp_on") > 0.5f, bpOn = ! hpOn && v ("bp_on") > 0.5f, lpOn = ! hpOn && ! bpOn && v ("lp_on") > 0.5f;
    const double fh = v ("hp"), fb = v ("bp"), fl = v ("lp");
    const double bpMakeup = std::max (1.0, std::sqrt (q));

    Path p;
    const int n = jmax (2, getWidth());
    for (int i = 0; i < n; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, (double) i / (n - 1));
        double mag = 1.0;
        auto den = [q] (double w) { return std::sqrt ((1 - w * w) * (1 - w * w) + (w / q) * (w / q)); };
        if (hpOn) { const double w = f / fh; mag *= (w * w) / den (w); }
        if (bpOn) { const double w = f / fb; mag *= bpMakeup * (w / q) / den (w); }
        if (lpOn) { const double w = f / fl; mag *= 1.0 / den (w); }
        const double db = jlimit (-36.0, 24.0, 20.0 * std::log10 (jmax (1.0e-6, mag)));
        const float y = b.getY() + (float) ((24.0 - db) / 60.0) * b.getHeight();
        if (i == 0) p.startNewSubPath (b.getX() + (float) i, y); else p.lineTo (b.getX() + (float) i, y);
    }
    Path fill (p);
    fill.lineTo (b.getRight(), b.getBottom()); fill.lineTo (b.getX(), b.getBottom()); fill.closeSubPath();
    g.setColour (accent.withAlpha (0.15f));
    g.fillPath (fill);
    g.setColour (accent);
    g.strokePath (p, PathStrokeType (1.4f));
    g.setColour (theme::textDim.withAlpha (0.35f));
    const float y0 = b.getY() + (24.0f / 60.0f) * b.getHeight();
    g.drawHorizontalLine ((int) y0, b.getX(), b.getRight());
}

//==============================================================================
SectionFilterPanel::SectionFilterPanel (TwinboxProcessor& p, int section, Colour accent)
    : Panel ("SECTION FILTER", accent),
      hp (" ", accent), bp (" ", accent), lp (" ", accent), res ("Resonance", accent),
      hpOn ("HP", accent), bpOn ("BP", accent), lpOn ("LP", accent),
      curve (p, section, accent)
{
    auto& s = p.apvts;
    hp.attach (s, sfId (section, "hp")); bp.attach (s, sfId (section, "bp")); lp.attach (s, sfId (section, "lp"));
    hpOn.attach (s, sfId (section, "hp_on")); bpOn.attach (s, sfId (section, "bp_on")); lpOn.attach (s, sfId (section, "lp_on"));
    res.attach (s, sfId (section, "res"));
    hp.slider.setTooltip ("Passa-alto: aperto tutto a sinistra (20 Hz), gira a destra per chiudere");
    lp.slider.setTooltip ("Passa-basso: aperto tutto a destra (20 kHz), gira a sinistra per chiudere");
    bp.slider.setTooltip ("Passa-banda: frequenza centrale");
    for (auto* t : { &hpOn, &bpOn, &lpOn })
        t->setTooltip ("Accende questo filtro della sezione (uno alla volta: accenderne uno spegne gli altri; Resonance in comune)");
    for (auto* c : std::initializer_list<Component*> { &hp, &bp, &lp, &res, &hpOn, &bpOn, &lpOn, &curve })
        addAndMakeVisible (c);
}

void SectionFilterPanel::resized()
{
    Panel::resized();
    auto r = content();
    auto tog = r.removeFromTop (22);
    r.removeFromTop (2);
    const int knobH = jmax (50, (r.getHeight() - 4) / 2);
    auto kn = r.removeFromTop (knobH);
    const int w = tog.getWidth() / 3;
    Toggle* ts[] { &hpOn, &bpOn, &lpOn };
    Knob* ks[] { &hp, &bp, &lp };
    for (int i = 0; i < 3; ++i)
    {
        ts[i]->setBounds ((i == 2 ? tog : tog.removeFromLeft (w)).reduced (3, 0));
        ks[i]->setBounds (i == 2 ? kn : kn.removeFromLeft (w));
    }
    r.removeFromTop (4);
    res.setBounds (r.removeFromLeft (w));
    curve.setBounds (r.reduced (4, 6));
}
