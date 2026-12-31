#include "View.h"

namespace poljin::app {

class App final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return false; } // two would fight for the same guitar
    void anotherInstanceStarted (const juce::String&) override { if (window_ != nullptr) { window_->setMinimised (false); window_->toFront (true); } }

    void initialise (const juce::String&) override
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Poljin";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        o.folderName = "~/.config/Poljin";
       #else
        o.folderName = "Poljin";
       #endif
        kept_.setStorageParameters (o);
        session_ = std::make_unique<Session> (*kept_.getUserSettings());
        window_ = std::make_unique<AppWindow> (*session_);
        window_->setVisible (true);
        window_->view().grabKeyboardFocus();
    }

    void shutdown() override
    {
        window_ = nullptr;
        session_ = nullptr; // writes everything down
        kept_.closeFiles();
    }

    void systemRequestedQuit() override
    {
        // An open menu or question goes first, or it would outlive the window.
        if (auto* modal = juce::ModalComponentManager::getInstance(); modal->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto* app = getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    juce::ApplicationProperties kept_;
    std::unique_ptr<Session> session_;
    std::unique_ptr<AppWindow> window_;
};

} // namespace poljin::app

JUCE_CREATE_APPLICATION_DEFINE (poljin::app::App)
