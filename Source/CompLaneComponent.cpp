#include "CompLaneComponent.h"
#include "PluginProcessor.h"
#include "TakeLaneComponent.h"
#include "MixcraftStyle.h"

//==============================================================================
CompLaneComponent::CompLaneComponent (VocalCompAudioProcessor& p) : processor (p)
{
}

void CompLaneComponent::setVisibleRange (double startSec, double endSec)
{
    viewStartSec = startSec;
    viewEndSec = juce::jmax (startSec + 0.01, endSec);
    repaint();
}

void CompLaneComponent::setPlayheadSeconds (double seconds)
{
    playheadSec = seconds;
    repaint();
}

void CompLaneComponent::setTempoGrid (const TempoGrid& grid)
{
    tempo = grid;
    repaint();
}

juce::Rectangle<int> CompLaneComponent::getWaveBounds() const
{
    return getLocalBounds().withTrimmedLeft (TakeLaneComponent::gutterWidth).withTrimmedBottom (2);
}

int64_t CompLaneComponent::xToSample (float x) const
{
    const auto bounds = getWaveBounds().toFloat();
    const double t = (double) (x - bounds.getX()) / (double) juce::jmax (1.0f, bounds.getWidth());
    const double sec = viewStartSec + t * (viewEndSec - viewStartSec);
    return (int64_t) std::llround (sec * processor.getCurrentSampleRate());
}

float CompLaneComponent::sampleToX (int64_t sample) const
{
    const auto bounds = getWaveBounds().toFloat();
    const double sec = (double) sample / juce::jmax (1.0, processor.getCurrentSampleRate());
    const double t = (sec - viewStartSec) / juce::jmax (0.01, viewEndSec - viewStartSec);
    return bounds.getX() + (float) t * bounds.getWidth();
}

CompLaneComponent::EdgeHit CompLaneComponent::findEdge (float x) const
{
    constexpr float tolerance = 5.0f;
    const auto& regions = processor.getCompEngine().getRegions();
    EdgeHit best;
    float bestDist = tolerance;

    for (int i = 0; i < (int) regions.size(); ++i)
    {
        const float ds = std::abs (sampleToX (regions[(size_t) i].startSample) - x);
        const float de = std::abs (sampleToX (regions[(size_t) i].endSample) - x);

        // Ties at a shared boundary resolve to the right-hand region's start edge
        if (ds <= bestDist) { best = { i, true };  bestDist = ds; }
        if (de <  bestDist) { best = { i, false }; bestDist = de; }
    }

    return best;
}

//==============================================================================
void CompLaneComponent::paint (juce::Graphics& g)
{
    auto& engine = processor.getCompEngine();
    const double sr = juce::jmax (1.0, processor.getCurrentSampleRate());

    const auto header = getLocalBounds().removeFromLeft (TakeLaneComponent::gutterWidth).withTrimmedBottom (2);
    MixcraftStyle::paintTrackHeader (g, header, juce::Colour (MixcraftStyle::active));

    g.setColour (juce::Colours::white);
    g.setFont (MixcraftStyle::font (13.0f, true));
    g.drawText ("C  Comp", juce::Rectangle<int> (14, 4, header.getWidth() - 20, 18), juce::Justification::centredLeft);

    g.setColour (juce::Colour (MixcraftStyle::textDim));
    g.setFont (MixcraftStyle::font (12.0f));
    g.drawText (juce::String (engine.getNumRegions()) + (engine.getNumRegions() == 1 ? " region" : " regions") + " - right-click to edit",
                juce::Rectangle<int> (14, 28, header.getWidth() - 20, 18), juce::Justification::centredLeft, true);

    g.setColour (juce::Colour (MixcraftStyle::separator));
    g.fillRect (getLocalBounds().removeFromBottom (2));

    const auto wave = getWaveBounds().toFloat();
    juce::Graphics::ScopedSaveState laneClip (g);
    g.reduceClipRegion (wave.toNearestInt());
    MixcraftStyle::paintLaneBackground (g, wave, tempo, viewStartSec, viewEndSec);

    if (processor.hasLoopRange())
    {
        const float x1 = sampleToX (processor.getLoopStart());
        const float x2 = sampleToX (processor.getLoopEnd());
        g.setColour (juce::Colour (MixcraftStyle::active).withAlpha (processor.isLoopEnabled() ? 0.3f : 0.12f));
        g.fillRect (juce::Rectangle<float> (x1, wave.getY(), juce::jmax (1.0f, x2 - x1), wave.getHeight()));
    }

    const double samplesPerPixel = (viewEndSec - viewStartSec) * sr / juce::jmax (1.0f, wave.getWidth());

    for (const auto& r : engine.getRegions())
    {
        const auto* take = engine.getTake (r.takeIndex);
        if (take == nullptr)
            continue;

        const float x1 = sampleToX (r.startSample);
        const float x2 = sampleToX (r.endSample);
        const auto clipArea = juce::Rectangle<float> (x1, wave.getY() + 2.0f, juce::jmax (2.0f, x2 - x1), wave.getHeight() - 4.0f);
        const auto colours = MixcraftStyle::clipColours (take->colour);
        const auto body = MixcraftStyle::paintClip (g, clipArea, colours,
                                                    "Take " + juce::String (r.takeIndex + 1) + "  " + take->name, false);

        juce::Graphics::ScopedSaveState bodyClip (g);
        g.reduceClipRegion (body.toNearestInt());
        const auto fullWidth = juce::Rectangle<float> (wave.getX(), body.getY(), wave.getWidth(), body.getHeight());
        MixcraftStyle::paintPeaks (g, fullWidth, colours, take->audio, 0,
                                   viewStartSec * sr - (double) take->offsetSamples, samplesPerPixel);
    }

    const auto part = engine.getSelectedPart();

    if (part.length() > 0)
    {
        const float x1 = sampleToX (part.startSample);
        const float x2 = sampleToX (part.endSample);
        g.setColour (juce::Colours::white);
        g.drawRect (juce::Rectangle<float> (x1, wave.getY() + 1.0f, juce::jmax (2.0f, x2 - x1), wave.getHeight() - 2.0f), 2.0f);
    }

    MixcraftStyle::paintPlayhead (g, sampleToX ((int64_t) std::llround (playheadSec * sr)), wave.getY(), wave.getBottom());
}

//==============================================================================
void CompLaneComponent::mouseMove (const juce::MouseEvent& e)
{
    const bool overEdge = getWaveBounds().contains (e.getPosition()) && findEdge ((float) e.x).region >= 0;
    setMouseCursor (overEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void CompLaneComponent::mouseDown (const juce::MouseEvent& e)
{
    dragging = {};

    if (! getWaveBounds().contains (e.getPosition()))
        return;

    auto& engine = processor.getCompEngine();
    const int regionUnderMouse = engine.getRegionIndexAt (xToSample ((float) e.x));

    if (e.mods.isPopupMenu())
    {
        if (regionUnderMouse >= 0)
        {
            engine.selectRegion (regionUnderMouse);
            repaint();
            showRegionMenu (regionUnderMouse);
        }
        return;
    }

    const auto edge = findEdge ((float) e.x);

    if (edge.region >= 0)
    {
        dragging = edge;
        engine.beginEdgeDrag();
        return;
    }

    if (regionUnderMouse >= 0)
    {
        engine.selectRegion (regionUnderMouse);
        repaint();
    }

    if (onSeek) onSeek (xToSample ((float) e.x));
}

void CompLaneComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging.region < 0)
        return;

    auto sample = xToSample ((float) e.x);

    if (snapSample != nullptr && ! e.mods.isAltDown())
        sample = snapSample (sample);

    processor.getCompEngine().moveRegionEdge (dragging.region, dragging.startEdge, sample);
}

void CompLaneComponent::mouseUp (const juce::MouseEvent&)
{
    dragging = {};
}

void CompLaneComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (onWheel != nullptr && getWaveBounds().contains (e.getPosition()))
    {
        const auto bounds = getWaveBounds().toFloat();
        const double fraction = juce::jlimit (0.0, 1.0, (double) (e.position.x - bounds.getX())
                                                            / (double) juce::jmax (1.0f, bounds.getWidth()));
        onWheel (viewStartSec + fraction * (viewEndSec - viewStartSec), e, wheel);
        return;
    }

    Component::mouseWheelMove (e, wheel);
}

void CompLaneComponent::showRegionMenu (int regionIndex)
{
    auto& engine = processor.getCompEngine();
    const auto region = engine.getRegion (regionIndex);
    const auto mid = region.startSample + region.length() / 2;

    juce::PopupMenu menu;

    for (int i = 0; i < engine.getNumTakes(); ++i)
        if (auto* t = engine.getTake (i))
            menu.addItem (100 + i, "Use Take " + juce::String (i + 1) + "  " + t->name,
                          true, i == region.takeIndex);

    menu.addSeparator();
    menu.addItem (1, "Loop this region");
    menu.addItem (2, "Delete region");

    juce::Component::SafePointer<CompLaneComponent> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe, regionIndex, mid] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            auto& eng = safe->processor.getCompEngine();

                            if (result >= 100)
                                eng.assignTakeAt (mid, result - 100);
                            else if (result == 1 && safe->onLoopRegion && regionIndex < eng.getNumRegions())
                                safe->onLoopRegion (regionIndex);
                            else if (result == 2)
                                eng.removeRegion (regionIndex);
                        });
}
