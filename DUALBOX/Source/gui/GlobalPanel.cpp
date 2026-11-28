#include "GlobalPanel.h"

using namespace juce;
using namespace params;

//==============================================================================
GlobalPanel::GlobalPanel (TwinboxProcessor& p) : proc (p)
{
    auto& s = proc.apvts;
    xfade.attach (s, gXfade);
    multi.attach (s, gMulti);
    multi.setTooltip ("MULTI OUT: Section A e Section B su uscite separate. Nella DAW scegli come ingresso di una traccia audio "
                      "l'uscita \"Section A\" e su un'altra \"Section B\" del plug-in (se \"Section A\" non viene usata, la sezione A "
                      "resta sull'uscita principale). Il crossfader non viene usato.");
    master.attach (s, gMaster);
    tempo.attach (s, gTempo);
    run.attach (s, gRun);
    run.setTooltip ("Run the internal clock (used when the host transport is stopped / in standalone)");
    xfade.slider.setTooltip ("A/B mix: 0% = only Section A, 50% = 50/50, 100% = only Section B");
    for (auto* c : std::initializer_list<Component*> { &xfade, &master, &tempo, &run, &multi })
        addAndMakeVisible (c);
    setExpanded ((bool) proc.uiState.getProperty ("globalExpanded", true));
    startTimerHz (25);
}

void GlobalPanel::setExpanded (bool e)
{
    expanded = e;
    proc.uiState.setProperty ("globalExpanded", e, nullptr);
    for (auto* c : std::initializer_list<Component*> { &xfade, &master, &tempo, &run, &multi })
        c->setVisible (e);
    if (onToggle) onToggle();
    resized();
    repaint();
}

void GlobalPanel::mouseDown (const MouseEvent& e)
{
    if (! expanded || headerArea.contains (e.getPosition())) setExpanded (! expanded);
}

void GlobalPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::panel.darker (0.25f));
    g.fillRoundedRectangle (r, 5.0f);

    if (! expanded)
    {
        g.setColour (theme::accentG);
        g.fillRoundedRectangle (r.removeFromTop (4.0f).reduced (4.0f, 0.0f), 2.0f);
        g.setColour (theme::text);
        g.setFont (theme::font (13.0f, true));
        GlyphArrangement ga;
        ga.addLineOfText (theme::font (13.0f, true), String::fromUTF8 ("\xe2\x97\x80  GLOBAL CONTROL"), 0, 0);
        Path p; ga.createPath (p);
        const auto pb = p.getBounds();
        p.applyTransform (AffineTransform::rotation (-MathConstants<float>::halfPi)
                            .translated ((float) getWidth() * 0.5f + pb.getHeight() * 0.5f - 2.0f, (float) getHeight() * 0.5f + pb.getWidth() * 0.5f));
        g.fillPath (p);
        drawMeter (g, Rectangle<float> ((float) getWidth() * 0.5f - 3.0f, (float) getHeight() - 70.0f, 6.0f, 60.0f), proc.meter (2), theme::accentG);
        return;
    }

    auto h = headerArea.toFloat();
    g.setColour (theme::header);
    g.fillRoundedRectangle (h, 4.0f);
    g.setColour (theme::accentG);
    g.fillRect (h.getX(), h.getY() + 6, 3.0f, h.getHeight() - 12);
    g.setColour (theme::text);
    g.setFont (theme::font (13.0f, true));
    g.drawText ("GLOBAL CONTROL", h.withTrimmedLeft (12).toNearestInt(), Justification::centredLeft);
    g.setColour (theme::textDim);
    g.drawText (String::fromUTF8 ("\xe2\x96\xb6"), h.withTrimmedRight (10).toNearestInt(), Justification::centredRight);

    g.setFont (theme::font (11.0f, true));
    g.setColour (theme::accentA);
    g.drawText ("A", xfade.getX() - 2, xfade.getY() + xfade.getHeight() / 2 - 6, 14, 12, Justification::centred);
    g.setColour (theme::accentB);
    g.drawText ("B", xfade.getRight() - 12, xfade.getY() + xfade.getHeight() / 2 - 6, 14, 12, Justification::centred);

    g.setColour (theme::textDim);
    g.setFont (theme::font (10.5f));
    g.drawText (proc.hostIsPlaying() ? "HOST SYNC" : (proc.isPlaying() ? "INTERNAL CLOCK" : "STOPPED"),
                run.getRight() + 10, run.getY(), 140, run.getHeight(), Justification::centredLeft);

    // section separators
    g.setColour (theme::header);
    for (int y : { xfade.getBottom() + 4 })
        g.drawHorizontalLine (y, 12.0f, (float) getWidth() - 12.0f);
    drawMeter (g, meterArea.toFloat(), proc.meter (2), theme::accentG);
}

void GlobalPanel::resized()
{
    auto r = getLocalBounds().reduced (8);
    if (! expanded) { headerArea = getLocalBounds(); meterArea = {}; return; }
    headerArea = r.removeFromTop (28);
    r.removeFromTop (8);

    xfade.setBounds (r.removeFromTop (140).withSizeKeepingCentre (150, 140));
    r.removeFromTop (16);
    auto row = r.removeFromTop (jmin (120, r.getHeight()));
    master.setBounds (row.removeFromLeft (row.getWidth() / 2 - 10));
    tempo.setBounds (row.removeFromLeft (row.getWidth() - 20));
    r.removeFromTop (10);
    auto runRow = r.removeFromTop (26);
    run.setBounds (runRow.withWidth (70).withX (r.getX() + 8));
    r.removeFromTop (8);
    multi.setBounds (r.removeFromTop (26).withWidth (110).withX (r.getX() + 8));
    meterArea = row.reduced (4, 6);
}
