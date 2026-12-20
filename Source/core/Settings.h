#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace snag
{

//==============================================================================
namespace paths
{
    /** ~/Library/Application Support/Sample Snagger, %APPDATA%\Sample Snagger, ~/.config/Sample Snagger */
    juce::File appDataDir();
    juce::File toolsDir();
    juce::File sessionsDir();
    juce::File tempDir();          // downloads, conversions, drag exports
    juce::File dragExportDir();
    juce::File webDataDir();
    juce::File defaultLibraryDir(); // ~/Documents/Sample Snagger/Samples

    /** Returns a unique, filesystem-safe version of a name. */
    juce::String safeFileName (const juce::String& name, int maxLen = 80);
}

//==============================================================================
/** App-wide settings, shared by every plug-in instance (use via juce::SharedResourcePointer). */
class Settings
{
public:
    Settings();
    ~Settings();

    /** The sample library. Kept by its drive, not the drive letter (ga::toPortable), so a library on the SanDisk is
        found whatever letter Windows gives it; when that drive isn't plugged in, the default library is used. */
    juce::File getLibraryDir() const;
    void setLibraryDir (const juce::File&);

    /** "Save snags to a drive": SAVE (and SAVE ALL STEMS) write into a folder on a drive (the SanDisk) instead of the
        library while that drive is plugged in, so nothing needs to travel. */
    struct DriveFolder
    {
        juce::File folder;          // where it is on this computer (empty: not plugged in, or none chosen)
        juce::String label;         // the drive's name ("SanDisk Extreme")
        bool chosen = false, connected = false;
    };
    bool getSaveToDrive() const;
    void setSaveToDrive (bool);
    DriveFolder getDriveFolder() const;
    void setDriveFolder (const juce::File&);
    /** Where SAVE writes: the drive folder when that's on and plugged in, else the library. */
    juce::File getSaveDir() const;

    juce::String getCookiesBrowser() const;        // "", "chrome", "firefox", "safari", "edge", "brave"
    void setCookiesBrowser (const juce::String&);

    int  getExportBitDepth() const;                 // 16, 24, 32 (float)
    void setExportBitDepth (int);

    juce::String getToolOverride (const juce::String& toolName) const;
    void setToolOverride (const juce::String& toolName, const juce::String& path);

    juce::String getString (const juce::String& key, const juce::String& def = {}) const;
    void setString (const juce::String& key, const juce::String& value);

    juce::PropertiesFile& getProps() { return *props; }

private:
    std::unique_ptr<juce::PropertiesFile> props;
    juce::InterProcessLock lock { "SampleSnaggerSettings" };
};

} // namespace snag
