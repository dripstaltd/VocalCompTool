#include "BackingLaneComponent.h"
#include "PluginProcessor.h"
#include "TakeLaneComponent.h"
#include "MixcraftStyle.h"

namespace
{
    constexpr juce::uint32 backingColour = 0xff218142;   // Mixcraft green
}

//==============================================================================
BackingLaneComponent::BackingLaneComponent (VocalCompAudioProcessor& p) : processor (p)
{
    auto& engine = processor.getCompEngine();
    thumbnail = std::make_unique<juce::AudioThumbnail> (512, engine.getFormatManager(), engine.getThumbnailCache());
    thumbnail->addChangeListener (this);

    titleLabel.setFont (MixcraftStyle::font (13.0f, true));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    titleLabel.setBorderSize ({});
    titleLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (titleLabel);

    for (auto* b : std::initializer_list<juce::Button*> { &muteButton, &removeButton, &nudgeLeftButton,
                                                          &nudgeRightButton, &setButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    for (auto* b : { &muteButton, &nudgeLeftButton, &nudgeRightButton, &setButton })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (MixcraftStyle::control));
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    }

    muteButton.setTooltip ("Mute backing");
    muteButton.onClick = [this]
    {
        auto& eng = processor.getCompEngine();
        eng.setBackingMuted (! eng.getBacking().muted);
    };

    removeButton.setTooltip ("Remove backing track");
    removeButton.onClick = [this] { processor.getCompEngine().clearBacking(); };

    const juce::String nudgeTip = " (Shift: 1 ms, Ctrl: 100 ms). Moves the backing relative to the takes.";
    nudgeLeftButton.setTooltip ("Backing earlier by 10 ms" + nudgeTip);
    nudgeRightButton.setTooltip ("Backing later by 10 ms" + nudgeTip);

    auto nudge = [this] (double sign)
    {
        const auto mods = juce::ModifierKeys::getCurrentModifiers();
        const double ms = mods.isShiftDown() ? 1.0 : (mods.isCtrlDown() ? 100.0 : 10.0);
        // Moving the backing later == the takes sit earlier in the song
        processor.getCompEngine().nudgeSongOffsetMs (-sign * ms);
    };

    nudgeLeftButton.onClick  = [nudge] { nudge (-1.0); };
    nudgeRightButton.onClick = [nudge] { nudge (1.0); };

    setButton.setTooltip ("Set where the takes start in the song, and the tempo grid");
    setButton.onClick = [this] { if (onSetPositionClicked) onSetPositionClicked(); };

    gainSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gainSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    gainSlider.setRange (0.0, 1.5, 0.01);
    gainSlider.setTooltip ("Backing level (preview only)");
    gainSlider.setWantsKeyboardFocus (false);
    gainSlider.setColour (juce::Slider::trackColourId, juce::Colour (backingColour));
    gainSlider.onValueChange = [this] { processor.getCompEngine().setBackingGain ((float) gainSlider.getValue()); };
    addAndMakeVisible (gainSlider);

    refresh();
}

BackingLaneComponent::~BackingLaneComponent()
{
    thumbnail->removeChangeListener (this);
}

void BackingLaneComponent::setVisibleRange (double startSec, double endSec)
{
    viewStartSec = startSec;
    viewEndSec = juce::jmax (startSec + 0.01, endSec);
    repaint();
}

void BackingLaneComponent::setPlayheadSeconds (double seconds)
{
    playheadSec = seconds;
    repaint();
}

void BackingLaneComponent::setTempoGrid (const TempoGrid& grid)
{
    tempo = grid;
    repaint();
}

void BackingLaneComponent::refresh()
{
    auto& engine = processor.getCompEngine();
    const auto& backing = engine.getBacking();
    const bool loaded = backing.isLoaded();

    const bool locked = backing.arrangement.isValid();
    if (backing.file != thumbnailFile || arrangement != backing.arrangement)
    {
        thumbnailFile = backing.file;

        arrangement = backing.arrangement;
        if (locked)
        {
            thumbnail->reset (2, engine.getSampleRate(), backing.audio.getNumSamples());
            thumbnail->addBlock (0, backing.audio, 0, backing.audio.getNumSamples());
        }
        else if (thumbnailFile.existsAsFile())
            thumbnail->setSource (new juce::FileInputSource (thumbnailFile));
        else
            thumbnail->clear();
    }

    titleLabel.setText (loaded ? "B  " + backing.file.getFileNameWithoutExtension() : "B  Backing",
                        juce::dontSendNotification);

    muteButton.setColour (juce::TextButton::buttonColourId,
                          juce::Colour (backing.muted ? MixcraftStyle::muteOn : MixcraftStyle::control));
    gainSlider.setValue (backing.gain, juce::dontSendNotification);

    for (juce::Component* c : { (juce::Component*) &muteButton, (juce::Component*) &removeButton,
                                (juce::Component*) &gainSlider })
        c->setEnabled (loaded);
    removeButton.setVisible (! locked);
    nudgeLeftButton.setVisible (! locked);
    nudgeRightButton.setVisible (! locked);
    setButton.setVisible (! locked);

    repaint();
}

void BackingLaneComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    repaint();
}

juce::Rectangle<int> BackingLaneComponent::getWaveBounds() const
{
    return getLocalBounds().withTrimmedLeft (TakeLaneComponent::gutterWidth).withTrimmedBottom (2);
}

juce::Rectangle<int> BackingLaneComponent::getControlStripBounds() const
{
    return { 12, 26, TakeLaneComponent::gutterWidth - 18, 24 };
}

//==============================================================================
void BackingLaneComponent::paint (juce::Graphics& g)
{
    const auto header = getLocalBounds().removeFromLeft (TakeLaneComponent::gutterWidth).withTrimmedBottom (2);
    MixcraftStyle::paintTrackHeader (g, header, juce::Colour (backingColour));
    MixcraftStyle::paintControlStrip (g, getControlStripBounds());

    g.setColour (juce::Colour (MixcraftStyle::separator));
    g.fillRect (getLocalBounds().removeFromBottom (2));

    auto& engine = processor.getCompEngine();
    const auto& backing = engine.getBacking();
    if (backing.arrangement.isValid())
    {
        g.setColour (juce::Colour (0xffb8e9bf));
        g.setFont (MixcraftStyle::font (12.0f, true));
        g.drawText ("Locked  /  Preview only", getControlStripBounds().withTrimmedLeft (48),
                    juce::Justification::centredLeft);
    }
    const auto wave = getWaveBounds().toFloat();

    juce::Graphics::ScopedSaveState laneClip (g);
    g.reduceClipRegion (wave.toNearestInt());
    MixcraftStyle::paintLaneBackground (g, wave, tempo, viewStartSec, viewEndSec);

    const double span = juce::jmax (0.01, viewEndSec - viewStartSec);
    auto timeToX = [&] (double sec) { return wave.getX() + (float) ((sec - viewStartSec) / span) * wave.getWidth(); };

    if (backing.isLoaded())
    {
        const double sr = juce::jmax (1.0, engine.getSampleRate());
        const double offsetSec = (double) engine.getSongOffsetSamples() / sr;
        const double startSec = -offsetSec;
        const double endSec = startSec + (double) backing.audio.getNumSamples() / sr;

        const float x1 = timeToX (startSec), x2 = timeToX (endSec);
        const auto clipArea = juce::Rectangle<float> (x1, wave.getY() + 2.0f, juce::jmax (2.0f, x2 - x1), wave.getHeight() - 4.0f);
        const auto colours = MixcraftStyle::clipColours (juce::Colour (backingColour));
        const auto body = MixcraftStyle::paintClip (g, clipArea, colours, backing.file.getFileName());

        {
            juce::Graphics::ScopedSaveState bodyClip (g);
            g.reduceClipRegion (body.toNearestInt());

            // Two channels, one above the other, as Mixcraft draws stereo clips
            auto channelArea = juce::Rectangle<float> (wave.getX(), body.getY(), wave.getWidth(), body.getHeight());
            const auto top = channelArea.removeFromTop (channelArea.getHeight() * 0.5f);

            for (const auto& lane : { top, channelArea })
            {
                g.setColour (colours.centre);
                g.fillRect (lane.getX(), lane.getCentreY() - 0.5f, lane.getWidth(), 1.0f);
            }

            if (thumbnail->getTotalLength() > 0.0)
            {
                g.setColour (colours.wave);
                const int numChannels = thumbnail->getNumChannels();
                thumbnail->drawChannel (g, top.toNearestInt(), viewStartSec + offsetSec, viewEndSec + offsetSec, 0, 1.0f);
                thumbnail->drawChannel (g, channelArea.toNearestInt(), viewStartSec + offsetSec, viewEndSec + offsetSec,
                                        juce::jmin (1, numChannels - 1), 1.0f);
            }
        }

        if (backing.muted)
        {
            g.setColour (juce::Colour (MixcraftStyle::lane).withAlpha (0.7f));
            g.fillRect (clipArea);
        }
    }
    else
    {
        g.setColour (juce::Colour (MixcraftStyle::textDim));
        g.setFont (MixcraftStyle::font (13.0f));
        g.drawText ("Click to load a backing track. Its audio is used only during preview.",
                    wave.reduced (12.0f, 0.0f), juce::Justification::centredLeft, true);
    }

    MixcraftStyle::paintPlayhead (g, timeToX (playheadSec), wave.getY(), wave.getBottom());
}

void BackingLaneComponent::resized()
{
    auto top = juce::Rectangle<int> (14, 4, TakeLaneComponent::gutterWidth - 20, 18);
    gainSlider.setBounds (top.removeFromRight (70));
    top.removeFromRight (4);
    titleLabel.setBounds (top);

    auto strip = getControlStripBounds();
    muteButton.setBounds (strip.removeFromLeft (40));
    nudgeLeftButton.setBounds (strip.removeFromLeft (32));
    nudgeRightButton.setBounds (strip.removeFromLeft (32));
    setButton.setBounds (strip.removeFromLeft (44));
    strip.removeFromLeft (2);
    removeButton.setBounds (strip.withSizeKeepingCentre (juce::jmin (strip.getWidth(), 22), strip.getHeight()));
}

void BackingLaneComponent::mouseDown (const juce::MouseEvent& e)
{
    if (getWaveBounds().contains (e.getPosition()) && onLoadClicked
        && (! processor.getCompEngine().hasBacking() || e.mods.isPopupMenu()))
        onLoadClicked();
    else if (getWaveBounds().contains (e.getPosition()) && onSeek && ! e.mods.isPopupMenu())
        onSeek (viewStartSec + (viewEndSec - viewStartSec) * (e.x - getWaveBounds().getX())
                / juce::jmax (1, getWaveBounds().getWidth()));
}

void BackingLaneComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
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
