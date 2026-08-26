#include "TakeLaneComponent.h"
#include "PluginProcessor.h"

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
    nameLabel.setFont (juce::FontOptions (12.0f));

    addAndMakeVisible (offsetLabel);
    offsetLabel.setJustificationType (juce::Justification::centredLeft);
    offsetLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    offsetLabel.setFont (juce::FontOptions (11.0f));

    auto styleButton = [] (juce::TextButton& b, juce::Colour bg)
    {
        b.setColour (juce::TextButton::buttonColourId, bg);
        b.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    };

    addAndMakeVisible (muteButton);
    styleButton (muteButton, juce::Colour (0xff3a3a3a));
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
    colourButton.setTooltip ("Cycle lane colour");
    colourButton.onClick = [this]
    {
        if (onColourClicked) onColourClicked();
    };

    addAndMakeVisible (deleteButton);
    styleButton (deleteButton, juce::Colour (0xff5c2b2b));
    deleteButton.setTooltip ("Remove take");
    deleteButton.onClick = [this]
    {
        if (onDeleteClicked) onDeleteClicked();
    };

    addAndMakeVisible (nudgeLeftButton);
    styleButton (nudgeLeftButton, juce::Colour (0xff2f3b4a));
    nudgeLeftButton.setTooltip ("Nudge take earlier by 10 ms (Shift: 1 ms)");
    nudgeLeftButton.onClick = [this]
    {
        const double ms = juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? -1.0 : -10.0;
        processor.getCompEngine().nudgeTakeOffsetMs (takeIndex, ms);
        refreshOffsetLabel();
    };

    addAndMakeVisible (nudgeRightButton);
    styleButton (nudgeRightButton, juce::Colour (0xff2f3b4a));
    nudgeRightButton.setTooltip ("Nudge take later by 10 ms (Shift: 1 ms)");
    nudgeRightButton.onClick = [this]
    {
        const double ms = juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? 1.0 : 10.0;
        processor.getCompEngine().nudgeTakeOffsetMs (takeIndex, ms);
        refreshOffsetLabel();
    };

    addAndMakeVisible (resetOffsetButton);
    styleButton (resetOffsetButton, juce::Colour (0xff3a3a3a));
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
    offsetLabel.setText ("offset " + juce::String (ms, 1) + " ms", juce::dontSendNotification);
    repaint();
}

void TakeLaneComponent::rebuildThumbnail()
{
    if (auto* take = processor.getCompEngine().getTake (takeIndex))
    {
        nameLabel.setText ("Take " + juce::String (takeIndex + 1) + " — " + take->name,
                           juce::dontSendNotification);
        colourButton.setColour (juce::TextButton::buttonColourId, take->colour);
        muteButton.setColour (juce::TextButton::buttonColourId,
                              take->muted ? juce::Colour (0xff8b4513) : juce::Colour (0xff3a3a3a));

        if (take->file.existsAsFile())
            thumbnail->setSource (new juce::FileInputSource (take->file));
        else if (take->audio.getNumSamples() > 0)
            thumbnail->clear();
    }

    refreshOffsetLabel();
}

void TakeLaneComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    repaint();
}

juce::Rectangle<int> TakeLaneComponent::getWaveBounds() const
{
    return getLocalBounds().withTrimmedLeft (210).reduced (4, 6);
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
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff1e1e1e));
    g.fillRoundedRectangle (bounds, 6.0f);

    auto* take = processor.getCompEngine().getTake (takeIndex);
    if (take == nullptr)
        return;

    auto wave = getWaveBounds().toFloat();
    const double sr = juce::jmax (1.0, processor.getCurrentSampleRate());
    const double offsetSec = (double) take->offsetSamples / sr;

    // Selected regions for this take (timeline coords)
    g.setColour (take->colour.withAlpha (0.35f));
    for (const auto& r : processor.getCompEngine().getRegions())
    {
        if (r.takeIndex != takeIndex)
            continue;

        const float x1 = sampleToX (r.startSample);
        const float x2 = sampleToX (r.endSample);
        g.fillRect (juce::Rectangle<float> (x1, wave.getY(), juce::jmax (1.0f, x2 - x1), wave.getHeight()));
    }

    if (swiping)
    {
        g.setColour (take->colour.withAlpha (0.55f));
        const float x1 = sampleToX (juce::jmin (swipeStart, swipeEnd));
        const float x2 = sampleToX (juce::jmax (swipeStart, swipeEnd));
        g.fillRect (juce::Rectangle<float> (x1, wave.getY(), juce::jmax (1.0f, x2 - x1), wave.getHeight()));
    }

    g.setColour (take->muted ? take->colour.withAlpha (0.25f) : take->colour.withAlpha (0.9f));

    // Draw file/waveform shifted by take offset on the timeline
    const double fileStart = viewStartSec - offsetSec;
    const double fileEnd = viewEndSec - offsetSec;

    if (thumbnail != nullptr && thumbnail->getTotalLength() > 0.0)
    {
        thumbnail->drawChannels (g, wave.toNearestInt(), fileStart, fileEnd, 1.0f);
    }
    else if (take->audio.getNumSamples() > 0)
    {
        juce::Path path;
        const int w = juce::jmax (1, (int) wave.getWidth());
        const int64_t startSample = (int64_t) std::llround (fileStart * sr);
        const int64_t endSample = (int64_t) std::llround (fileEnd * sr);
        const int64_t span = juce::jmax<int64_t> (1, endSample - startSample);

        path.startNewSubPath (wave.getX(), wave.getCentreY());

        for (int x = 0; x < w; ++x)
        {
            const int64_t s0 = startSample + (span * x) / w;
            const int64_t s1 = startSample + (span * (x + 1)) / w;
            float peak = 0.0f;

            for (int64_t s = s0; s < s1; ++s)
            {
                if (s >= 0 && s < take->audio.getNumSamples())
                    peak = juce::jmax (peak, std::abs (take->audio.getSample (0, (int) s)));
            }

            const float y = wave.getCentreY() - peak * wave.getHeight() * 0.45f;
            path.lineTo (wave.getX() + (float) x, y);
        }

        for (int x = w - 1; x >= 0; --x)
        {
            const int64_t s0 = startSample + (span * x) / w;
            const int64_t s1 = startSample + (span * (x + 1)) / w;
            float peak = 0.0f;

            for (int64_t s = s0; s < s1; ++s)
            {
                if (s >= 0 && s < take->audio.getNumSamples())
                    peak = juce::jmax (peak, std::abs (take->audio.getSample (0, (int) s)));
            }

            const float y = wave.getCentreY() + peak * wave.getHeight() * 0.45f;
            path.lineTo (wave.getX() + (float) x, y);
        }

        path.closeSubPath();
        g.fillPath (path);
    }

    {
        const float px = sampleToX ((int64_t) std::llround (playheadSec * sr));
        if (px >= wave.getX() && px <= wave.getRight())
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.drawLine (px, wave.getY(), px, wave.getBottom(), 1.2f);
        }
    }

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
}

void TakeLaneComponent::resized()
{
    auto left = getLocalBounds().removeFromLeft (210).reduced (6, 6);
    nameLabel.setBounds (left.removeFromTop (16));
    offsetLabel.setBounds (left.removeFromTop (14));
    left.removeFromTop (2);

    auto row1 = left.removeFromTop (22);
    muteButton.setBounds (row1.removeFromLeft (26));
    row1.removeFromLeft (3);
    colourButton.setBounds (row1.removeFromLeft (26));
    row1.removeFromLeft (3);
    deleteButton.setBounds (row1.removeFromLeft (26));

    left.removeFromTop (4);
    auto row2 = left.removeFromTop (22);
    nudgeLeftButton.setBounds (row2.removeFromLeft (48));
    row2.removeFromLeft (3);
    resetOffsetButton.setBounds (row2.removeFromLeft (26));
    row2.removeFromLeft (3);
    nudgeRightButton.setBounds (row2.removeFromLeft (48));
}

void TakeLaneComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! getWaveBounds().contains (e.getPosition()))
        return;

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

    const auto a = juce::jmin (swipeStart, swipeEnd);
    const auto b = juce::jmax (swipeStart, swipeEnd);

    if (b - a > 64)
        processor.getCompEngine().swipeSelect (takeIndex, a, b);

    repaint();
}
