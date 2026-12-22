#include <juce_core/system/juce_TargetPlatform.h>

#if JucePlugin_Build_Standalone

#include <juce_audio_plugin_client/detail/juce_CheckSettingMacros.h>
#include <juce_audio_plugin_client/detail/juce_IncludeSystemHeaders.h>
#include <juce_audio_plugin_client/detail/juce_IncludeModuleHeaders.h>
#include <juce_audio_plugin_client/detail/juce_PluginUtilities.h>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "PluginProcessor.h"
#include "MixcraftBridge.h"

//==============================================================================
/**
    Custom standalone host so Mixcraft can use Vocal Comp as its
    "Edit in external editor" application.

    Mixcraft launches:  Vocal Comp.exe "C:\\path\\to\\take.wav"
    Multiple takes accumulate in one window (single-instance).
*/
class VocalCompStandaloneApp final : public juce::JUCEApplication
{
public:
    VocalCompStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = juce::CharPointer_UTF8 (JucePlugin_Name);
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        options.folderName          = {};
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override    { return juce::CharPointer_UTF8 (JucePlugin_Name); }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }

    bool moreThanOneInstanceAllowed() override { return false; }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        importCommandLineFiles (commandLine);
        raiseMainWindow();
    }

    juce::StandaloneFilterWindow* createWindow()
    {
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
            return nullptr;

        return new juce::StandaloneFilterWindow (
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel()
                .findColour (juce::ResizableWindow::backgroundColourId),
            createPluginHolder());
    }

    std::unique_ptr<juce::StandalonePluginHolder> createPluginHolder()
    {
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig;
        return std::make_unique<juce::StandalonePluginHolder> (
            appProperties.getUserSettings(),
            false,
            juce::String{},
            nullptr,
            channelConfig,
            false);
    }

    void initialise (const juce::String& commandLine) override
    {
        CompSession::registerAppLocation (juce::File::getSpecialLocation (juce::File::currentExecutableFile));
        mainWindow.reset (createWindow());

        if (mainWindow != nullptr)
            mainWindow->setVisible (true);

        juce::MessageManager::callAsync ([this, commandLine]
        {
            importCommandLineFiles (commandLine);
            raiseMainWindow();
        });
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr && mainWindow->pluginHolder != nullptr)
        {
            if (auto* proc = dynamic_cast<VocalCompAudioProcessor*> (mainWindow->getAudioProcessor()))
                proc->persistSession();

            mainWindow->pluginHolder->savePluginState();
        }

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay (100, []
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

private:
    void raiseMainWindow()
    {
        if (mainWindow == nullptr)
            return;

        mainWindow->setVisible (true);
        mainWindow->toFront (true);

       #if JUCE_WINDOWS
        if (auto* peer = mainWindow->getPeer())
            peer->toFront (true);
       #endif
    }

    void importCommandLineFiles (const juce::String& commandLine)
    {
        if (mainWindow == nullptr)
            return;

        auto* proc = dynamic_cast<VocalCompAudioProcessor*> (mainWindow->getAudioProcessor());

        if (proc == nullptr)
            return;

        // Launched by the Vocal Comp Link plug-in
        const auto session = MixcraftBridge::sessionFromCommandLine (commandLine);

        if (session.existsAsFile())
        {
            if (! proc->openSession (session))
                juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon, "Vocal Comp",
                                                        "Could not open session:\n" + session.getFullPathName());
            return;
        }

        // Launched by Mixcraft's "Edit in external editor"
        auto files = MixcraftBridge::audioFilesFromCommandLine (commandLine);

        if (files.isEmpty())
            files = MixcraftBridge::audioFilesFromCommandLine (
                juce::JUCEApplication::getCommandLineParameters());

        if (! files.isEmpty())
            proc->importExternalEditorFiles (files);
    }

    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
};

//==============================================================================
juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new VocalCompStandaloneApp();
}

#endif // JucePlugin_Build_Standalone
