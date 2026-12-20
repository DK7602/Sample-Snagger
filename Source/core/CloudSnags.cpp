#include "CloudSnags.h"
#include "AudioFileIO.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace snag::cloud
{
    //==============================================================================
    // a snag in the cloud

    Snag Snag::fromItem (const ga::Item& item, const juce::String& thisDevice)
    {
        Snag s;
        const auto d = juce::JSON::parse (item.data);
        s.id = item.id;
        s.name = item.name;
        s.what = d.getProperty ("what", "sample").toString();
        s.key = d.getProperty ("key", {}).toString();
        s.hash = d.getProperty ("file", {}).toString();
        s.fromComputer = d.getProperty ("fromComputer", {}).toString();
        s.receivedBy = d.getProperty ("receivedBy", {}).toString();
        s.receivedAs = d.getProperty ("receivedAs", {}).toString();
        s.bpm = (double) d.getProperty ("bpm", 0.0);
        s.seconds = (double) d.getProperty ("seconds", 0.0);
        s.bytes = (juce::int64) d.getProperty ("bytes", 0);
        s.sent = (juce::int64) d.getProperty ("sent", 0);
        s.receivedAt = (juce::int64) d.getProperty ("receivedAt", 0);
        s.received = (bool) d.getProperty ("received", false);
        if (auto* t = d.getProperty ("tags", {}).getArray())
            for (auto& v : *t) s.tags.add (v.toString());
        s.fromHere = thisDevice.isNotEmpty() && d.getProperty ("fromDevice", {}).toString() == thisDevice;
        s.uploaded = item.rev > 0;
        return s;
    }

    juce::String Snag::toData() const
    {
        // (the device id rides along so the laptop knows its own; it isn't the sync code)
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("file", hash);
        o->setProperty ("format", "flac");
        o->setProperty ("what", what);
        o->setProperty ("bpm", bpm);
        o->setProperty ("key", key);
        juce::Array<juce::var> t;
        for (auto& tag : tags) t.add (tag);
        o->setProperty ("tags", t);
        o->setProperty ("seconds", seconds);
        o->setProperty ("bytes", bytes);
        o->setProperty ("sent", sent);
        o->setProperty ("fromComputer", fromComputer);
        o->setProperty ("received", received);
        o->setProperty ("receivedBy", receivedBy);
        o->setProperty ("receivedAs", receivedAs);
        o->setProperty ("receivedAt", receivedAt);
        return juce::JSON::toString (juce::var (o.get()), true);
    }

    bool writeFlac (const AudioData& audio, const juce::File& dest, int bitDepth)
    {
        juce::FlacAudioFormat flac;
        if (audio.getNumSamples() <= 0 || audio.getNumChannels() <= 0) return false;
        bitDepth = bitDepth <= 16 ? 16 : 24;
        dest.getParentDirectory().createDirectory();
        dest.deleteFile();
        std::unique_ptr<juce::OutputStream> out (dest.createOutputStream());
        if (out == nullptr) return false;
        const auto channels = juce::jmin (audio.getNumChannels(), 8);
        auto options = juce::AudioFormatWriterOptions{}.withSampleRate (audio.sampleRate)
                                                         .withNumChannels (channels)
                                                         .withBitsPerSample (bitDepth)
                                                         .withQualityOptionIndex (5);
        auto writer = flac.createWriterFor (out, options);
        if (writer == nullptr) { dest.deleteFile(); return false; }
        const bool ok = writer->writeFromAudioSampleBuffer (audio.buffer, 0, audio.getNumSamples());
        writer.reset();
        if (! ok) dest.deleteFile();
        return ok;
    }

    //==============================================================================
    // the link

    Link::Link (Settings& s) : settings (s)
    {
        sync.onChanged = [this] { changedOnSyncThread(); };
    }

    Link::~Link()
    {
        sync.onChanged = nullptr;
        sync.stopBackground();
    }

    void Link::start()
    {
        if (! isOn()) return;
        if (! started)
        {
            started = true;
            sync.describeThisComputer();
        }
        sync.startBackground();
        sync.syncSoon();
        // snags that came down earlier but couldn't be fetched then (offline): try again now
        if (isHome())
        {
            juce::WeakReference<Link> self (this);
            juce::Thread::launch ([self] { if (auto* l = self.get()) l->receiveNew(); });
        }
    }

    namespace
    {
        juce::String plainError (const ga::Connection::Reply& r)
        {
            if (r.ok) return {};
            if (r.offline()) return "Couldn't reach the cloud. Check the internet connection and try again.";
            if (r.error == "unknown-code" || r.error == "bad-code") return "That code isn't right. Check it on your other computer (CLOUD > SHOW MY CODE).";
            return "The cloud said: " + r.error;
        }
    }

    juce::String Link::turnOn (ga::Role role, juce::String& codeOut)
    {
        const auto r = ga::startCloud (role, codeOut);
        if (r.ok) { started = false; start(); }
        return plainError (r);
    }

    juce::String Link::join (const juce::String& typedCode, ga::Role role)
    {
        const auto r = ga::joinCloud (typedCode, role);
        if (r.ok) { started = false; start(); }
        return plainError (r);
    }

    void Link::turnOff()
    {
        sync.stopBackground();
        ga::leaveCloud();
        started = false;
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    void Link::setRole (ga::Role role)
    {
        auto s = ga::loadSettings();
        if (s.role == role) return;
        s.role = role;
        ga::saveSettings (s);
        sync.describeThisComputer();
        if (role == ga::Role::home) sync.syncSoon();     // (anything already waiting comes down)
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    juce::var Link::loadJson (const juce::File& f) const
    {
        auto v = juce::JSON::parse (f);
        return v.isObject() ? v : juce::var (new juce::DynamicObject());
    }

    void Link::storeJson (const juce::File& f, const juce::var& v) const
    {
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::JSON::toString (v, true));
    }

    //==============================================================================
    // the laptop

    juce::String Link::sendHome (const AudioData& audio, const SnagInfo& info)
    {
        const auto s = ga::loadSettings();
        if (! s.isOn()) return "Turn the cloud on first (the cloud button at the top).";
        if (audio.getNumSamples() <= 0) return "There's no sound to send.";

        // the FLAC waits in the cloud's folder until it has gone up
        const auto folder = outgoingFolder();
        folder.createDirectory();
        const auto temp = folder.getChildFile ("sending-" + juce::Uuid().toString() + ".flac");
        if (! writeFlac (audio, temp)) { temp.deleteFile(); return "Couldn't make the file to send."; }
        const auto bytes = temp.getSize();
        if (bytes > maxSnagBytes)
        {
            temp.deleteFile();
            return "That's too long to send home (over 100 MB). Trim it or send a part of it.";
        }
        const auto hash = ga::Connection::hashOf (temp);
        const auto file = folder.getChildFile (hash + ".flac");
        if (file.existsAsFile()) temp.deleteFile();
        else if (! temp.moveFileTo (file)) { temp.deleteFile(); return "Couldn't make the file to send."; }

        Snag snag;
        snag.id = "snag-" + hash.substring (0, 40);           // the same sound sent twice is one snag
        snag.name = info.name.trim().isNotEmpty() ? info.name.trim().substring (0, 120) : juce::String ("Snag");
        snag.what = info.what;
        snag.bpm = info.bpm;
        snag.key = info.key;
        snag.tags = info.tags;
        snag.hash = hash;
        snag.seconds = audio.lengthSeconds();
        snag.bytes = bytes;
        snag.sent = juce::Time::currentTimeMillis();
        snag.fromComputer = s.deviceName;
        auto data = juce::JSON::parse (snag.toData());
        data.getDynamicObject()->setProperty ("fromDevice", s.deviceId);
        sync.save (snagKind, snag.id, snag.name, juce::JSON::toString (data, true), { file });
        return {};
    }

    std::vector<Snag> Link::sentFromHere() const
    {
        const auto me = ga::loadSettings().deviceId;
        std::vector<Snag> out;
        for (auto& item : sync.items (snagKind))
        {
            auto s = Snag::fromItem (item, me);
            if (s.fromHere) out.push_back (s);
        }
        std::sort (out.begin(), out.end(), [] (const Snag& a, const Snag& b) { return a.sent > b.sent; });
        return out;
    }

    int Link::waitingToGoUp() const
    {
        int n = 0;
        for (auto& s : sentFromHere()) if (! s.uploaded && ! s.received) ++n;
        return n;
    }

    int Link::readyToClear() const
    {
        int n = 0;
        for (auto& s : sentFromHere()) if (s.received) ++n;
        return n;
    }

    int Link::clearReceived()
    {
        int n = 0;
        auto pending = loadJson (clearFile());
        auto* o = pending.getDynamicObject();
        for (auto& s : sentFromHere())
        {
            if (! s.received) continue;
            sync.remove (snagKind, s.id);
            o->setProperty (s.hash, true);
            outgoingFolder().getChildFile (s.hash + ".flac").deleteFile();
            ++n;
        }
        if (n > 0)
        {
            storeJson (clearFile(), pending);
            // the item goes first (its removal is sent with the next sync), then the file; off the message thread
            juce::WeakReference<Link> self (this);
            juce::Thread::launch ([self]
            {
                if (auto* l = self.get()) { l->sync.syncNow(); l->deleteClearedFiles(); }
            });
            listeners.call ([] (Listener& l) { l.cloudChanged(); });
        }
        return n;
    }

    void Link::deleteClearedFiles()
    {
        const auto s = ga::loadSettings();
        if (! s.isOn()) return;
        auto pending = loadJson (clearFile());
        auto* o = pending.getDynamicObject();
        if (o == nullptr || o->getProperties().isEmpty()) return;
        ga::Connection c (s);
        juce::StringArray done;
        for (auto& p : o->getProperties())
        {
            const auto r = c.deleteBlob (p.name.toString());
            if (r.offline() || r.error == "server-error") break;   // (tried again next time)
            done.add (p.name.toString());                         // gone, or the cloud won't (it tidies after 30 days)
        }
        // (re-read: another copy of the app may have added some meanwhile)
        auto now = loadJson (clearFile());
        for (auto& h : done) now.getDynamicObject()->removeProperty (h);
        storeJson (clearFile(), now);
    }

    void Link::tidyOutgoing() const
    {
        const auto folder = outgoingFolder();
        if (! folder.isDirectory()) return;
        juce::StringArray keep;
        for (auto& s : sentFromHere()) if (! s.uploaded) keep.add (s.hash);
        for (auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.flac"))
        {
            if (f.getFileName().startsWith ("sending-"))
            {
                if (f.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::hours (1)) f.deleteFile();
                continue;
            }
            if (! keep.contains (f.getFileNameWithoutExtension())) f.deleteFile();
        }
    }

    //==============================================================================
    // the home computer

    juce::File Link::sentFolder() const
    {
        return settings.getLibraryDir().getChildFile (sentFolderName);
    }

    int Link::receivedCount() const
    {
        const juce::ScopedLock sl (receiveLock);
        const auto received = loadJson (receivedFile());       // (kept: the object lives inside it)
        if (auto* o = received.getDynamicObject()) return o->getProperties().size();
        return 0;
    }

    int Link::receiveNew()
    {
        if (! isHome()) return 0;
        const juce::ScopedLock sl (receiveLock);
        // (the app and the plug-in, or two plug-ins, open at once: one of them downloads each snag)
        juce::InterProcessLock between ("SampleSnaggerReceive");
        const juce::InterProcessLock::ScopedLockType hold (between);
        const auto me = ga::loadSettings();
        auto received = loadJson (receivedFile());
        juce::Array<juce::File> arrived;
        for (auto& item : sync.items (snagKind))
        {
            auto s = Snag::fromItem (item, me.deviceId);
            if (s.fromHere || s.hash.isEmpty()) continue;
            const bool haveIt = received.hasProperty (s.id);
            if (s.received && haveIt) continue;

            juce::String fileName;
            if (! haveIt)
            {
                // into the library, under "Sent from the laptop": "Name (90 BPM Am).flac"
                juce::String extra;
                if (s.bpm > 0) extra << juce::String (juce::roundToInt (s.bpm)) << " BPM";
                if (s.key.isNotEmpty()) extra << (extra.isNotEmpty() ? " " : "") << s.key;
                const auto base = paths::safeFileName (s.name, 90) + (extra.isNotEmpty() ? " (" + paths::safeFileName (extra, 30) + ")" : juce::String());
                const auto dest = audioio::uniqueFile (sentFolder(), base, ".flac");
                if (! sync.fetchFile (s.hash, dest)) continue;     // (offline, or not up yet: next time)
                fileName = dest.getFileName();
                received.getDynamicObject()->setProperty (s.id, fileName);
                storeJson (receivedFile(), received);
                arrived.add (dest);
            }
            else fileName = received.getProperty (s.id, {}).toString();

            // tell the laptop it's here (it then offers to clear the cloud copy)
            auto data = juce::JSON::parse (item.data);
            if (auto* o = data.getDynamicObject())
            {
                o->setProperty ("received", true);
                o->setProperty ("receivedBy", me.deviceName);
                o->setProperty ("receivedAs", fileName);
                o->setProperty ("receivedAt", juce::Time::currentTimeMillis());
                sync.save (snagKind, s.id, item.name, juce::JSON::toString (data, true), {}, true);
            }
        }
        if (! arrived.isEmpty())
        {
            juce::WeakReference<Link> self (this);
            juce::MessageManager::callAsync ([self, arrived]
            {
                if (auto* l = self.get()) l->listeners.call ([&] (Listener& x) { x.snagsArrived (arrived); });
            });
        }
        return arrived.size();
    }

    void Link::changedOnSyncThread()
    {
        if (isHome()) receiveNew();
        if (isAway())
        {
            tidyOutgoing();
            deleteClearedFiles();
        }
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self]
        {
            if (auto* l = self.get()) l->listeners.call ([] (Listener& x) { x.cloudChanged(); });
        });
    }
}
