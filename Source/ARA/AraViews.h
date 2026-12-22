#pragma once

#include "AraCompDocument.h"

#include <optional>

class VocalCompAraEditor;

//==============================================================================
/** Song time <-> pixels for the timeline (x is relative to the start of the wave area). */
struct TimeView
{
    double start = 0.0;
    double pxPerSec = 40.0;

    float xFor (double t) const noexcept     { return (float) ((t - start) * pxPerSec); }
    double timeFor (float x) const noexcept  { return start + (double) x / pxPerSec; }
};

//==============================================================================
/** One AudioThumbnail per ARA audio source, dropped when the host destroys the source. */
class WaveformCache final : private juce::ARAAudioSource::Listener
{
public:
    explicit WaveformCache (juce::ChangeListener& listenerToNotify);
    ~WaveformCache() override;

    juce::AudioThumbnail& get (juce::ARAAudioSource& source);

private:
    void willDestroyAudioSource (juce::ARAAudioSource* source) override;

    juce::ChangeListener& listener;
    juce::AudioFormatManager formatManager;
    juce::AudioThumbnailCache thumbnailCache { 32 };
    std::map<juce::ARAAudioSource*, std::unique_ptr<juce::AudioThumbnail>> thumbnails;
    juce::int64 nextHash = 1;
};

//==============================================================================
class AraRuler final : public juce::Component
{
public:
    explicit AraRuler (VocalCompAraEditor& e) : editor (e) {}

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override { mouseDown (e); }
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    VocalCompAraEditor& editor;
};

//==============================================================================
/** The finished comp: one coloured block per bit, showing which take plays where.
    Drag a join between two bits to move it. */
class AraCompStrip final : public juce::Component
{
public:
    explicit AraCompStrip (VocalCompAraEditor& e) : editor (e) {}

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    /** Repaints when the bit under the playhead changes. */
    void updateCurrentBit();

private:
    double timeAt (int x) const;
    bool findEdge (int x, double& edge) const;
    void showMenu (double t);

    VocalCompAraEditor& editor;
    bool draggingEdge = false;
    double edgeFrom = 0.0, edgeTo = 0.0;
    int currentBit = -2;
};

//==============================================================================
/** One take (DAW track): its clips and waveforms, with the used parts lit up. Swipe to comp. */
class AraTakeLane final : public juce::Component
{
public:
    AraTakeLane (VocalCompAraEditor& e, juce::ARARegionSequence& s, int takeIndex);

    juce::ARARegionSequence& getSequence() const noexcept { return sequence; }
    juce::Rectangle<int> getWaveArea() const;
    juce::Button& getSoloButton() noexcept { return soloButton; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    double timeAt (int x) const;
    void showMenu (double t);
    void updateHover (const juce::MouseEvent& e);
    /** The bit a click at t would pick (limited to this take's clip), if the take has a clip there. */
    std::optional<vcara::Span> bitAt (double t) const;

    VocalCompAraEditor& editor;
    juce::ARARegionSequence& sequence;
    const int index;

    juce::TextButton soloButton { "S" };
    bool dragging = false, moved = false;
    double dragStart = 0.0, dragEnd = 0.0;
    juce::ModifierKeys dragMods;
    std::optional<vcara::Span> hoverBit;
};

//==============================================================================
/** Host playhead line drawn over the ruler, comp strip and lanes. */
class AraPlayheadOverlay final : public juce::Component
{
public:
    explicit AraPlayheadOverlay (VocalCompAraEditor& e) : editor (e) { setInterceptsMouseClicks (false, false); }

    void update();
    void paint (juce::Graphics& g) override;

private:
    VocalCompAraEditor& editor;
    float lastX = -100.0f;
};
