#include "AraEditor.h"

namespace
{
    constexpr int edgeGrabPixels = 5;

    double songOffsetOf (const juce::ARAPlaybackRegion& region)
    {
        return region.getStartInPlaybackTime() - region.getStartInAudioModificationTime();
    }

    void paintBeatLines (VocalCompAraEditor& editor, juce::Graphics& g, juce::Rectangle<int> area)
    {
        const auto& view = editor.getView();

        editor.forEachBeat (view.timeFor (0.0f), view.timeFor ((float) area.getWidth()), [&] (double t, bool isBar, int)
        {
            g.setColour (juce::Colours::white.withAlpha (isBar ? 0.10f : 0.04f));
            g.fillRect ((float) area.getX() + view.xFor (t), (float) area.getY(), 1.0f, (float) area.getHeight());
        });
    }

    juce::Rectangle<float> spanRect (const TimeView& view, juce::Rectangle<int> area, vcara::Span span)
    {
        return { (float) area.getX() + view.xFor (span.start), (float) area.getY(),
                 (float) (span.length() * view.pxPerSec), (float) area.getHeight() };
    }

    juce::String takeLabel (int index) { return "Take " + juce::String (index + 1); }
}

//==============================================================================
WaveformCache::WaveformCache (juce::ChangeListener& listenerToNotify) : listener (listenerToNotify) {}

WaveformCache::~WaveformCache()
{
    for (auto& entry : thumbnails)
        entry.first->removeListener (this);
}

juce::AudioThumbnail& WaveformCache::get (juce::ARAAudioSource& source)
{
    if (auto it = thumbnails.find (&source); it != thumbnails.end())
        return *it->second;

    auto thumb = std::make_unique<juce::AudioThumbnail> (256, formatManager, thumbnailCache);
    thumb->setReader (new juce::ARAAudioSourceReader (&source), nextHash++);
    thumb->addChangeListener (&listener);
    source.addListener (this);

    return *thumbnails.emplace (&source, std::move (thumb)).first->second;
}

void WaveformCache::willDestroyAudioSource (juce::ARAAudioSource* source)
{
    source->removeListener (this);
    thumbnails.erase (source);
}

//==============================================================================
void AraRuler::paint (juce::Graphics& g)
{
    const auto& view = editor.getView();
    auto bounds = getLocalBounds();

    g.setColour (juce::Colour (VocLookAndFeel::bgPanel));
    g.fillRect (bounds);

    auto header = bounds.removeFromLeft (VocalCompAraEditor::headerWidth);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (editor.hasTempoGrid() ? "Time / Bars" : "Time", header.reduced (10, 0), juce::Justification::centredLeft);

    const auto area = bounds;
    g.reduceClipRegion (area);

    if (const auto loop = editor.getLoopRange())
    {
        const auto r = spanRect (view, area, *loop);
        g.setColour (juce::Colour (0xffd4b45a).withAlpha (0.22f));
        g.fillRect (r);
        g.setColour (juce::Colour (0xffd4b45a));
        g.fillRect (r.withHeight (3.0f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText ("LOOP", r.reduced (4.0f, 0.0f).withTrimmedTop (3.0f).withHeight (12.0f), juce::Justification::centredRight);
    }

    // Bars from the DAW's tempo map along the bottom.
    float lastLabelX = -1000.0f;

    editor.forEachBeat (view.timeFor (0.0f), view.timeFor ((float) area.getWidth()), [&] (double t, bool isBar, int bar)
    {
        const float x = (float) area.getX() + view.xFor (t);
        g.setColour (juce::Colours::white.withAlpha (isBar ? 0.45f : 0.18f));
        g.fillRect (x, (float) area.getBottom() - (isBar ? 10.0f : 5.0f), 1.0f, isBar ? 10.0f : 5.0f);

        if (isBar && x - lastLabelX > 34.0f)
        {
            g.setColour (juce::Colour (0xffd4b45a));
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (juce::String (bar), juce::Rectangle<float> (x + 3.0f, (float) area.getBottom() - 13.0f, 30.0f, 12.0f),
                        juce::Justification::centredLeft);
            lastLabelX = x;
        }
    });

    // Seconds along the top.
    static const double steps[] = { 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0 };
    double step = steps[std::size (steps) - 1];

    for (auto s : steps)
        if (s * view.pxPerSec >= 70.0) { step = s; break; }

    const double t0 = view.timeFor (0.0f), t1 = view.timeFor ((float) area.getWidth());
    g.setFont (juce::FontOptions (10.5f));

    for (double t = std::ceil (t0 / step) * step; t <= t1; t += step)
    {
        const float x = (float) area.getX() + view.xFor (t);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.fillRect (x, (float) area.getY(), 1.0f, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.drawText (formatSongTime (t), juce::Rectangle<float> (x + 3.0f, (float) area.getY(), 60.0f, 13.0f),
                    juce::Justification::centredLeft);
    }
}

void AraRuler::mouseDown (const juce::MouseEvent& e)
{
    editor.grabKeyboardFocus();

    if (e.x >= VocalCompAraEditor::headerWidth)
        editor.setPosition (editor.getView().timeFor ((float) (e.x - VocalCompAraEditor::headerWidth)));
}

void AraRuler::mouseMove (const juce::MouseEvent& e)
{
    editor.setHoverHint (e.x >= VocalCompAraEditor::headerWidth ? "Click or drag here to move the white line (where the song plays from)."
                                                                : juce::String());
}

void AraRuler::mouseExit (const juce::MouseEvent&)
{
    editor.setHoverHint ({});
}

void AraRuler::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! editor.handleWheel (e.getEventRelativeTo (&editor), wheel))
        juce::Component::mouseWheelMove (e, wheel);
}

//==============================================================================
double AraCompStrip::timeAt (int x) const
{
    return editor.getView().timeFor ((float) (x - VocalCompAraEditor::headerWidth));
}

bool AraCompStrip::findEdge (int x, double& edge) const
{
    auto* c = editor.getController();

    if (c == nullptr || x < VocalCompAraEditor::headerWidth)
        return false;

    return vcara::edgeNear (c->getCompSegments(), timeAt (x), edgeGrabPixels / editor.getView().pxPerSec, edge);
}

void AraCompStrip::updateCurrentBit()
{
    auto* c = editor.getController();
    const int bit = c != nullptr ? vcara::segmentAt (c->getCompSegments(), editor.getPlayheadTime()) : -1;

    if (bit != currentBit)
    {
        currentBit = bit;
        repaint();
    }
}

void AraCompStrip::paint (juce::Graphics& g)
{
    auto* c = editor.getController();
    auto bounds = getLocalBounds();

    g.setColour (juce::Colour (VocLookAndFeel::bgPanel));
    g.fillRect (bounds);

    const auto segments = c != nullptr ? c->getCompSegments() : std::vector<vcara::Segment>();
    const auto takes = c != nullptr ? c->getTakes() : std::vector<juce::ARARegionSequence*>();

    auto header = bounds.removeFromLeft (VocalCompAraEditor::headerWidth).reduced (6, 4);
    g.setColour (juce::Colour (VocLookAndFeel::bgSurface));
    g.fillRoundedRectangle (header.toFloat(), 6.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("Your comp", header.reduced (10, 4).removeFromTop (18), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("What you hear", header.reduced (10, 4).removeFromBottom (16), juce::Justification::centredLeft);

    auto area = bounds.reduced (0, 4);
    g.setColour (juce::Colour (VocLookAndFeel::bgDeep));
    g.fillRect (area);
    paintBeatLines (editor, g, area);

    g.saveState();
    g.reduceClipRegion (area);

    const auto& view = editor.getView();
    const int playing = vcara::segmentAt (segments, editor.getPlayheadTime());

    for (int i = 0; i < (int) segments.size(); ++i)
    {
        const auto& seg = segments[(size_t) i];

        if (! juce::isPositiveAndBelow (seg.take, (int) takes.size()))
            continue;

        const auto colour = c->getTakeColour (*takes[(size_t) seg.take], seg.take);
        auto r = spanRect (view, area, seg.span).reduced (0.0f, 3.0f).getIntersection (area.toFloat().expanded (4.0f, 0.0f));

        if (r.getWidth() <= 0.0f)
            continue;

        g.setColour (colour.withAlpha (0.85f));
        g.fillRoundedRectangle (r.reduced (0.5f, 0.0f), 4.0f);

        if (i == playing)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 2.0f);
        }

        if (r.getWidth() > 22.0f)
        {
            g.setColour (juce::Colour (0xff111111));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (r.getWidth() > 70.0f ? takeLabel (seg.take) : juce::String (seg.take + 1),
                        r.reduced (6.0f, 0.0f), juce::Justification::centredLeft);
        }
    }

    if (draggingEdge && c != nullptr)
    {
        const auto move = vcara::planEdgeMove (segments, edgeFrom, edgeTo);
        const double shown = juce::exactlyEqual (move.span.start, edgeFrom) ? move.span.end : move.span.start;
        const auto colour = juce::isPositiveAndBelow (move.take, (int) takes.size())
                                ? c->getTakeColour (*takes[(size_t) move.take], move.take)
                                : juce::Colour (VocLookAndFeel::bgDeep);

        g.setColour (colour.withAlpha (0.6f));
        g.fillRect (spanRect (view, area, move.span).reduced (0.0f, 3.0f));
        g.setColour (juce::Colour (0xffffd54f));
        g.fillRect ((float) area.getX() + view.xFor (shown) - 1.0f, (float) area.getY(), 2.0f, (float) area.getHeight());
    }

    g.restoreState();
}

void AraCompStrip::mouseDown (const juce::MouseEvent& e)
{
    editor.grabKeyboardFocus();
    auto* c = editor.getController();

    if (c == nullptr || e.x < VocalCompAraEditor::headerWidth)
        return;

    if (e.mods.isPopupMenu())
    {
        showMenu (timeAt (e.x));
        return;
    }

    double edge = 0.0;

    if (findEdge (e.x, edge))
    {
        draggingEdge = true;
        edgeFrom = edgeTo = edge;
        return;
    }

    editor.setPosition (timeAt (e.x));
}

void AraCompStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingEdge)
    {
        if (! e.mods.isPopupMenu() && e.x >= VocalCompAraEditor::headerWidth)
            editor.setPosition (timeAt (e.x));

        return;
    }

    edgeTo = editor.snapTime (timeAt (e.x), e.mods);

    if (auto* c = editor.getController())
    {
        const auto move = vcara::planEdgeMove (c->getCompSegments(), edgeFrom, edgeTo);
        const double shown = juce::exactlyEqual (move.span.start, edgeFrom) ? move.span.end : move.span.start;
        editor.setHoverHint ("Let go to move the join to " + formatSongTime (shown) + ".  Hold Alt to move it freely.");
    }

    repaint();
}

void AraCompStrip::mouseUp (const juce::MouseEvent& e)
{
    if (! draggingEdge)
        return;

    draggingEdge = false;

    if (auto* c = editor.getController())
        if (std::abs (edgeTo - edgeFrom) > 1.0e-4)
            c->moveEdge (edgeFrom, edgeTo);

    repaint();
    mouseMove (e);
}

void AraCompStrip::mouseMove (const juce::MouseEvent& e)
{
    auto* c = editor.getController();

    if (c == nullptr || e.x < VocalCompAraEditor::headerWidth)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        editor.setHoverHint ("This strip shows your finished comp: which take plays where.");
        return;
    }

    double edge = 0.0;

    if (findEdge (e.x, edge))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        editor.setHoverHint ("Drag this join left or right to change where one take hands over to the next.");
        return;
    }

    setMouseCursor (juce::MouseCursor::NormalCursor);
    const auto segments = c->getCompSegments();
    const auto index = vcara::segmentAt (segments, timeAt (e.x));

    if (index < 0)
        editor.setHoverHint ("Nothing plays here.  Right-click to pick a take for this gap.");
    else
        editor.setHoverHint (takeLabel (segments[(size_t) index].take) + " plays " + formatSongSpan (segments[(size_t) index].span)
                             + ".  Double-click to hear it.  Right-click to change it.");
}

void AraCompStrip::mouseExit (const juce::MouseEvent&)
{
    if (! draggingEdge)
        editor.setHoverHint ({});
}

void AraCompStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* c = editor.getController();
    double edge = 0.0;

    if (c == nullptr || e.x < VocalCompAraEditor::headerWidth || e.mods.isPopupMenu() || findEdge (e.x, edge))
        return;

    const auto t = timeAt (e.x);
    const auto segments = c->getCompSegments();
    const auto index = vcara::segmentAt (segments, t);
    editor.playFrom (index >= 0 ? segments[(size_t) index].span.start : t);
}

void AraCompStrip::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! editor.handleWheel (e.getEventRelativeTo (&editor), wheel))
        juce::Component::mouseWheelMove (e, wheel);
}

void AraCompStrip::showMenu (double t)
{
    auto* c = editor.getController();

    if (c == nullptr)
        return;

    const auto takes = c->getTakes();
    const auto segments = c->getCompSegments();
    const auto index = vcara::segmentAt (segments, t);
    const int playingTake = index >= 0 ? segments[(size_t) index].take : -1;

    juce::PopupMenu menu;
    menu.addSectionHeader (index >= 0 ? "This bit: " + formatSongSpan (segments[(size_t) index].span)
                                      : "Gap at " + formatSongTime (t));

    for (int i = 0; i < (int) takes.size(); ++i)
    {
        const bool hasAudio = c->takeHasAudioAt (*takes[(size_t) i], t);
        menu.addItem (i + 1, "Use " + takeLabel (i) + "  (" + c->getTakeName (*takes[(size_t) i], i) + ")"
                                 + (hasAudio ? juce::String() : juce::String ("  - no singing here")),
                      hasAudio, i == playingTake);
    }

    menu.addSeparator();
    menu.addItem (1001, "Play this bit  (double-click)");
    menu.addItem (1002, "Loop this bit  (L)", c->hasHostTransport());
    menu.addItem (1003, "Silence this bit  (Delete)", index >= 0);

    juce::Component::SafePointer<AraCompStrip> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, t] (int result)
    {
        if (safe == nullptr || result == 0)
            return;

        auto& editor = safe->editor;
        auto* controller = editor.getController();

        if (controller == nullptr)
            return;

        const auto segs = controller->getCompSegments();
        const auto bit = vcara::segmentAt (segs, t);
        const double bitStart = bit >= 0 ? segs[(size_t) bit].span.start : t;

        if (result == 1001)      editor.playFrom (bitStart);
        else if (result == 1002) { if (editor.getLoopRange().has_value()) editor.toggleLoopAt (t); editor.toggleLoopAt (t); }
        else if (result == 1003) controller->silenceBitAt (t);
        else                     controller->assignTakeAt (result - 1, t);
    });
}

//==============================================================================
AraTakeLane::AraTakeLane (VocalCompAraEditor& e, juce::ARARegionSequence& s, int takeIndex)
    : editor (e), sequence (s), index (takeIndex)
{
    soloButton.setTooltip ("Solo: listen to only this take (Shift+" + juce::String (index + 1) + "). Click again to hear the comp.");
    soloButton.setWantsKeyboardFocus (false);
    soloButton.setMouseClickGrabsKeyboardFocus (false);
    soloButton.onClick = [this]
    {
        if (auto* c = editor.getController())
            c->setAudition (c->getAudition() == &sequence ? nullptr : &sequence);
    };

    addAndMakeVisible (soloButton);
}

juce::Rectangle<int> AraTakeLane::getWaveArea() const
{
    return getLocalBounds().withTrimmedLeft (VocalCompAraEditor::headerWidth).reduced (0, 4);
}

void AraTakeLane::resized()
{
    soloButton.setBounds (18, getHeight() - 32, 28, 22);
}

double AraTakeLane::timeAt (int x) const
{
    return editor.getView().timeFor ((float) (x - VocalCompAraEditor::headerWidth));
}

std::optional<vcara::Span> AraTakeLane::bitAt (double t) const
{
    auto* c = editor.getController();

    if (c == nullptr)
        return std::nullopt;

    if (auto* region = c->getClipAt (sequence, t))
        return vcara::bitAround (c->getCompSegments(), t, { region->getStartInPlaybackTime(), region->getEndInPlaybackTime() });

    return std::nullopt;
}

void AraTakeLane::paint (juce::Graphics& g)
{
    auto* c = editor.getController();

    if (c == nullptr)
        return;

    const auto colour = c->getTakeColour (sequence, index);
    const bool soloed = c->getAudition() == &sequence;
    const auto& view = editor.getView();

    g.setColour (juce::Colour (VocLookAndFeel::bgPanel));
    g.fillAll();

    // Header
    const auto segments = c->getCompSegments();
    const auto bitsUsed = std::count_if (segments.begin(), segments.end(), [this] (const auto& s) { return s.take == index; });

    auto header = getLocalBounds().removeFromLeft (VocalCompAraEditor::headerWidth).reduced (6, 4);
    g.setColour (juce::Colour (VocLookAndFeel::bgSurface));
    g.fillRoundedRectangle (header.toFloat(), 6.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (header.removeFromLeft (5).toFloat(), 2.5f);

    auto text = header.reduced (8, 6);
    auto titleRow = text.removeFromTop (18);

    if (index < 9)
    {
        // Key cap: pressing this number uses the take at the playhead.
        const auto cap = titleRow.removeFromRight (18).toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (index + 1), cap, juce::Justification::centred);
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (takeLabel (index), titleRow, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (c->getTakeName (sequence, index), text.removeFromTop (16), juce::Justification::centredLeft, true);

    g.setColour (bitsUsed > 0 ? colour.withAlpha (0.9f) : juce::Colours::white.withAlpha (0.35f));
    g.drawText (bitsUsed > 0 ? "in comp: " + juce::String ((int) bitsUsed) + (bitsUsed == 1 ? " bit" : " bits")
                             : juce::String ("not used yet"),
                juce::Rectangle<int> (52, getHeight() - 32, VocalCompAraEditor::headerWidth - 60, 22),
                juce::Justification::centredLeft);

    // Clips
    const auto wave = getWaveArea();
    g.setColour (juce::Colour (VocLookAndFeel::bgDeep));
    g.fillRect (wave);
    paintBeatLines (editor, g, wave);

    g.saveState();
    g.reduceClipRegion (wave);

    for (auto* region : sequence.getPlaybackRegions())
    {
        const auto clip = spanRect (view, wave, { region->getStartInPlaybackTime(), region->getEndInPlaybackTime() });
        const auto visible = clip.getIntersection (wave.toFloat());

        if (visible.isEmpty())
            continue;

        g.setColour (colour.withAlpha (0.07f));
        g.fillRect (visible);
        g.setColour (colour.withAlpha (0.35f));
        g.drawRect (clip.getIntersection (wave.toFloat().expanded (2.0f, 0.0f)), 1.0f);

        auto* source = region->getAudioModification()->getAudioSource();

        if (! source->isSampleAccessEnabled())
        {
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText ("Loading audio...", visible.reduced (6.0f, 0.0f), juce::Justification::centredLeft);
            continue;
        }

        auto& thumb = editor.getWaveforms().get (*source);
        const auto offset = songOffsetOf (*region);

        auto drawWave = [&] (juce::Rectangle<float> part, juce::Colour waveColour)
        {
            const auto r = part.getSmallestIntegerContainer().getIntersection (wave);

            if (r.isEmpty())
                return;

            g.setColour (waveColour);
            thumb.drawChannel (g, r.reduced (0, 6),
                               view.timeFor ((float) (r.getX() - wave.getX())) - offset,
                               view.timeFor ((float) (r.getRight() - wave.getX())) - offset,
                               0, 1.0f);
        };

        drawWave (visible, juce::Colours::white.withAlpha (soloed ? 0.75f : 0.22f));

        if (soloed)
            continue;

        for (const auto& span : c->getActiveSongSpans (*region))
        {
            const auto used = spanRect (view, wave, span).getIntersection (visible);

            if (used.isEmpty())
                continue;

            g.setColour (colour.withAlpha (0.16f));
            g.fillRect (used);
            g.setColour (colour);
            g.fillRect (used.withHeight (3.0f));
            drawWave (used, colour);
        }
    }

    if (dragging && moved)
    {
        const auto a = editor.snapTime (juce::jmin (dragStart, dragEnd), dragMods);
        const auto b = editor.snapTime (juce::jmax (dragStart, dragEnd), dragMods);
        const auto sel = spanRect (view, wave, { a, b });
        g.setColour (colour.withAlpha (0.25f));
        g.fillRect (sel);
        g.setColour (colour);
        g.drawRect (sel, 1.5f);
    }
    else if (hoverBit.has_value())
    {
        // Preview of what a click would pick.
        const auto ghost = spanRect (view, wave, *hoverBit).reduced (0.0f, 1.0f);
        g.setColour (colour.withAlpha (0.10f));
        g.fillRect (ghost);
        g.setColour (colour.withAlpha (0.8f));
        g.drawRect (ghost, 1.0f);
    }

    g.restoreState();

    if (soloed)
    {
        g.setColour (juce::Colour (0xffffd54f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 6.0f, 2.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("SOLO - only this take plays (Esc to stop)", wave.reduced (8, 4), juce::Justification::topRight);
    }

    soloButton.setColour (juce::TextButton::buttonColourId, soloed ? juce::Colour (0xffd4b45a) : juce::Colour (VocLookAndFeel::bgButton));
}

void AraTakeLane::updateHover (const juce::MouseEvent& e)
{
    auto* c = editor.getController();
    std::optional<vcara::Span> bit;

    if (c != nullptr && ! dragging && getWaveArea().contains (e.getPosition()))
    {
        const auto t = timeAt (e.x);
        bit = bitAt (t);

        if (! bit.has_value())
            editor.setHoverHint (takeLabel (index) + " has no singing here.");
        else if (c->getTakeIndexAt (t) == index)
            editor.setHoverHint (takeLabel (index) + " already plays here.  Drag to pick a different part.  Double-click to hear it.");
        else
            editor.setHoverHint ("Click: use " + takeLabel (index) + " for " + formatSongSpan (*bit)
                                 + ".   Drag: pick any part.   Double-click: hear it.");
    }
    else if (! dragging)
    {
        editor.setHoverHint (e.x < VocalCompAraEditor::headerWidth
                                 ? takeLabel (index) + ": one of your singing tracks.  Press " + juce::String (index + 1)
                                       + " to use it where the white line is."
                                 : juce::String());
    }

    setMouseCursor (bit.has_value() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);

    if (bit != hoverBit)
    {
        hoverBit = bit;
        repaint();
    }
}

void AraTakeLane::mouseMove (const juce::MouseEvent& e)
{
    updateHover (e);
}

void AraTakeLane::mouseExit (const juce::MouseEvent&)
{
    if (dragging)
        return;

    editor.setHoverHint ({});

    if (hoverBit.has_value())
    {
        hoverBit.reset();
        repaint();
    }
}

void AraTakeLane::mouseDown (const juce::MouseEvent& e)
{
    editor.grabKeyboardFocus();

    if (! getWaveArea().contains (e.getPosition()))
        return;

    if (e.mods.isPopupMenu())
    {
        showMenu (timeAt (e.x));
        return;
    }

    dragging = true;
    moved = false;
    dragMods = e.mods;
    dragStart = dragEnd = timeAt (e.x);
}

void AraTakeLane::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    moved = moved || std::abs (e.getDistanceFromDragStartX()) > 4;
    dragEnd = timeAt (e.x);
    dragMods = e.mods;

    if (moved)
    {
        const auto a = editor.snapTime (juce::jmin (dragStart, dragEnd), dragMods);
        const auto b = editor.snapTime (juce::jmax (dragStart, dragEnd), dragMods);
        editor.setHoverHint ("Let go to use " + takeLabel (index) + " for " + formatSongSpan ({ a, b })
                             + ".   Hold Alt for no snapping.");
    }

    repaint();
}

void AraTakeLane::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    dragging = false;

    if (auto* c = editor.getController())
    {
        if (moved)
        {
            if (! c->assignRange (sequence, { editor.snapTime (juce::jmin (dragStart, dragEnd), e.mods),
                                              editor.snapTime (juce::jmax (dragStart, dragEnd), e.mods) }))
                editor.showToast (takeLabel (index) + " already plays there (or has no singing there).");
        }
        else if (! c->takeHasAudioAt (sequence, dragStart))
        {
            editor.showToast (takeLabel (index) + " has no singing here.");
        }
        else
        {
            c->assignBitAt (sequence, dragStart);
        }
    }

    repaint();
    updateHover (e);
}

void AraTakeLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! getWaveArea().contains (e.getPosition()) || e.mods.isPopupMenu())
        return;

    const auto t = timeAt (e.x);
    const auto bit = bitAt (t);
    editor.playFrom (bit.has_value() ? bit->start : t);
}

void AraTakeLane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! editor.handleWheel (e.getEventRelativeTo (&editor), wheel))
        juce::Component::mouseWheelMove (e, wheel);
}

void AraTakeLane::showMenu (double t)
{
    auto* c = editor.getController();

    if (c == nullptr)
        return;

    const bool soloed = c->getAudition() == &sequence;
    const bool hasAudio = c->takeHasAudioAt (sequence, t);

    juce::PopupMenu menu;
    menu.addSectionHeader (takeLabel (index) + "  (" + c->getTakeName (sequence, index) + ")");
    menu.addItem (1, "Use this take for this bit  (click)", hasAudio);
    menu.addItem (2, "Use this take everywhere it has singing");
    menu.addSeparator();
    menu.addItem (4, "Play from here  (double-click)");
    menu.addItem (5, "Loop this bit  (L)", c->hasHostTransport());
    menu.addItem (3, soloed ? "Stop solo (hear the comp)" : "Solo: listen to only this take", true, soloed);

    juce::Component::SafePointer<AraTakeLane> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, t, soloed] (int result)
    {
        if (safe == nullptr)
            return;

        auto& editor = safe->editor;
        auto* controller = editor.getController();

        if (controller == nullptr)
            return;

        if (result == 1)
        {
            controller->assignBitAt (safe->sequence, t);
        }
        else if (result == 2)
        {
            controller->assignRange (safe->sequence, { 0.0, controller->getSongEnd() });
        }
        else if (result == 3)
        {
            controller->setAudition (soloed ? nullptr : &safe->sequence);
        }
        else if (result == 4)
        {
            const auto bit = safe->bitAt (t);
            editor.playFrom (bit.has_value() ? bit->start : t);
        }
        else if (result == 5)
        {
            if (editor.getLoopRange().has_value())
                editor.toggleLoopAt (t);

            editor.toggleLoopAt (t);
        }
    });
}

//==============================================================================
void AraPlayheadOverlay::update()
{
    const float x = editor.getView().xFor (editor.getPlayheadTime());

    if (std::abs (x - lastX) < 0.5f)
        return;

    repaint (juce::Rectangle<float> (lastX - 2.0f, 0.0f, 5.0f, (float) getHeight()).getSmallestIntegerContainer());
    lastX = x;
    repaint (juce::Rectangle<float> (lastX - 2.0f, 0.0f, 5.0f, (float) getHeight()).getSmallestIntegerContainer());
}

void AraPlayheadOverlay::paint (juce::Graphics& g)
{
    const float x = editor.getView().xFor (editor.getPlayheadTime());
    lastX = x;

    if (x < 0.0f || x > (float) getWidth())
        return;

    g.setColour (juce::Colours::white.withAlpha (editor.isHostPlaying() ? 0.9f : 0.55f));
    g.fillRect (x - 0.5f, 0.0f, 1.5f, (float) getHeight());
}
