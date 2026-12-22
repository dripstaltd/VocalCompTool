#include "LinkEditor.h"

// Guided tour + Learn lessons for Vocal Comp Link, written for a complete beginner.

namespace
{
    namespace stop
    {
        enum Stop
        {
            welcome, folder, list, backing, songStart, playhead, sessionName, open, dragBack, playInSync,
            muteInput, locateApp, helpAgain
        };
    }
}

void VocalCompLinkEditor::setUpHelp()
{
    auto self = [] (juce::Component& c) { return [&c]() -> juce::Component* { return &c; }; };

    std::vector<GuidedTour::Step> steps (stop::helpAgain + 1);

    steps[stop::welcome] = { "Hi! This is Vocal Comp Link",
                       "Link is a little helper that lives inside Mixcraft. It sends your singing takes to Vocal Comp, "
                       "and brings your finished singing back.\n\nPress Next (or the right arrow key) to look around.",
                       nullptr, nullptr };

    steps[stop::folder] = { "Where are your takes?",
                      "Click Choose Folder... and pick the folder where Mixcraft saves your singing recordings.",
                      self (chooseFolderButton), nullptr };

    steps[stop::list] = { "Tick your takes",
                    "Here are all the recordings in that folder. The newest ones are at the top.\n\n"
                    "Click each take you want to use. A tick means it's picked. Click again to un-pick it.",
                    self (takesList), nullptr };

    steps[stop::backing] = { "Pick the music",
                       "Click your music file (the song without singing) in the list, then press Set as Backing. "
                       "It gets a BACKING label.",
                       self (setBackingButton), nullptr };

    steps[stop::songStart] = { "When does the singing start?",
                         "Type the time in the song where your takes begin, like 0:12.5. "
                         "You can also type bar 9 to mean the start of bar 9.",
                         self (songStartEditor), nullptr };

    steps[stop::playhead] = { "The easy way",
                        "In Mixcraft, put the playhead (the line that moves when you play) at the start of your take clips. "
                        "Then click Use Playhead and Link fills in the time for you.",
                        self (usePlayheadButton), nullptr };

    steps[stop::sessionName] = { "Give it a name",
                           "Type a name for this singing part, like Lead Vocal or Harmony 1. Each name keeps its own comp.",
                           self (sessionNameEditor), nullptr };

    steps[stop::open] = { "Open Vocal Comp",
                    "Click this big orange button. Vocal Comp opens with your takes and music ready to go!",
                    self (openButton), nullptr };

    steps[stop::dragBack] = { "Bring it back",
                        "After you press Save to DAW in Vocal Comp, your finished singing shows up here.\n\n"
                        "Drag it from this box onto a Mixcraft track, right at the very start (0:00).",
                        self (dragSource), nullptr };

    steps[stop::playInSync] = { "Or just play it",
                          "Tick Play comp in sync and Link plays your finished singing along with the song. "
                          "No dragging needed!",
                          self (playCompToggle), nullptr };

    steps[stop::muteInput] = { "Quiet the old singing",
                         "If Link is on the track with your old takes, tick Mute track input so you only hear the new comp.",
                         self (replaceInputToggle), nullptr };

    steps[stop::locateApp] = { "Can't find Vocal Comp?",
                         "If this line is orange, open Vocal Comp once by itself, or click Locate Vocal Comp... and find it.",
                         self (locateAppButton), nullptr };

    steps[stop::helpAgain] = { "Need help again?",
                         "Click Guide to see this tour again, or Learn for easy lessons.\n\nHave fun singing!",
                         self (learnButton), nullptr };

    tour.setSteps (std::move (steps));

    std::vector<LearnPanel::Lesson> lessons;

    lessons.push_back ({ "What is Link?",
                         "Link is the bridge between Mixcraft and Vocal Comp.",
                         { "You record your singing in Mixcraft, a few times. Each try is a take.",
                           "Link lets you pick those takes without leaving Mixcraft.",
                           "It opens Vocal Comp, where you pick the best bits.",
                           "Then it brings your finished singing back into Mixcraft, in time with the song." },
                         {}, stop::welcome });

    lessons.push_back ({ "Set it up in Mixcraft",
                         "You only need to do this once per song.",
                         { "In Mixcraft, add a new, empty audio track.",
                           "Click the track's effects (FX) button and add Vocal Comp Link.",
                           "Open Link's window. That's this window!" },
                         "The first time, open Vocal Comp once by itself so Link knows where it is.",
                         -1 });

    lessons.push_back ({ "Pick your takes",
                         "Tell Link which recordings to send.",
                         { "Click Choose Folder... and pick the folder where Mixcraft saves your recordings.",
                           "Your recordings appear in the list, newest at the top.",
                           "Click each take you want. A tick means it's picked.",
                           "Click a ticked take again to un-pick it." },
                         "Type part of a name in the Filter box to find takes quickly.",
                         stop::folder });

    lessons.push_back ({ "Pick the music",
                         "The music helps you hear if the singing is in time.",
                         { "In Mixcraft, mute your singing tracks.",
                           "Save the song as a WAV file (Mixcraft calls this a mix down), starting from the very beginning.",
                           "Back in Link, click Refresh and find that file in the list.",
                           "Click it, then press Set as Backing." },
                         "The music file can be anywhere - use Choose... next to Backing to find it.",
                         stop::backing });

    lessons.push_back ({ "Tell it when the singing starts",
                         "Link needs to know where your takes sit in the song so everything lines up.",
                         { "In Mixcraft, click at the start of your take clips so the playhead sits there.",
                           "In Link, click Use Playhead.",
                           "Or type the time yourself, like 0:12.5, or bar 9." },
                         "If it's a little off, you can slide the music in Vocal Comp with -10 / +10.",
                         stop::playhead });

    lessons.push_back ({ "Open and comp",
                         "Now the fun part!",
                         { "Type a name for this part, like Lead Vocal.",
                           "Click the orange Open in Vocal Comp button.",
                           "Vocal Comp opens with your takes and music.",
                           "Pick the best bits (open Learn inside Vocal Comp if you need help)." },
                         "Open the same name again later and your picks are still there.",
                         stop::open });

    lessons.push_back ({ "Bring it back",
                         "Your finished singing comes back to Mixcraft in one of two ways.",
                         { "In Vocal Comp, click Save to DAW.",
                           "Look back here: the box says the comp is ready.",
                           "Way 1: tick Play comp in sync to hear it with the song.",
                           "Way 2: drag it from the box onto a track at the very start (0:00)." },
                         "Save to DAW again any time - Link picks up the newest version by itself.",
                         stop::dragBack });

    lessons.push_back ({ "Something went wrong?",
                         "Don't worry, these are easy to fix.",
                         { "\"Couldn't find Vocal Comp\" - open Vocal Comp once by itself, or click Locate Vocal Comp...",
                           "No takes in the list - check you chose the right folder, then click Refresh.",
                           "Recordings in folders inside that folder - tick Subfolders.",
                           "Finished singing is early or late - check the Takes start at time and try Use Playhead again." },
                         {}, stop::locateApp });

    learnPanel.setLessons (std::move (lessons));

    learnPanel.onShowMe = [this] (int step) { tour.start (step); };
    learnPanel.onStartTour = [this] { tour.start (0); };

    guideButton.setTooltip ("Step-by-step tour of this window");
    learnButton.setTooltip ("Easy lessons (F1)");
    guideButton.onClick = [this] { tour.start (0); };
    learnButton.onClick = [this] { learnPanel.open(); };
    guideButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accentBlue));
    learnButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff7a5aa6));

    for (auto* b : { &guideButton, &learnButton })
        addAndMakeVisible (b);

    addChildComponent (learnPanel);
    addChildComponent (tour);
}
