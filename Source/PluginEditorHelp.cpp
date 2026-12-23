#include "PluginEditor.h"

// Guided tour + Learn lessons for the Vocal Comp editor, written for a complete beginner.

namespace
{
    namespace stop
    {
        enum Stop
        {
            welcome, importTakes, takeRows, swipe, compStrip, backingRow, backingSet, timeline, preview,
            loop, solo, snap, autoAlign, undo, saveToDaw, exportWav, fit, navigate, helpAgain
        };
    }
}

void VocalCompAudioProcessorEditor::setUpHelp()
{
    auto firstLane = [this]() -> TakeLaneComponent* { return lanes.isEmpty() ? nullptr : lanes.getFirst(); };
    auto self = [] (juce::Component& c) { return [&c]() -> juce::Component* { return &c; }; };

    std::vector<GuidedTour::Step> steps (stop::helpAgain + 1);

    steps[stop::importTakes] = { "Bring in your singing",
                           "Click the folder button (or +Take) to pick your singing recordings. Each one gets its own row.\n\n"
                           "Came from Mixcraft with Vocal Comp Link? Then your takes are already here!",
                           self (toolbar.importButton), nullptr };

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

    steps[stop::backingRow] = { "The music",
                          "Put your song's music here (without the singing) so you can hear if the singing is in time.\n\n"
                          "Click this row, or the Backing button, to add it.",
                          self (backingLane), nullptr };

    steps[stop::backingSet] = { "Line up the music",
                          "If the music and the singing don't start together, click Set... and type when the singing starts "
                          "in the song. Or press -10 / +10 to slide the music a tiny bit.",
                          [this]() -> juce::Component* { return &backingLane.getSetButton(); }, nullptr };

    steps[stop::solo] = { "Hear just one take",
                    "Use solo to preview one take with the backing before you swipe. Click solo again to hear the comp.",
                    [firstLane]() -> juce::Component* { if (auto* l = firstLane()) return &l->getSoloButton(); return nullptr; },
                    nullptr };

    steps[stop::snap] = { "Snap to the beat",
                    "Turn on Snap and your picks jump neatly onto the beat. Hold Alt when you want to pick freely.",
                    self (toolbar.snapButton), nullptr };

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
            "Save in Mixcraft. Add Vocal Comp first on the vocal track. Click Open MX9 or drop your .mx9 file here. "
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
    steps[stop::welcome] = { "Build a vocal comp",
        "Choose a phrase from each take, then listen to the result with your backing. "
        "Use Next and Back to explore the controls. Esc closes this guide.", nullptr, nullptr };
    steps[stop::takeRows] = { "One row per occupied lane",
        "Click a waveform to move the cue. Drag across a phrase to choose it. "
        "Scroll the lane list to see more takes.", self (laneViewport), nullptr };
    steps[stop::compStrip] = { "Edit the comp",
        "Drag the edge of a block to adjust a join. Right-click a block to switch takes, "
        "loop the region or delete it. Gaps play silence after the first swipe.", self (compLane), nullptr };
    steps[stop::timeline] = { "Click to seek",
        "Click the ruler, backing, comp or a take. During preview the sound jumps to that point and keeps playing. "
        "Click outside a loop to leave it.", self (ruler), nullptr };
    steps[stop::preview] = { "Start and stop",
        "Stop Mixcraft first. Click inside the editor and press Space or use Play. Stop returns to your cue. "
        "If Mixcraft pauses audio processing, the bottom bar offers Windows preview output.", self (transport.previewButton), nullptr };
    steps[stop::loop] = { "Repeat a section",
        "Drag left or right on the ruler to set a loop. Press Space to hear it. Swipe different takes while it repeats. "
        "L toggles the loop. Clear Loop removes the range. Esc also exits solo.", self (ruler), nullptr };
    steps[stop::autoAlign] = { "Check timing",
        "MX9 lanes already follow the saved timeline. For loose files use Auto-Align. "
        "Nudge a take by 10 ms or hold Shift for 1 ms. Reset Offsets undoes manual shifts.", self (toolbar.resetOffsetsButton), nullptr };
    steps[stop::undo] = { "Undo and redo", "Ctrl+Z undoes an edit. Ctrl+Y restores it. "
        "Clear Comp removes the chosen phrases and keeps the takes.", self (toolbar.undoButton), nullptr };
    steps[stop::fit] = { "Fit the song",
        "Use Fit or F to see the full song. Roll the wheel over a waveform to zoom at the pointer. "
        "Hold Shift and scroll to pan.", self (fitButton), nullptr };
    steps[stop::navigate] = { "Find a join",
        "Left and Right move to edit boundaries. Home and End jump to song limits. "
        "Use the transport arrows to skip five seconds.", self (transport), nullptr };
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

    lessons.push_back ({ "Preview and loop", "Stop Mixcraft, then click inside the editor.",
        { "Click any waveform or ruler to seek. Space starts or stops.",
          "Drag on the ruler to set a repeating range. Hold Alt for a free selection.",
          "Press L to toggle the loop. Esc clears it and solo.",
          "Right-click a comp block and choose Loop this region." },
        "If the playhead stalls, choose Windows preview output in the bottom bar.", stop::loop });

    lessons.push_back ({ "Fix and tidy up",
                         "Nothing you do here can break your recordings. You can always change your mind.",
                         { "Pressed the wrong thing? Press Ctrl+Z to undo.",
                           "In the Comp strip, drag the line between two colours to move it.",
                           "Right-click a block in the Comp strip to change its take or delete it.",
                           "Turn up Crossfade to make the joins smoother." },
                         "Your original take files are never changed.",
                         stop::compStrip });

    lessons.push_back ({ "Timing and zoom", "Keep imported MX9 timing or adjust a take manually.",
        { "Use Fit or F to show the full song.", "Scroll to zoom. Shift + scroll pans.",
          "Press S for beat snapping. Hold Alt to bypass it.",
          "Use -10 or +10 to shift a lane. Hold Shift for 1 ms steps." },
        "Auto-Align is available for loose recordings.", stop::fit });

    lessons.push_back ({ "Send it back to Mixcraft",
                         "When your comp sounds great, send it back to your song.",
                         { "Click the orange Save to DAW button.",
                           "Go back to Mixcraft.",
                           "Vocal Comp Link shows that your comp is ready.",
                           "Tick Play comp in sync to hear it with the song, or drag it onto a track at the very start (0:00)." },
                         "Came in through Edit in external editor? Save to DAW writes over the earliest take's copy "
                         "(never the backing) - then close Vocal Comp so Mixcraft loads it again.",
                         stop::saveToDaw });

    lessons.push_back ({ "Keyboard shortcuts", "Click the timeline to focus Vocal Comp.",
        { "Space plays or stops. L toggles loop. Esc clears loop and solo.",
          "Home and End go to the limits. Left and Right jump to edits.",
          "1 to 9 change the take in the current block.",
          "Up and Down move your last swiped or clicked part to another take.",
          "Delete removes a block. Ctrl+Z undoes and Ctrl+Y redoes.",
          "F fits the song. S toggles snap. F1 opens Learn." }, {}, stop::navigate });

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
