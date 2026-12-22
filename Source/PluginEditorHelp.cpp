#include "PluginEditor.h"

// Guided tour + Learn lessons for the Vocal Comp editor, written for a complete beginner.

namespace
{
    namespace stop
    {
        enum Stop
        {
            welcome, importTakes, takeRows, swipe, compStrip, backingRow, backingSet, timeline, preview,
            loop, solo, snap, autoAlign, undo, saveToDaw, exportWav, helpAgain
        };
    }
}

void VocalCompAudioProcessorEditor::setUpHelp()
{
    auto firstLane = [this]() -> TakeLaneComponent* { return lanes.isEmpty() ? nullptr : lanes.getFirst(); };
    auto self = [] (juce::Component& c) { return [&c]() -> juce::Component* { return &c; }; };

    std::vector<GuidedTour::Step> steps (stop::helpAgain + 1);

    steps[stop::welcome] = { "Hi! This is Vocal Comp",
                       "When you sing a song lots of times, each try is called a take. "
                       "Vocal Comp helps you pick the best bits from every take and glue them into one great song.\n\n"
                       "Let's look around. Press Next (or the right arrow key).",
                       nullptr, nullptr };

    steps[stop::importTakes] = { "Bring in your singing",
                           "Click the folder button (or +Take) to pick your singing recordings. Each one gets its own row.\n\n"
                           "Came from Mixcraft with Vocal Comp Link? Then your takes are already here!",
                           self (toolbar.importButton), nullptr };

    steps[stop::takeRows] = { "These are your takes",
                        "Each coloured row is one try at singing. The wiggly shape is your voice: "
                        "big wiggles are loud, flat bits are quiet.",
                        [this, firstLane]() -> juce::Component* { if (auto* l = firstLane()) return l; return &laneViewport; },
                        nullptr };

    steps[stop::swipe] = { "Pick the best bits",
                     "Hold the mouse button down on a row and drag sideways over the part you like, then let go. "
                     "It lights up - that bit is now picked!\n\nDrag on another row to pick a different bit from that take.",
                     [this, firstLane]() -> juce::Component* { if (auto* l = firstLane()) return l; return &laneViewport; },
                     [] (juce::Component& c)
                     {
                         if (auto* lane = dynamic_cast<TakeLaneComponent*> (&c))
                             return lane->getWaveArea();
                         return c.getLocalBounds();
                     } };

    steps[stop::compStrip] = { "Your finished song",
                         "This strip shows which take is used where. Each colour is a take.\n\n"
                         "Drag the line between two colours to move where they swap. Right-click a block to change it.",
                         self (compLane), nullptr };

    steps[stop::backingRow] = { "The music",
                          "Put your song's music here (without the singing) so you can hear if the singing is in time.\n\n"
                          "Click this row, or the Backing button, to add it.",
                          self (backingLane), nullptr };

    steps[stop::backingSet] = { "Line up the music",
                          "If the music and the singing don't start together, click Set... and type when the singing starts "
                          "in the song. Or press -10 / +10 to slide the music a tiny bit.",
                          [this]() -> juce::Component* { return &backingLane.getSetButton(); }, nullptr };

    steps[stop::timeline] = { "The timeline",
                        "This shows the time and the bar numbers.\n\n"
                        "Click it to choose where to start listening. Drag along it to make a loop.",
                        self (ruler), nullptr };

    steps[stop::preview] = { "Listen!",
                       "Click Play (or press the Space bar) to hear your song. Click Stop to stop.",
                       self (transport.previewButton), nullptr };

    steps[stop::loop] = { "Play it again and again",
                    "Turn on the Loop button to hear the same bit over and over while you choose. Press L to switch it on or off.",
                    self (transport.loopButton), nullptr };

    steps[stop::solo] = { "Hear just one take",
                    "Press solo on a row to hear only that take. Press solo again to go back to your finished song.",
                    [firstLane]() -> juce::Component* { if (auto* l = firstLane()) return &l->getSoloButton(); return nullptr; },
                    nullptr };

    steps[stop::snap] = { "Snap to the beat",
                    "Turn on Snap and your picks jump neatly onto the beat. Hold Alt when you want to pick freely.",
                    self (toolbar.snapButton), nullptr };

    steps[stop::autoAlign] = { "Make the takes line up",
                         "If your takes start at different times, Auto-Align slides them so they match Take 1.\n\n"
                         "Use -10 / +10 on a row to fine-tune.",
                         self (toolbar.autoAlignButton), nullptr };

    steps[stop::undo] = { "The oops button",
                    "Made a mistake? Click the Undo arrow (or press Ctrl+Z). The Redo arrow brings it back.",
                    self (toolbar.undoButton), nullptr };

    steps[stop::saveToDaw] = { "Send it home",
                         "When it sounds great, click Save to DAW. Your finished singing goes back to Mixcraft.",
                         self (toolbar.saveDawButton), nullptr };

    steps[stop::exportWav] = { "Save a copy",
                         "The save button exports your finished singing as a file. It starts at the very beginning of the song, "
                         "so put it at 0:00 in Mixcraft and it will be in time.",
                         self (toolbar.exportButton), nullptr };

    steps[stop::helpAgain] = { "Need help again?",
                         "Click Guide to see this tour again, or Learn for easy lessons you can read at your own speed.\n\n"
                         "Have fun singing!",
                         self (learnButton), nullptr };

    if (toolbar.projectButton.isVisible())
    {
        steps[stop::importTakes] = { "Open your Mixcraft 9 project",
            "Save in Mixcraft. Put Vocal Comp first on the vocal track, then click Open MX9. "
            "Choose the vocal track and the separate backing track. All occupied take lanes load together.",
            self (toolbar.projectButton), nullptr };
        steps[stop::backingRow] = { "Backing preview",
            "The backing follows the saved timeline. Adjust its preview gain or mute it here. "
            "Mixcraft plays its own backing when you run the song.", self (backingLane), nullptr };
        steps[stop::backingSet] = { "Project timing",
            "Open MX9 keeps the time of each clip, including gaps and trims. Save and reload if you move clips "
            "before comping. Reloading replaces your edit.", self (toolbar.projectButton), nullptr };
        steps[stop::saveToDaw] = { "Keep your comp",
            "After your first swipe, only the chosen regions play on this track. Click Save to DAW, "
            "then save your Mixcraft project. Bypass the effect to hear the original lanes.",
            self (toolbar.saveDawButton), nullptr };
    }
    tour.setSteps (std::move (steps));

    std::vector<LearnPanel::Lesson> lessons;

    lessons.push_back ({ "What is Vocal Comp?",
                         "Vocal Comp helps you make one perfect singing track out of lots of tries.",
                         { "You sing the same song a few times. Each try is called a take.",
                           "Some bits of each take are great. Some bits are not so great.",
                           "Vocal Comp lets you pick the great bits from each take.",
                           "It glues them together into one super take. That is called the comp." },
                         "Comp is short for composite, which means \"made from lots of parts\".",
                         stop::welcome });

    lessons.push_back ({ "Words to know",
                         "Here are the special words this app uses. Each one is easy!",
                         { "Take - one try at singing the song.",
                           "Comp - your finished song, made from the best bits.",
                           "Backing - the music, without your singing.",
                           "Swipe - hold the mouse button down and drag sideways to pick a bit.",
                           "Playhead - the yellow line that shows where you are listening.",
                           "Loop - playing the same bit again and again.",
                           "DAW - the big music program, like Mixcraft." },
                         {}, -1 });

    lessons.push_back ({ "Get your singing in",
                         "First we need your takes. There are two ways to bring them in.",
                         { "Easiest way: in Mixcraft, open Vocal Comp Link and press Open in Vocal Comp.",
                           "Or click the folder button (or +Take) at the top.",
                           "Pick your singing files and click Open.",
                           "Each file turns into its own coloured row." },
                         "You can also drag singing files from a folder straight onto Vocal Comp.",
                         stop::importTakes });

    lessons.push_back ({ "Add the music",
                         "Hearing the music while you choose helps you know the singing is in time.",
                         { "In Mixcraft, turn off (mute) the singing tracks.",
                           "Save the whole song as a WAV file. Mixcraft calls this a mix down.",
                           "In Vocal Comp, click Backing, or click the Backing row.",
                           "Pick the file you just saved.",
                           "Click Set... and type when your singing starts in the song." },
                         "If the music sounds a little early or late, press -10 or +10 on the Backing row to slide it.",
                         stop::backingRow });

    lessons.push_back ({ "Pick the best bits",
                         "This is the fun part! You choose which take to use for each part of the song.",
                         { "Find a row with a part you like.",
                           "Hold the mouse button down at the start of that part.",
                           "Drag to the end of the part, then let go.",
                           "It lights up. That bit is now in your comp!",
                           "Do the same on other rows for the other parts." },
                         "Quick swap: click the timeline above a bit, then press 1 for Take 1, 2 for Take 2, and so on.",
                         stop::swipe });

    lessons.push_back ({ "Listen to it",
                         "Listen often - your ears are the best judge.",
                         { "Click the timeline where you want to start.",
                           "Press the Space bar (or Play) to play.",
                           "Press the Space bar again to stop.",
                           "Turn on Loop (or press L) to hear a bit again and again.",
                           "Press S on a row to hear just that one take." },
                         "Drag along the timeline to choose exactly which bit loops.",
                         stop::preview });

    lessons.push_back ({ "Fix and tidy up",
                         "Nothing you do here can break your recordings. You can always change your mind.",
                         { "Pressed the wrong thing? Press Ctrl+Z to undo.",
                           "In the Comp strip, drag the line between two colours to move it.",
                           "Right-click a block in the Comp strip to change its take or delete it.",
                           "Turn up Crossfade to make the joins smoother." },
                         "Your original take files are never changed.",
                         stop::compStrip });

    lessons.push_back ({ "Make things line up",
                         "Sometimes takes start at slightly different times. Here is how to fix that.",
                         { "Click Auto-Align. It slides every take to match Take 1.",
                           "Still a little off? Press -10 or +10 on that row.",
                           "Hold Shift while pressing for tiny steps.",
                           "Turn on Snap to make your picks jump onto the beat." },
                         {}, stop::autoAlign });

    lessons.push_back ({ "Send it back to Mixcraft",
                         "When your comp sounds great, send it back to your song.",
                         { "Click the orange Save to DAW button.",
                           "Go back to Mixcraft.",
                           "Vocal Comp Link shows that your comp is ready.",
                           "Tick Play comp in sync to hear it with the song, or drag it onto a track at the very start (0:00)." },
                         "Came in through Edit in external editor? Save to DAW writes over the earliest take's copy "
                         "(never the backing) - then close Vocal Comp so Mixcraft loads it again.",
                         stop::saveToDaw });

    lessons.push_back ({ "Keyboard shortcuts",
                         "Keys that make comping faster. Click the window first so it hears the keys.",
                         { "Space - play or stop.",
                           "L - loop on or off.",
                           "1 to 9 - use that take for the bit under the playhead.",
                           "Up / Down arrows - try the take above or below.",
                           "Delete - remove the bit under the playhead.",
                           "Ctrl+Z - undo.   Ctrl+Y - redo.",
                           "Home - go back to the start.",
                           "F1 - open these lessons." },
                         {}, -1 });

    if (toolbar.projectButton.isVisible())
    {
        lessons[2] = { "Mixcraft 9 take lanes", "Start with two audio tracks.",
            { "Save the .mx9 in Mixcraft.", "Add Vocal Comp first on the vocal track.",
              "Click Open MX9 and choose the saved file.", "Choose vocals and backing, then Load lanes." },
            "One row per occupied lane. No sends required.", stop::importTakes };
        lessons[3] = { "Backing preview", "Keep the music on its own track.",
            { "Choose it as backing in Open MX9.", "Use mute or gain to change preview playback." },
            "Only the vocal comp goes to Mixcraft.", stop::backingRow };
        lessons[8] = { "Save in Mixcraft", "The comp plays through the effect.",
            { "Click Save to DAW.", "Save the Mixcraft project with Ctrl+S." },
            "Bypass Vocal Comp to hear the original track.", stop::saveToDaw };
    }
    learnPanel.setLessons (std::move (lessons));

    learnPanel.onShowMe = [this] (int step) { tour.start (step); };
    learnPanel.onStartTour = [this] { tour.start (0); };
    tour.onFinished = [this] { grabKeyboardFocus(); };

    guideButton.setTooltip ("Step-by-step tour of the screen");
    learnButton.setTooltip ("Easy lessons (F1)");
    guideButton.onClick = [this] { tour.start (0); };
    learnButton.onClick = [this] { learnPanel.open(); };
    guideButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accentBlue));
    learnButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::bgButton));

    for (auto* b : { &guideButton, &learnButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    addChildComponent (learnPanel);
    addChildComponent (tour);
}
