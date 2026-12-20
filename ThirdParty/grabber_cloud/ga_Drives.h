// Grabber Audio Cloud: sounds found by their drive, not its letter.
//
// Windows can give the same drive (the owner's SanDisk) a different letter on another computer, or on the same one
// another day (E: at home, D: on the laptop). So a sound's place is kept in a "portable" form:
//   vol|<drive id>|<drive label>|Samples/Kick 01.wav    on an external or second drive (the id: its serial number)
//   home|Documents/Groove Grabber/Kits/Dusty.ggkit     in the user's own folders
//   C:\Some\Other\Place\Kick.wav                       anywhere else: as it is
// and turned back into a file on whatever computer, whatever letter: fromPortable(). A drive that isn't plugged in
// is "not connected", never "missing": apps keep its sounds and their marks, and don't rescan.
#pragma once

namespace ga
{
    struct Volume
    {
        juce::String id;                    // Windows: the volume serial number ("1A2B-3C4D"); elsewhere "name:<label>"
        juce::String label;                 // "SanDisk Extreme" (what the owner sees)
        juce::File root;                    // E:\ (or /Volumes/SanDisk Extreme)
        bool system = false;                // the drive Windows (and the user's folders) are on
        bool removable = false;             // a USB drive or card
    };

    // The drives this computer has right now
    std::vector<Volume> volumes();
    void setVolumesForTests (std::function<std::vector<Volume>()>);   // (nullptr: the real ones again)
    void setHomeForTests (const juce::File&);                          // (empty: the real home folder again)

    juce::String toPortable (const juce::File&);
    bool isPortable (const juce::String& stored);

    struct Found
    {
        juce::File file;                    // where it is on this computer (empty when its drive isn't connected)
        bool connected = true;              // false: its drive isn't plugged in here (or not found)
        juce::String volumeLabel;           // the drive's name, to say "plug in SanDisk Extreme"
    };
    Found fromPortable (const juce::String& stored);

    // An old full path (from before the drive rule) in the portable form, when its drive is known; otherwise as it is.
    // Apps run their saved paths through this once (an old library cache moves over without a rescan).
    juce::String upgradePath (const juce::String& stored);

    juce::String volumeIdOf (const juce::String& stored);   // "" for home or plain paths
}
