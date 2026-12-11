// L'applicazione Standalone di Volta.
// È quella standard di JUCE con due differenze pensate per la chitarra:
//  - al primo avvio l'ingresso audio NON è silenziato (JUCE lo silenzia per evitare fischi con le casse del computer);
//  - la finestra usa i colori di Volta.
#include <memory>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
class VoltaStandaloneApp final : public juce::JUCEApplication
{
public:
    VoltaStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = "Volta";
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        appProperties.setStorageParameters (options);

        // Primo avvio: ingresso chitarra attivo
        if (auto* settings = appProperties.getUserSettings(); ! settings->containsKey ("shouldMuteInput"))
            settings->setValue ("shouldMuteInput", false);
    }

    const juce::String getApplicationName() override           { return "Volta"; }
    const juce::String getApplicationVersion() override        { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override                 { return false; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override
    {
        auto holder = std::make_unique<juce::StandalonePluginHolder> (appProperties.getUserSettings(), false, juce::String{},
                                                                      nullptr, juce::Array<juce::StandalonePluginHolder::PluginInOuts>{},
                                                                      false);
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
        {
            pluginHolder = std::move (holder);
            return;
        }
        mainWindow = std::make_unique<juce::StandaloneFilterWindow> ("Volta", juce::Colour (0xff0c0d10), std::move (holder));
        mainWindow->setVisible (true);
    }

    void shutdown() override
    {
        pluginHolder = nullptr;
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (pluginHolder != nullptr) pluginHolder->savePluginState();
        if (mainWindow != nullptr)   mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
    std::unique_ptr<juce::StandalonePluginHolder> pluginHolder;
};
} // namespace

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new VoltaStandaloneApp(); }

#endif
