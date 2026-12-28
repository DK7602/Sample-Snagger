// Sample Snagger - the Grabber Audio Cloud (working away from home). No UI: the CLOUD panel (ui/CloudPanel) shows it.
//
// SEND HOME (on the laptop, "away"): a snag, a chop or a stem goes up to the owner's own cloud as a FLAC file (a blob)
// plus a small "snag.sample" item (its name, tempo, key, tags). The home computer's Sample Snagger downloads each new
// one into its library, under "Sent from the laptop", and marks it received; the laptop then offers to clear the cloud
// copy (CLEAR CLOUD COPIES). Nothing about the cloud happens until it's turned on (ga::loadSettings().isOn(), shared by
// every Grabber Audio app on the computer); it works offline and catches up.
#pragma once

#include "AudioData.h"
#include "Settings.h"
#include <grabber_cloud/grabber_cloud.h>
#include <juce_events/juce_events.h>

namespace snag::cloud
{
    inline constexpr const char* snagKind = "snag.sample";
    inline constexpr const char* sentFolderName = "Sent from the laptop";

    // What goes with the audio (shown at home, and in the file's name)
    struct SnagInfo
    {
        juce::String name;                  // "Funky Drummer - chop 3"
        juce::String what = "sample";       // "sample", "selection", "chop", "stem"
        double bpm = 0.0;                   // 0: not known
        juce::String key;                   // "Am" (empty: not known)
        juce::StringArray tags;             // "Download", "vocals"...
    };

    // A snag in the cloud, as both computers see it
    struct Snag
    {
        juce::String id, name, what, key, hash, fromComputer, receivedBy, receivedAs;
        double bpm = 0.0, seconds = 0.0;
        juce::int64 bytes = 0, sent = 0, receivedAt = 0;
        juce::StringArray tags;
        bool received = false;
        bool uploaded = false;              // in the cloud (false: waiting to go up)
        bool fromHere = false;              // sent from this computer

        static Snag fromItem (const ga::Item&, const juce::String& thisDevice);
        juce::String toData() const;        // the item's JSON
    };

    // The audio as FLAC (smaller than WAV, lossless). 24-bit, or 16-bit when asked.
    bool writeFlac (const AudioData&, const juce::File& dest, int bitDepth = 24);

    // The biggest file the cloud takes (it says 100 MB; a little room for safety)
    inline constexpr juce::int64 maxSnagBytes = 95 * 1024 * 1024;

    //==============================================================================
    // One per program (in SharedServices): the plug-in and the app share the computer's copy safely.
    class Link
    {
    public:
        explicit Link (Settings&);
        ~Link();

        static bool isOn()                  { return ga::loadSettings().isOn(); }
        static bool isHome()                { const auto s = ga::loadSettings(); return s.isOn() && s.role == ga::Role::home; }
        static bool isAway()                { const auto s = ga::loadSettings(); return s.isOn() && s.role == ga::Role::away; }

        void start();                       // when the cloud is on: syncs now and every few minutes (more than once is fine)

        // Turning it on and off (they talk to the cloud: call them off the message thread). "" or what went wrong.
        juce::String turnOn (ga::Role, juce::String& codeOut);
        juce::String join (const juce::String& typedCode, ga::Role);
        void turnOff();                     // this computer only: the cloud keeps everything
        void setRole (ga::Role);

        // ---- the laptop: SEND HOME (any thread: it writes the FLAC). "" when it's on its way, or what went wrong.
        juce::String sendHome (const AudioData&, const SnagInfo&);
        std::vector<Snag> sentFromHere() const;          // newest first
        int waitingToGoUp() const;                        // sent here, not in the cloud yet
        int readyToClear() const;                         // at home now: their cloud copies can go
        // Clears the cloud copies of the snags the home computer has (the files at home stay). How many.
        int clearReceived();

        // ---- the home computer: downloads the new ones (the sync thread does this by itself after each sync)
        int receiveNew();                                 // how many arrived
        juce::File sentFolder() const;                    // <library>/Sent from the laptop
        int receivedCount() const;                        // since this computer joined

        // ---- how it's going (for the panel)
        void syncNow()                      { start(); }       // (starts the background sync if it isn't running yet)
        juce::String lastError() const      { return sync.lastError(); }
        juce::int64 lastSynced() const      { return sync.lastSynced(); }
        int waiting() const                 { return sync.waiting(); }
        std::vector<ga::Item> computers() const   { return sync.items ("device"); }

        // Something changed (a sync, snags arrived, sent ones reached home): on the message thread
        struct Listener
        {
            virtual ~Listener() = default;
            virtual void cloudChanged() {}
            virtual void snagsArrived (const juce::Array<juce::File>&) {}   // the home computer: new files in the library
        };
        void addListener (Listener* l)      { listeners.add (l); }
        void removeListener (Listener* l)   { listeners.remove (l); }

        ga::Sync sync { "snag", { "snag" } };

    private:
        Settings& settings;
        juce::ListenerList<Listener> listeners;
        juce::CriticalSection receiveLock;
        bool started = false;

        juce::File outgoingFolder() const   { return sync.folder().getChildFile ("Outgoing"); }
        juce::File receivedFile() const     { return sync.folder().getChildFile ("received.json"); }
        juce::File clearFile() const        { return sync.folder().getChildFile ("to-clear.json"); }
        juce::var loadJson (const juce::File&) const;
        void storeJson (const juce::File&, const juce::var&) const;
        void deleteClearedFiles();          // the cloud copies asked to go (best effort; the cloud also tidies after 30 days)
        void tidyOutgoing() const;          // FLACs that reached the cloud
        void changedOnSyncThread();
        JUCE_DECLARE_WEAK_REFERENCEABLE (Link)
        JUCE_DECLARE_NON_COPYABLE (Link)
    };
}
