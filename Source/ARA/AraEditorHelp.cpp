#include "AraEditor.h"

// Guided tour + Learn lessons for Vocal Comp ARA, written for a complete beginner.

namespace
{
    namespace stop
    {
        enum Stop
        {
            welcome, takes, hintBar, click, swipe, hear, comp, joins, numbers, solo,
            play, loop, ruler, snap, crossfade, undo, reset, zoom, saved, helpAgain
        };
    }
}

void VocalCompAraEditor::setUpHelp()
{
    auto self = [] (juce::Component& c) { return [&c]() -> juce::Component* { return &c; }; };
    auto firstLane = [this]() -> juce::Component* { return lanes.isEmpty() ? nullptr : lanes.getFirst(); };
    auto secondLane = [this]() -> juce::Component* { return lanes.size() < 2 ? (lanes.isEmpty() ? nullptr : lanes.getFirst()) : lanes[1]; };
    auto waveOf = [] (juce::Component& c) { return static_cast<AraTakeLane&> (c).getWaveArea(); };

    std::vector<GuidedTour::Step> steps (stop::helpAgain + 1);

    steps[stop::welcome] = { "Hi! This is Vocal Comp ARA",
                             "When you sing a song lots of times, each try is called a take. This helps you pick the best "
                             "bits of every take, right inside Mixcraft.\n\nNo saving files, no dragging files back. "
                             "Press Next (or the right arrow key).",
                             nullptr, nullptr };

    steps[stop::takes] = { "Your takes",
                           "Each row is one of your singing tracks in Mixcraft. Take 1 is the top track.\n\n"
                           "The little number on the right is its key: press it to use that take.\n"
                           "If a take is missing, add Vocal Comp ARA to that track too.",
                           firstLane, nullptr };

    steps[stop::hintBar] = { "The helper line",
                             "Move your mouse over anything and this line tells you what a click will do, before you click.\n\n"
                             "When you change something, it turns yellow and tells you what just happened.",
                             self (hintLabel), nullptr };

    steps[stop::click] = { "Click to pick",
                           "Point at a take. A box shows the bit you would get. Click, and that take plays there.\n\n"
                           "The bright colour is what you hear. Grey is not playing.",
                           secondLane, waveOf };

    steps[stop::swipe] = { "Drag to pick any part",
                           "Hold the mouse button down and drag across the part of a take you like. "
                           "Let go, and that part lights up.",
                           secondLane, waveOf };

    steps[stop::hear] = { "Double-click to hear it",
                          "Double-click a take and the song plays from just before that bit, so you hear how it fits.",
                          firstLane, waveOf };

    steps[stop::comp] = { "Your comp",
                          "This strip shows what you hear: which take plays where. The white box is the bit playing right now.\n\n"
                          "Right-click a block to pick a different take for it, or to make it silent.",
                          self (compStrip), nullptr };

    steps[stop::joins] = { "Move a join",
                           "Where two colours meet is a join. Point at it until you see the <-> arrows, then drag it "
                           "left or right to change where one take hands over to the next.",
                           self (compStrip), nullptr };

    steps[stop::numbers] = { "Number keys and arrows",
                             "Press 1, 2, 3... to use that take where the white line is.\n"
                             "Press Up or Down to try the next take there.\n"
                             "Press Left or Right to jump to the next join.",
                             self (compStrip), nullptr };

    steps[stop::solo] = { "Listen to one take",
                          "Click S to hear only this take, all the way through. Click S again (or press Esc) to hear your comp.\n\n"
                          "Shift + the take's number does the same.",
                          [this]() -> juce::Component* { return lanes.isEmpty() ? nullptr : &lanes.getFirst()->getSoloButton(); },
                          nullptr };

    steps[stop::play] = { "Play it",
                          "Click Play (or press Space) to play the song in Mixcraft. The white line shows where you are.",
                          self (playButton), nullptr };

    steps[stop::loop] = { "Loop a bit",
                          "Loop plays the bit under the white line over and over.\n\n"
                          "While it loops, press 1, 2, 3 or Up and Down to try each take until you love it. "
                          "Press L (or Loop) to stop.",
                          self (loopButton), nullptr };

    steps[stop::ruler] = { "Jump around",
                           "Click on the numbers at the top to move the white line there. The yellow numbers are bars.",
                           self (ruler), nullptr };

    steps[stop::snap] = { "Neat edges",
                          "When Snap is on, your drags and joins stick to the beats of the song.\n"
                          "Hold Alt while dragging to place them anywhere.",
                          self (snapButton), nullptr };

    steps[stop::crossfade] = { "Smooth joins",
                               "This blends one take into the next so you don't hear a click. 10 ms is a good start.",
                               self (crossfadeSlider), nullptr };

    steps[stop::undo] = { "Oops? Undo!",
                          "Made a mistake? Click Undo (or Ctrl+Z). Point at Undo to see what it will undo. Redo puts it back.",
                          self (undoButton), nullptr };

    steps[stop::reset] = { "Start again",
                           "Start Again goes back to the beginning: the top take plays everywhere it has singing. "
                           "You can Undo this too.",
                           self (resetButton), nullptr };

    steps[stop::zoom] = { "See more or less",
                          "Fit shows all your takes. Zoom gets closer.\n"
                          "Ctrl + mouse wheel zooms, Shift + mouse wheel scrolls.",
                          self (fitButton), nullptr };

    steps[stop::saved] = { "It saves by itself",
                           "Your comp is saved inside your Mixcraft project when you save the project. "
                           "Mixcraft plays your comp from these tracks, so there is nothing to export.",
                           nullptr, nullptr };

    steps[stop::helpAgain] = { "Need help again?",
                               "Click Guide to see this tour again, or Learn for easy lessons.\n\nHave fun singing!",
                               self (learnButton), nullptr };

    tour.setSteps (std::move (steps));

    std::vector<LearnPanel::Lesson> lessons;

    lessons.push_back ({ "What is this?",
                         "Vocal Comp ARA helps you make one perfect singing track out of lots of tries.",
                         { "You sing the same song a few times. Each try is called a take.",
                           "Some bits of each take are great. Some bits are not so great.",
                           "You pick the great bits from each take.",
                           "They play together as one super take. That is called the comp." },
                         "ARA is a special link that lets this plug-in see your Mixcraft tracks directly.",
                         stop::welcome });

    lessons.push_back ({ "Set it up in Mixcraft",
                         "You only do this once for each song.",
                         { "Record each take on its own track, all lined up with the song.",
                           "On the first take track, add Vocal Comp ARA as the very first effect.",
                           "Do the same on every other take track.",
                           "Open the plug-in on any of those tracks. All your takes show up in one window." },
                         "If you see \"This plug-in needs ARA\", your Mixcraft loaded it as a normal effect. "
                         "Remove it and add it again, choosing the ARA option if Mixcraft asks.",
                         stop::takes });

    lessons.push_back ({ "Pick the best bits",
                         "This is the fun part!",
                         { "Point at a take. A box shows the bit you would get.",
                           "Click, and that take plays there. It lights up.",
                           "Or hold the mouse button down and drag across any part you like.",
                           "Read the helper line at the top: it always says what a click will do." },
                         "Only one take plays at a time, so you never hear two takes on top of each other.",
                         stop::click });

    lessons.push_back ({ "Listen to it",
                         "Hear how your comp sounds.",
                         { "Click Play or press Space. Mixcraft plays the song.",
                           "Double-click a bit to hear it from just before it starts.",
                           "Click the numbers at the top to move the white line.",
                           "Click S on a take (or Shift + its number) to hear only that take. Esc brings the comp back." },
                         "The white box in \"Your comp\" shows the bit you are hearing right now.",
                         stop::hear });

    lessons.push_back ({ "Try takes really fast",
                         "The quickest way to choose the best take for one line.",
                         { "Click the line in \"Your comp\" to put the white line on it.",
                           "Press L. That bit plays over and over.",
                           "Press 1, 2, 3 (or Up and Down) to hear each take there.",
                           "When you love it, press L again to stop looping." },
                         "If Loop doesn't work, set the loop in Mixcraft instead. Some DAWs don't let plug-ins do it.",
                         stop::loop });

    lessons.push_back ({ "Move a join",
                         "Make one take hand over to the next at exactly the right moment.",
                         { "In \"Your comp\", point at the place where two colours meet.",
                           "When you see the <-> arrows, hold the mouse button down.",
                           "Drag left or right, then let go.",
                           "Right-click a block for more: pick a take, loop it, or make it silent (Delete)." },
                         "Hold Alt while dragging to move the join off the beat.",
                         stop::joins });

    lessons.push_back ({ "Fix mistakes",
                         "Nothing you do here can break your takes. Your recordings are never changed.",
                         { "Click Undo (or Ctrl+Z) to take back your last change. Point at it to see what it will undo.",
                           "Click Redo (or Ctrl+Y) to put it back.",
                           "Click Start Again to go back to the top take everywhere." },
                         "Turn Snap on so your swipes land neatly on the beat.",
                         stop::undo });

    lessons.push_back ({ "Saving",
                         "There is no export and no import. That's the whole point!",
                         { "Save your Mixcraft project like normal.",
                           "Your comp is saved inside the project.",
                           "Next time you open the project, your comp is still there." },
                         "Want one single vocal file? Use Mixcraft's mixdown or freeze on the take tracks.",
                         stop::saved });

    lessons.push_back ({ "Keyboard shortcuts",
                         "Little shortcuts that save time.",
                         { "Space: play or stop.     L: loop the bit at the white line.",
                           "1 to 9: use that take at the white line.     Shift + 1 to 9: solo that take.",
                           "Up / Down: try the next take.     Left / Right: jump to the next join.",
                           "Delete: make the bit silent.     Ctrl+Z: undo.     Ctrl+Y: redo.",
                           "F: fit.     + and -: zoom.     Home: go to the start.     Esc: stop solo or loop.",
                           "F1: open these lessons." },
                         "Click inside the plug-in window first so it hears your keys.",
                         stop::numbers });

    learnPanel.setLessons (std::move (lessons));
    learnPanel.onShowMe = [this] (int step) { learnPanel.close(); if (controller != nullptr) tour.start (step); };
    learnPanel.onStartTour = [this] { learnPanel.close(); if (controller != nullptr) tour.start(); };

    guideButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accentBlue));
    learnButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff7a5aa6));
    guideButton.onClick = [this] { tour.start(); };
    learnButton.onClick = [this] { learnPanel.open(); };

    addChildComponent (learnPanel);
    addChildComponent (tour);
}
