#include "TakeLaneComponent.h"
#include "PluginProcessor.h"
#include "VocLookAndFeel.h"
#include "MixcraftStyle.h"

//==============================================================================
TakeLaneComponent::TakeLaneComponent (VocalCompAudioProcessor& p, int index)
    : processor (p), takeIndex (index)
{
    auto& engine = processor.getCompEngine();
    thumbnail = std::make_unique<juce::AudioThumbnail> (256,
                                                        engine.getFormatManager(),
                                                        engine.getThumbnailCache());
    thumbnail->addChangeListener (this);

    addAndMakeVisible (nameLabel);
    nameLabel.setJustificationType (juce::Justification::centredLeft);
    nameLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    nameLabel.setFont (MixcraftStyle::font (13.0f, true));
    nameLabel.setBorderSize ({});
    nameLabel.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (offsetLabel);
    offsetLabel.setJustificationType (juce::Justification::centredRight);
    offsetLabel.setColour (juce::Label::textColourId, juce::Colour (MixcraftStyle::textDim));
    offsetLabel.setFont (MixcraftStyle::font (11.0f));
    offsetLabel.setBorderSize ({});
    offsetLabel.setInterceptsMouseClicks (false, false);

    // Mixcraft's track buttons sit flat on one grey strip
    auto styleChip = [] (juce::TextButton& b, juce::Colour bg)
    {
        b.setColour (juce::TextButton::buttonColourId, bg);
        b.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    };

    styleChip (muteButton, juce::Colour (MixcraftStyle::control));
    styleChip (soloButton, juce::Colour (MixcraftStyle::control));

    addAndMakeVisible (muteButton);
    muteButton.setWantsKeyboardFocus (false);
    muteButton.setMouseClickGrabsKeyboardFocus (false);
    muteButton.setTooltip ("Mute take");
    muteButton.onClick = [this]
    {
        if (auto* take = processor.getCompEngine().getTake (takeIndex))
        {
            processor.getCompEngine().setTakeMuted (takeIndex, ! take->muted);
            if (onMuteToggled) onMuteToggled();
        }
    };

    addAndMakeVisible (colourButton);
    colourButton.setButtonText ({});
    colourButton.setWantsKeyboardFocus (false);
    colourButton.setMouseClickGrabsKeyboardFocus (false);
    colourButton.setTooltip ("Cycle lane colour");
    colourButton.onClick = [this]
    {
        if (onColourClicked) onColourClicked();
    };

    addAndMakeVisible (deleteButton);
    deleteButton.setWantsKeyboardFocus (false);
    deleteButton.setMouseClickGrabsKeyboardFocus (false);
    deleteButton.setTooltip ("Remove take");
    deleteButton.onClick = [this]
    {
        if (onDeleteClicked) onDeleteClicked();
    };

    addAndMakeVisible (soloButton);
    soloButton.setWantsKeyboardFocus (false);
    soloButton.setMouseClickGrabsKeyboardFocus (false);
    soloButton.setTooltip ("Audition this take on its own during preview");
    soloButton.onClick = [this]
    {
        processor.setAuditionTake (processor.getAuditionTake() == takeIndex ? -1 : takeIndex);
        if (onAuditionToggled) onAuditionToggled();
    };

    addAndMakeVisible (nudgeLeftButton);
    styleChip (nudgeLeftButton, juce::Colour (MixcraftStyle::control));
    nudgeLeftButton.setWantsKeyboardFocus (false);
    nudgeLeftButton.setMouseClickGrabsKeyboardFocus (false);
    nudgeLeftButton.setTooltip ("Nudge take earlier by 10 ms (Shift: 1 ms)");
    nudgeLeftButton.onClick = [this]
    {
        const double ms = juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? -1.0 : -10.0;
        processor.getCompEngine().nudgeTakeOffsetMs (takeIndex, ms);
        refreshOffsetLabel();
    };

    addAndMakeVisible (nudgeRightButton);
    styleChip (nudgeRightButton, juce::Colour (MixcraftStyle::control));
    nudgeRightButton.setWantsKeyboardFocus (false);
    nudgeRightButton.setMouseClickGrabsKeyboardFocus (false);
    nudgeRightButton.setTooltip ("Nudge take later by 10 ms (Shift: 1 ms)");
    nudgeRightButton.onClick = [this]
    {
        const double ms = juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? 1.0 : 10.0;
        processor.getCompEngine().nudgeTakeOffsetMs (takeIndex, ms);
        refreshOffsetLabel();
    };

    addAndMakeVisible (resetOffsetButton);
    styleChip (resetOffsetButton, juce::Colour (MixcraftStyle::control));
    resetOffsetButton.setWantsKeyboardFocus (false);
    resetOffsetButton.setMouseClickGrabsKeyboardFocus (false);
    resetOffsetButton.setTooltip ("Reset this take's offset to 0");
    resetOffsetButton.onClick = [this]
    {
        processor.getCompEngine().resetTakeOffset (takeIndex);
        refreshOffsetLabel();
    };

    rebuildThumbnail();
    refreshOffsetLabel();
}

TakeLaneComponent::~TakeLaneComponent()
{
    if (thumbnail != nullptr)
        thumbnail->removeChangeListener (this);
}

void TakeLaneComponent::setVisibleRange (double startSec, double endSec)
{
    viewStartSec = startSec;
    viewEndSec = juce::jmax (startSec + 0.01, endSec);
    repaint();
}

void TakeLaneComponent::setPlayheadSeconds (double seconds)
{
    playheadSec = seconds;
    repaint();
}

void TakeLaneComponent::setTempoGrid (const TempoGrid& grid)
{
    tempo = grid;
    repaint();
}

void TakeLaneComponent::refresh()
{
    if (auto* take = processor.getCompEngine().getTake (takeIndex))
    {
        nameLabel.setText (juce::String (takeIndex + 1) + "  " + take->name, juce::dontSendNotification);
        colourButton.setColour (juce::TextButton::buttonColourId, take->colour);
        muteButton.setColour (juce::TextButton::buttonColourId,
                              juce::Colour (take->muted ? MixcraftStyle::muteOn : MixcraftStyle::control));
    }

    const bool auditioning = processor.getAuditionTake() == takeIndex;
    soloButton.setColour (juce::TextButton::buttonColourId,
                          juce::Colour (auditioning ? MixcraftStyle::active : MixcraftStyle::control));

    refreshOffsetLabel();
}

int64_t TakeLaneComponent::getTakeOffsetSamples() const
{
    if (auto* take = processor.getCompEngine().getTake (takeIndex))
        return take->offsetSamples;

    return 0;
}

void TakeLaneComponent::refreshOffsetLabel()
{
    const double sr = juce::jmax (1.0, processor.getCurrentSampleRate());
    const double ms = 1000.0 * (double) getTakeOffsetSamples() / sr;
    offsetLabel.setText (juce::String (ms >= 0.0 ? "+" : "") + juce::String (ms, 1) + " ms", juce::dontSendNotification);
    repaint();
}

void TakeLaneComponent::rebuildThumbnail()
{
    if (auto* take = processor.getCompEngine().getTake (takeIndex))
    {
        if (take->arrangement.isValid())
        {
            thumbnail->reset (1, processor.getCompEngine().getSampleRate(), take->audio.getNumSamples());
            thumbnail->addBlock (0, take->audio, 0, take->audio.getNumSamples());
        }
        else if (take->file.existsAsFile())
            thumbnail->setSource (new juce::FileInputSource (take->file));
        else if (take->audio.getNumSamples() > 0)
            thumbnail->clear();
    }

    refresh();
}

void TakeLaneComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    repaint();
}

juce::Rectangle<int> TakeLaneComponent::getWaveBounds() const
{
    return getLocalBounds().withTrimmedLeft (gutterWidth).withTrimmedBottom (2);
}

int64_t TakeLaneComponent::xToSample (float x) const
{
    const auto bounds = getWaveBounds().toFloat();
    const double t = juce::jlimit (0.0, 1.0, (double) (x - bounds.getX()) / (double) bounds.getWidth());
    const double sec = viewStartSec + t * (viewEndSec - viewStartSec);
    return (int64_t) std::llround (sec * processor.getCurrentSampleRate());
}

float TakeLaneComponent::sampleToX (int64_t sample) const
{
    const auto bounds = getWaveBounds().toFloat();
    const double sec = (double) sample / juce::jmax (1.0, processor.getCurrentSampleRate());
    const double t = (sec - viewStartSec) / juce::jmax (0.01, viewEndSec - viewStartSec);
    return bounds.getX() + (float) t * bounds.getWidth();
}

void TakeLaneComponent::paint (juce::Graphics& g)
{
    auto* take = processor.getCompEngine().getTake (takeIndex);
    const auto header = getLocalBounds().removeFromLeft (gutterWidth).withTrimmedBottom (2);

    MixcraftStyle::paintTrackHeader (g, header, take != nullptr ? take->colour : juce::Colour (MixcraftStyle::control));
    MixcraftStyle::paintControlStrip (g, getControlStripBounds());

    g.setColour (juce::Colour (MixcraftStyle::separator));
    g.fillRect (getLocalBounds().removeFromBottom (2));

    if (take == nullptr)
        return;

    auto& engine = processor.getCompEngine();
    const auto wave = getWaveBounds().toFloat();
    const double sr = juce::jmax (1.0, processor.getCurrentSampleRate());
    const double offsetSec = (double) take->offsetSamples / sr;

    juce::Graphics::ScopedSaveState laneClip (g);
    g.reduceClipRegion (wave.toNearestInt());
    MixcraftStyle::paintLaneBackground (g, wave, tempo, viewStartSec, viewEndSec);

    const double takeLengthSec = (double) take->audio.getNumSamples() / sr;
    const float x1 = sampleToX (take->offsetSamples);
    const float x2 = sampleToX (take->offsetSamples + take->audio.getNumSamples());
    const auto clipArea = juce::Rectangle<float> (x1, wave.getY() + 2.0f, juce::jmax (2.0f, x2 - x1), wave.getHeight() - 4.0f);
    const auto colours = MixcraftStyle::clipColours (take->colour);

    auto drawClip = [&] (juce::Rectangle<float> bounds)
    {
        if (! bounds.intersects (wave)) return;
        const auto body = MixcraftStyle::paintClip (g, bounds, colours, take->name);

        juce::Graphics::ScopedSaveState bodyClip (g);
        g.reduceClipRegion (body.toNearestInt());

        g.setColour (colours.centre);
        g.fillRect (body.getX(), body.getCentreY() - 0.5f, body.getWidth(), 1.0f);

        const auto fullWidth = juce::Rectangle<float> (wave.getX(), body.getY(), wave.getWidth(), body.getHeight());

        if (thumbnail != nullptr && thumbnail->getTotalLength() > 0.0)
        {
            g.setColour (colours.wave);
            thumbnail->drawChannels (g, fullWidth.toNearestInt(), viewStartSec - offsetSec, viewEndSec - offsetSec, 1.0f);
        }
        else
        {
            const double samplesPerPixel = (viewEndSec - viewStartSec) * sr / juce::jmax (1.0f, wave.getWidth());
            MixcraftStyle::paintPeaks (g, fullWidth, colours, take->audio, 0,
                                       (viewStartSec - offsetSec) * sr, samplesPerPixel);
        }
    };

    if (take->arrangement.isValid())
    {
        for (const auto& clip : take->arrangement)
        {
            const double start = clip["startMs"], duration = clip["lengthMs"];
            const float left = sampleToX (take->offsetSamples + std::llround (start * sr / 1000.0));
            const float right = sampleToX (take->offsetSamples + std::llround ((start + duration) * sr / 1000.0));
            drawClip (clipArea.withX (left).withWidth (juce::jmax (2.0f, right - left)));
        }
    }
    else if (takeLengthSec > 0.0)
        drawClip (clipArea);

    // Once comping starts, the parts of this take that are not in the comp are greyed out
    {
        juce::Graphics::ScopedSaveState dimClip (g);

        for (const auto& r : engine.getRegions())
        {
            if (r.takeIndex != takeIndex)
                continue;

            const float r1 = sampleToX (r.startSample), r2 = sampleToX (r.endSample);
            g.excludeClipRegion (juce::Rectangle<float> (r1, wave.getY(), juce::jmax (1.0f, r2 - r1), wave.getHeight()).toNearestInt());
        }

        if (take->muted)
        {
            g.setColour (juce::Colour (MixcraftStyle::lane).withAlpha (0.7f));
            g.fillRect (clipArea);
        }
        else if (engine.getNumRegions() > 0)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRect (clipArea);
        }
    }

    if (swiping)
    {
        const float s1 = sampleToX (juce::jmin (swipeStart, swipeEnd));
        const float s2 = sampleToX (juce::jmax (swipeStart, swipeEnd));
        const auto sel = juce::Rectangle<float> (s1, wave.getY(), juce::jmax (1.0f, s2 - s1), wave.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.fillRect (sel);
        g.setColour (juce::Colours::white);
        g.drawRect (sel, 1.0f);
    }

    const float px = sampleToX ((int64_t) std::llround (playheadSec * sr));
    MixcraftStyle::paintPlayhead (g, px, wave.getY(), wave.getBottom());
}

juce::Rectangle<int> TakeLaneComponent::getControlStripBounds() const
{
    return { 12, 26, gutterWidth - 18, 24 };
}

void TakeLaneComponent::resized()
{
    auto top = juce::Rectangle<int> (14, 4, gutterWidth - 20, 18);
    offsetLabel.setBounds (top.removeFromRight (60));
    nameLabel.setBounds (top);

    auto strip = getControlStripBounds();
    auto place = [&strip] (juce::Component& c, int w)
    {
        c.setBounds (strip.removeFromLeft (w));
    };

    place (muteButton, 40);
    place (soloButton, 36);
    place (nudgeLeftButton, 30);
    place (resetOffsetButton, 20);
    place (nudgeRightButton, 30);
    place (colourButton, 18);
    strip.removeFromLeft (2);
    deleteButton.setBounds (strip.withSizeKeepingCentre (juce::jmin (strip.getWidth(), 22), strip.getHeight()));
}

void TakeLaneComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! getWaveBounds().contains (e.getPosition()))
        return;

    if (e.mods.isPopupMenu()) return;
    swiping = true;
    swipeStart = swipeEnd = xToSample ((float) e.x);
    repaint();
}

void TakeLaneComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! swiping)
        return;

    swipeEnd = xToSample ((float) e.x);
    repaint();
}

void TakeLaneComponent::mouseUp (const juce::MouseEvent& e)
{
    if (! swiping)
        return;

    swiping = false;
    swipeEnd = xToSample ((float) e.x);

    if (e.getDistanceFromDragStart() < 4)
    {
        if (onSeek) onSeek (swipeStart);
        repaint();
        return;
    }

    auto a = juce::jmin (swipeStart, swipeEnd);
    auto b = juce::jmax (swipeStart, swipeEnd);

    if (snapSample != nullptr && ! e.mods.isAltDown())
    {
        a = snapSample (a);
        b = snapSample (b);
    }

    if (b - a > 64)
    {
        processor.getCompEngine().swipeSelect (takeIndex, a, b);

        if (onSwiped) onSwiped (a, b);
    }

    repaint();
}

void TakeLaneComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (onWheel != nullptr && getWaveBounds().contains (e.getPosition()))
    {
        const auto bounds = getWaveBounds().toFloat();
        const double fraction = juce::jlimit (0.0, 1.0,
                                              (double) (e.position.x - bounds.getX())
                                                  / (double) juce::jmax (1.0f, bounds.getWidth()));
        const double anchorSec = viewStartSec + fraction * (viewEndSec - viewStartSec);
        onWheel (anchorSec, e, wheel);
        return;
    }

    Component::mouseWheelMove (e, wheel);
}
