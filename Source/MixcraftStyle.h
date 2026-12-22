#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "GridPainter.h"

//==============================================================================
/** Colours and drawing shared by every part of the UI, matched to Mixcraft 9's dark theme. */
namespace MixcraftStyle
{
    constexpr juce::uint32 window      = 0xff202020;
    constexpr juce::uint32 toolbar     = 0xff20201f;
    constexpr juce::uint32 control     = 0xff414242;
    constexpr juce::uint32 controlHi   = 0xff4e4f4f;
    constexpr juce::uint32 headerDark  = 0xff1c1c1c;
    constexpr juce::uint32 active      = 0xff005dd8;
    constexpr juce::uint32 activeLight = 0xff278ce5;
    constexpr juce::uint32 ruler       = 0xff131313;
    constexpr juce::uint32 lane        = 0xff2f2f2f;
    constexpr juce::uint32 gridBeat    = 0xff3c3c3c;
    constexpr juce::uint32 gridBar     = 0xff000000;
    constexpr juce::uint32 separator   = 0xff000000;
    constexpr juce::uint32 clipBorder  = 0xffb4b4b4;
    constexpr juce::uint32 lcd         = 0xff050607;
    constexpr juce::uint32 lcdBorder   = 0xff555555;
    constexpr juce::uint32 lcdText     = 0xff00a6ff;
    constexpr juce::uint32 record      = 0xffbf0000;
    constexpr juce::uint32 playhead    = 0xffffff99;
    constexpr juce::uint32 playheadShadow = 0xff919191;
    constexpr juce::uint32 textDim     = 0xffa0a1a1;
    constexpr juce::uint32 muteOn      = 0xffb35a00;

    constexpr int clipTitleHeight = 15;
    constexpr int colourStripWidth = 7;

    inline juce::Font font (float height, bool bold = false)
    {
        return juce::FontOptions ("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain);
    }

    //==========================================================================
    /** Title bar, body, waveform and centre-line colours for a clip of a given track colour. */
    struct ClipColours
    {
        juce::Colour title, body, wave, centre;
    };

    inline ClipColours clipColours (juce::Colour title)
    {
        struct Entry { juce::uint32 title, body, wave, centre; };

        static const Entry known[] = {
            { 0xffeebb11, 0xffffe363, 0xff3f3818, 0xffe8f8d8 },   // yellow
            { 0xff218142, 0xff82c882, 0xff203220, 0xffc9f1df },   // green
            { 0xff2a6fd0, 0xff8fbaf0, 0xff14243c, 0xffdbeafc },   // blue
            { 0xff7d2a8f, 0xffc99bd6, 0xff2c1232, 0xfff0e0f6 },   // purple
            { 0xffc0392b, 0xfff0a294, 0xff3c1410, 0xfffbe3de },   // red
            { 0xffe07020, 0xfff8bc84, 0xff3c2008, 0xfffdecdc },   // orange
            { 0xff16a08a, 0xff84d8c8, 0xff0e2e28, 0xffdcf6f0 },   // teal
            { 0xffd04a88, 0xfff2a6c8, 0xff3a1024, 0xfffce4ef },   // pink
        };

        for (const auto& e : known)
            if (title.getARGB() == e.title)
                return { juce::Colour (e.title), juce::Colour (e.body), juce::Colour (e.wave), juce::Colour (e.centre) };

        return { title, title.interpolatedWith (juce::Colours::white, 0.45f),
                 title.darker (2.2f), title.interpolatedWith (juce::Colours::white, 0.85f) };
    }

    //==========================================================================
    /** The little play / mute / loop symbols at the start of a Mixcraft clip title. */
    inline float paintClipTitleIcons (juce::Graphics& g, juce::Rectangle<float> title)
    {
        const auto ink = juce::Colours::black;
        g.setColour (ink);

        float x = title.getX() + 3.0f;
        const float cy = title.getCentreY();

        juce::Path tri;
        tri.addTriangle (x, cy - 3.0f, x, cy + 3.0f, x + 4.0f, cy);
        g.fillPath (tri);
        x += 7.0f;

        auto divider = [&g, &title] (float dx)
        {
            g.fillRect (dx, title.getY() + 1.0f, 1.0f, title.getHeight() - 2.0f);
        };

        divider (x);
        x += 3.0f;
        g.drawEllipse (x, cy - 4.0f, 8.0f, 8.0f, 1.2f);
        g.drawLine (x + 1.5f, cy + 2.5f, x + 6.5f, cy - 2.5f, 1.2f);
        x += 11.0f;

        divider (x);
        x += 3.0f;
        juce::Path loop;
        loop.addCentredArc (x + 4.0f, cy + 0.5f, 4.0f, 4.0f, 0.0f, 0.5f, juce::MathConstants<float>::twoPi - 0.2f, true);
        g.strokePath (loop, juce::PathStrokeType (1.2f));
        g.drawLine (x + 5.5f, cy - 3.5f, x + 8.5f, cy - 3.5f, 1.2f);
        g.drawLine (x + 8.0f, cy - 4.0f, x + 8.0f, cy - 1.0f, 1.2f);
        x += 11.0f;

        divider (x);
        return x + 3.0f;
    }

    /**
        Draws a Mixcraft clip (border, coloured title bar with icons and name, lighter body)
        and returns the body area for the waveform.
    */
    inline juce::Rectangle<float> paintClip (juce::Graphics& g, juce::Rectangle<float> r,
                                             const ClipColours& colours, const juce::String& name,
                                             bool showIcons = true)
    {
        g.setColour (juce::Colour (clipBorder));
        g.fillRect (r);

        auto inner = r.reduced (1.0f, 1.0f);
        auto title = inner.removeFromTop (juce::jmin ((float) clipTitleHeight, inner.getHeight()));

        g.setColour (colours.title);
        g.fillRect (title);

        if (inner.getHeight() > 1.0f)
        {
            g.setColour (juce::Colour (clipBorder));
            g.fillRect (inner.removeFromTop (1.0f));
            g.setColour (colours.body);
            g.fillRect (inner);
        }

        if (title.getWidth() > 12.0f)
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (title.toNearestInt());

            const float textX = showIcons && title.getWidth() > 60.0f ? paintClipTitleIcons (g, title)
                                                                      : title.getX() + 3.0f;
            g.setColour (juce::Colours::black);
            g.setFont (font (13.0f));
            g.drawText (name, juce::Rectangle<float> (textX, title.getY(), title.getRight() - textX - 2.0f, title.getHeight()),
                        juce::Justification::centredLeft, true);
        }

        return inner;
    }

    /** Mixcraft-style peak waveform for a block of samples, drawn into a clip body. */
    inline void paintPeaks (juce::Graphics& g, juce::Rectangle<float> body, const ClipColours& colours,
                            const juce::AudioBuffer<float>& audio, int channel,
                            double firstSample, double samplesPerPixel)
    {
        if (body.getHeight() < 2.0f || audio.getNumSamples() == 0 || samplesPerPixel <= 0.0)
            return;

        g.setColour (colours.centre);
        g.fillRect (body.getX(), body.getCentreY() - 0.5f, body.getWidth(), 1.0f);

        const auto* data = audio.getReadPointer (juce::jlimit (0, audio.getNumChannels() - 1, channel));
        const int numSamples = audio.getNumSamples();
        const int stride = juce::jmax (1, (int) (samplesPerPixel / 48.0));
        const float half = body.getHeight() * 0.5f - 1.0f;

        g.setColour (colours.wave);

        for (int px = 0; px < (int) body.getWidth(); ++px)
        {
            const auto s0 = (int64_t) (firstSample + px * samplesPerPixel);
            const auto s1 = (int64_t) (firstSample + (px + 1) * samplesPerPixel);

            if (s1 <= 0 || s0 >= numSamples)
                continue;

            float peak = 0.0f;

            for (auto s = juce::jmax<int64_t> (0, s0); s < juce::jmin<int64_t> (numSamples, juce::jmax (s1, s0 + 1)); s += stride)
                peak = juce::jmax (peak, std::abs (data[s]));

            const float h = juce::jmin (1.0f, peak) * half;

            if (h >= 0.5f)
                g.fillRect (body.getX() + (float) px, body.getCentreY() - h, 1.0f, h * 2.0f);
        }
    }

    //==========================================================================
    /** Lane background with Mixcraft's grid: bars black, beats grey; seconds when there is no tempo. */
    inline void paintLaneBackground (juce::Graphics& g, juce::Rectangle<float> area, const TempoGrid& tempo,
                                     double viewStartSec, double viewEndSec)
    {
        g.setColour (juce::Colour (lane));
        g.fillRect (area);

        const double span = juce::jmax (0.01, viewEndSec - viewStartSec);

        if (tempo.isValid())
        {
            tempo.forEachLine (viewStartSec, viewEndSec, area.getWidth(), [&] (double t, long long beat)
            {
                const float x = area.getX() + (float) ((t - viewStartSec) / span) * area.getWidth();
                g.setColour (juce::Colour (beat % tempo.beatsPerBar == 0 ? gridBar : gridBeat));
                g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            });
            return;
        }

        const double step = span > 120.0 ? 10.0 : span > 40.0 ? 5.0 : span > 10.0 ? 1.0 : 0.5;

        for (double t = std::ceil (viewStartSec / step) * step; t <= viewEndSec; t += step)
        {
            const float x = area.getX() + (float) ((t - viewStartSec) / span) * area.getWidth();
            g.setColour (juce::Colour (gridBeat));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
        }
    }

    inline void paintPlayhead (juce::Graphics& g, float x, float top, float bottom)
    {
        g.setColour (juce::Colour (playhead));
        g.fillRect (x, top, 1.0f, bottom - top);
        g.setColour (juce::Colour (playheadShadow));
        g.fillRect (x + 1.0f, top, 1.0f, bottom - top);
    }

    /** Track header box: dark panel, colour strip on the left, black separator underneath. */
    inline void paintTrackHeader (juce::Graphics& g, juce::Rectangle<int> header, juce::Colour strip)
    {
        g.setColour (juce::Colour (window));
        g.fillRect (header);
        g.setColour (strip);
        g.fillRect (header.withWidth (colourStripWidth));
    }

    /** The rounded #414242 strip that holds a track's mute / solo / fx buttons. */
    inline void paintControlStrip (juce::Graphics& g, juce::Rectangle<int> area)
    {
        g.setColour (juce::Colour (control));
        g.fillRect (area);
    }

    //==========================================================================
    enum class Icon { folder, save, undo, redo, home, rewind, play, stop, fastForward, end, loop, record };

    inline void paintIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> r, juce::Colour colour)
    {
        g.setColour (colour);
        const float cx = r.getCentreX(), cy = r.getCentreY();
        const float s = juce::jmin (r.getWidth(), r.getHeight());

        auto triangle = [&g] (float x, float y, float w, float h, bool right)
        {
            juce::Path p;

            if (right)
                p.addTriangle (x, y, x, y + h, x + w, y + h * 0.5f);
            else
                p.addTriangle (x + w, y, x + w, y + h, x, y + h * 0.5f);

            g.fillPath (p);
        };

        switch (icon)
        {
            case Icon::folder:
            {
                const auto b = juce::Rectangle<float> (s * 0.9f, s * 0.7f).withCentre ({ cx, cy });
                juce::Path p;
                p.startNewSubPath (b.getX(), b.getY());
                p.lineTo (b.getX() + b.getWidth() * 0.4f, b.getY());
                p.lineTo (b.getX() + b.getWidth() * 0.5f, b.getY() + b.getHeight() * 0.18f);
                p.lineTo (b.getRight(), b.getY() + b.getHeight() * 0.18f);
                p.lineTo (b.getRight(), b.getBottom());
                p.lineTo (b.getX(), b.getBottom());
                p.closeSubPath();
                g.fillPath (p);
                break;
            }

            case Icon::save:
            {
                const auto b = juce::Rectangle<float> (s * 0.8f, s * 0.8f).withCentre ({ cx, cy });
                g.fillRect (b);
                g.setColour (juce::Colour (toolbar));
                g.fillRect (b.reduced (b.getWidth() * 0.22f, 0.0f).removeFromTop (b.getHeight() * 0.35f).translated (0.0f, 1.0f));
                g.fillRect (b.reduced (b.getWidth() * 0.15f).removeFromBottom (b.getHeight() * 0.3f));
                break;
            }

            case Icon::undo:
            case Icon::redo:
            {
                const bool undo = icon == Icon::undo;
                juce::Path arc;
                arc.addCentredArc (cx, cy + s * 0.08f, s * 0.32f, s * 0.32f, 0.0f,
                                   undo ? -juce::MathConstants<float>::halfPi : juce::MathConstants<float>::halfPi,
                                   undo ? juce::MathConstants<float>::halfPi : -juce::MathConstants<float>::halfPi, true);
                g.strokePath (arc, juce::PathStrokeType (s * 0.12f));
                const float ax = undo ? cx - s * 0.32f : cx + s * 0.32f;
                juce::Path head;
                head.addTriangle (ax - s * 0.16f, cy + s * 0.02f, ax + s * 0.16f, cy + s * 0.02f, ax, cy + s * 0.3f);
                g.fillPath (head);
                break;
            }

            case Icon::home:
                g.fillRect (cx - s * 0.3f, cy - s * 0.3f, s * 0.1f, s * 0.6f);
                triangle (cx - s * 0.18f, cy - s * 0.3f, s * 0.45f, s * 0.6f, false);
                break;

            case Icon::end:
                g.fillRect (cx + s * 0.2f, cy - s * 0.3f, s * 0.1f, s * 0.6f);
                triangle (cx - s * 0.27f, cy - s * 0.3f, s * 0.45f, s * 0.6f, true);
                break;

            case Icon::rewind:
                triangle (cx - s * 0.4f, cy - s * 0.26f, s * 0.4f, s * 0.52f, false);
                triangle (cx, cy - s * 0.26f, s * 0.4f, s * 0.52f, false);
                break;

            case Icon::fastForward:
                triangle (cx - s * 0.4f, cy - s * 0.26f, s * 0.4f, s * 0.52f, true);
                triangle (cx, cy - s * 0.26f, s * 0.4f, s * 0.52f, true);
                break;

            case Icon::play:
                triangle (cx - s * 0.22f, cy - s * 0.3f, s * 0.5f, s * 0.6f, true);
                break;

            case Icon::stop:
                g.fillRect (juce::Rectangle<float> (s * 0.5f, s * 0.5f).withCentre ({ cx, cy }));
                break;

            case Icon::record:
                g.setColour (juce::Colour (record));
                g.fillEllipse (juce::Rectangle<float> (s * 0.45f, s * 0.45f).withCentre ({ cx, cy }));
                break;

            case Icon::loop:
            {
                const auto b = juce::Rectangle<float> (s * 0.66f, s * 0.5f).withCentre ({ cx, cy + s * 0.04f });
                juce::Path p;
                p.addRoundedRectangle (b, s * 0.1f);
                g.strokePath (p, juce::PathStrokeType (s * 0.1f));
                g.setColour (juce::Colour (control));
                g.fillRect (cx - s * 0.08f, b.getY() - s * 0.08f, s * 0.2f, s * 0.16f);
                g.setColour (colour);
                juce::Path head;
                head.addTriangle (cx - s * 0.06f, b.getY() - s * 0.14f, cx - s * 0.06f, b.getY() + s * 0.14f, cx + s * 0.14f, b.getY());
                g.fillPath (head);
                break;
            }
        }
    }
}
