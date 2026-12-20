// Grabber Audio Cloud: the settings every Grabber Audio app on this computer shares.
//
// Turning the cloud on in one app turns it on for all of them on that computer: the sync code, this computer's id
// and name, and whether it is the home computer (with the sounds) or away (a laptop) live in one file:
//   <app data>/Grabber Audio/Cloud/settings.json
// (<app data>: %APPDATA% on Windows, ~/Library/Application Support on a Mac, ~/.config on Linux).
#pragma once

namespace ga
{
    // home: this computer has the sounds (it puts the lists of them in the cloud). away: a laptop (it uses them).
    enum class Role { unset, home, away };
    juce::String roleName (Role);                     // "home", "away", ""
    Role roleFromName (const juce::String&);

    struct CloudSettings
    {
        juce::String serverUrl;                       // empty: defaultServerUrl()
        juce::String code;                            // the sync code (20 letters and numbers); empty: the cloud is off
        juce::String deviceId;                        // this computer, made once
        juce::String deviceName;                      // "DESKTOP-4F2" or what the owner calls it ("Home PC")
        Role role = Role::unset;

        bool isOn() const                             { return code.isNotEmpty(); }
        juce::String server() const;                  // serverUrl, or the default
    };

    // <app data>/Grabber Audio: the folder the apps share (settings, the installed list, each app's sync copy)
    juce::File sharedFolder();
    void setSharedFolderForTests (const juce::File&);  // (an empty file: the real one again)
    // (or the environment variable GRABBER_AUDIO_TEST_FOLDER, which programs a test runner starts inherit)

    // Always has a deviceId (made and saved the first time) and a name
    CloudSettings loadSettings();
    bool saveSettings (const CloudSettings&);

    juce::String defaultServerUrl();
    juce::String newSyncCode();                       // 20 characters from the code alphabet (no 0, O, 1, I)
    juce::String normaliseCode (const juce::String&); // "abcd-efgh ..." -> "ABCDEFGH...", or "" when it can't be a code
    juce::String showCode (const juce::String&);      // "ABCD-EFGH-JKLM-NPQR-STUV", easier to read and type
}
