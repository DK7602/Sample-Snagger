// Grabber Audio Cloud: talking to the cloud.
//
// Connection: one request at a time to the server (cloud/server), blocking: call it off the message thread.
// Sync: what an app uses. Offline first: a change is kept on this computer at once (save) and sent when the cloud is
// there; what the other computers changed comes down (syncNow, or every few minutes with startBackground). Each app
// has its own copy: <app data>/Grabber Audio/Cloud/<app id>/sync.json. Two copies of one app (the standalone and a
// plug-in, or two plug-ins in Cubase) share it safely.
// startCloud / joinCloud / leaveCloud: turning it on with a new code, typing the code on another computer, and off.
#pragma once

namespace ga
{
    // One thing kept in the cloud: a song, a kit, a drop plan, a computer...
    struct Item
    {
        juce::String kind;                  // "ss.song", "gg.kit", "device"... (the server's KINDS)
        juce::String id;                    // letters, numbers, - _ . (up to 64)
        juce::String app;                   // from the kind ("ss"), filled in by the cloud
        juce::String name;                  // what the owner sees ("Back Roads")
        juce::String device;                // the computer that saved it last (its deviceId)
        juce::String data;                  // the app's own text (usually JSON); up to about 1.5 MB, bigger goes in a file
        int rev = 0;                        // the cloud's version of it (0: never in the cloud)
        juce::int64 seq = 0, modified = 0;
        bool deleted = false;

        juce::var toVar() const;
        static Item fromVar (const juce::var&);
        bool operator== (const Item&) const;
    };

    class Connection
    {
    public:
        Connection (const juce::String& serverUrl, const juce::String& code);
        explicit Connection (const CloudSettings&);

        struct Reply
        {
            bool ok = false;
            juce::String error;             // the server's ("conflict", "unknown-code"...), or "offline"
            juce::var json;
            int status = 0;
            bool offline() const            { return error == "offline"; }
        };

        Reply health();
        Reply create();
        Reply join();
        Reply usage();
        Reply forget();
        Reply changes (juce::int64 since, const juce::StringArray& apps);       // json: items, seq, more
        Reply put (const Item&, const juce::StringArray& blobs = {});          // json: rev, seq (or item, on conflict)
        Reply hasBlobs (const juce::StringArray& hashes);                       // json: have
        Reply putBlob (const juce::MemoryBlock&);                               // json: size, existed
        Reply putBlob (const juce::File&);
        Reply getBlob (const juce::String& hash, const juce::File& destination);   // checks what came is what was asked
        Reply deleteBlob (const juce::String& hash);

        static juce::String hashOf (const juce::MemoryBlock&);                  // SHA-256, hex (what the cloud calls a file)
        static juce::String hashOf (const juce::File&);

        int timeoutMs = 20000;

    private:
        juce::String server, code;
        Reply post (const juce::String& path, const juce::var& body);
        Reply postBytes (const juce::String& path, const juce::MemoryBlock&, const juce::String& extraHeaders, juce::OutputStream* bodyOut);
    };

    class Sync : private juce::Thread
    {
    public:
        // appId: the app this copy is for ("gg"). apps: whose things to keep here (its own, and any it reads: Koolaid
        // Man also reads Song Savant's songs: { "km", "ss" }). The computers ("device") always come.
        Sync (const juce::String& appId, const juce::StringArray& apps);
        ~Sync() override;

        // ---- the copy on this computer (it works with the cloud off, or offline)
        std::vector<Item> items (const juce::String& kind) const;             // the latest, yours not yet sent included
        std::optional<Item> item (const juce::String& kind, const juce::String& id) const;
        // A change: kept at once, sent when the cloud is there. `files`: files it uses (its data names them by
        // hashOf), uploaded first. lastWriteWins: no asking on a clash (a computer's own description, a list remade).
        void save (const juce::String& kind, const juce::String& id, const juce::String& name, const juce::String& data,
                   const juce::Array<juce::File>& files = {}, bool lastWriteWins = false);
        void remove (const juce::String& kind, const juce::String& id);
        int waiting() const;                                                    // changes not sent yet

        // ---- saved on two computers before they caught up: the owner picks
        struct Clash { Item mine, theirs; };
        std::vector<Clash> clashes() const;
        enum class Keep { mine, theirs, both };
        void resolve (const juce::String& kind, const juce::String& id, Keep, const juce::String& idForMine = {});

        // ---- files (audio, packed kits, big lists)
        bool fetchFile (const juce::String& hash, const juce::File& destination);

        // ---- running
        // send, then fetch; false when off, offline or refused. One at a time on this computer: when another copy of
        // the app (the plug-in in Cubase while the app is open) is syncing this app's copy, it waits for it.
        bool syncNow();
        void syncSoon();                                // wakes the background sync (after a save it does by itself)
        void startBackground (int everyMs = 180000);    // syncNow now and then, and soon after a save
        void stopBackground();
        std::function<void()> onChanged;                // something came down or a clash appeared (on the sync thread)
        juce::String lastError() const;
        juce::int64 lastSynced() const;                 // ms since 1970 (0: never)

        // ---- this computer's own item ("device"): its name, home or away, its apps and drives
        void describeThisComputer();

        juce::File folder() const;

    private:
        juce::String appId;
        juce::StringArray apps;
        mutable juce::CriticalSection lock;
        juce::String error;
        juce::int64 synced = 0;
        juce::WaitableEvent wake;
        int interval = 180000;

        void run() override;
        juce::File stateFile() const;
        juce::var load() const;                         // (under the app's lock between processes)
        void store (const juce::var&) const;
        template <typename Fn> void change (Fn&&);      // load, change, store, under both locks
        bool push (const CloudSettings&);
        bool pull (const CloudSettings&);
        void setError (const juce::String&);
    };

    // ---- turning the cloud on and off (any app; the others on this computer follow)
    // A new cloud: makes a code, creates the account, saves the settings. Show the owner showCode (code).
    Connection::Reply startCloud (Role, juce::String& codeOut);
    // The code typed on another computer
    Connection::Reply joinCloud (const juce::String& typedCode, Role);
    // Off on this computer (the cloud keeps everything; the other computers carry on)
    void leaveCloud();
}
