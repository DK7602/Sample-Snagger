// Grabber Audio Cloud: which Grabber Audio apps are on this computer ("only what you have").
//
// Every app (the standalone and the plug-in) calls markInstalled() when it starts. Apps offer a feature that
// involves another app (Koolaid Man's "Sync to Song Savant", Song Savant's Groove Grabber options...) only when
// isInstalled() says that app is here. The list: <app data>/Grabber Audio/Installed/<app id>.json
#pragma once

namespace ga
{
    // The apps' ids (the same ones the cloud's kinds start with: "ss.song", "gg.kit"...)
    namespace apps
    {
        inline constexpr const char* songSavant = "ss";
        inline constexpr const char* grooveGrabber = "gg";
        inline constexpr const char* koolaidMan = "km";
        inline constexpr const char* sampleSnagger = "snag";
        inline constexpr const char* keyCompass = "kc";
    }
    juce::StringArray allAppIds();
    juce::String appName (const juce::String& appId);          // "ss" -> "Song Savant"

    enum class Format { standalone, vst3, au, lv2, android };
    juce::String formatName (Format);

    struct InstalledApp
    {
        struct Copy
        {
            Format format = Format::standalone;
            juce::File file;                                    // the app, or the plug-in's file or folder
            juce::String version;
            juce::int64 lastRun = 0;                            // ms since 1970
        };
        juce::String id, version;                               // version: the newest copy's
        std::vector<Copy> copies;
        bool present() const;                                   // a copy whose file is still there
    };

    // "I'm here": call when the app or plug-in starts (cheap; writes only when something changed or a day passed)
    void markInstalled (const juce::String& appId, const juce::String& version, Format, const juce::File& binary);

    std::optional<InstalledApp> findInstalled (const juce::String& appId);
    bool isInstalled (const juce::String& appId);               // (an app that was uninstalled: false)
    juce::StringArray installedApps();                          // ids, in allAppIds() order
}
