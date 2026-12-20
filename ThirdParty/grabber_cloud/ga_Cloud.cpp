namespace ga
{
    //==============================================================================
    // Item

    juce::var Item::toVar() const
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("kind", kind);
        o->setProperty ("id", id);
        o->setProperty ("app", app);
        o->setProperty ("name", name);
        o->setProperty ("device", device);
        o->setProperty ("data", data);
        o->setProperty ("rev", rev);
        o->setProperty ("seq", seq);
        o->setProperty ("modified", modified);
        o->setProperty ("deleted", deleted);
        return juce::var (o.get());
    }

    Item Item::fromVar (const juce::var& v)
    {
        Item i;
        i.kind = v.getProperty ("kind", {}).toString();
        i.id = v.getProperty ("id", {}).toString();
        i.app = v.getProperty ("app", {}).toString();
        i.name = v.getProperty ("name", {}).toString();
        i.device = v.getProperty ("device", {}).toString();
        i.data = v.getProperty ("data", {}).toString();
        i.rev = (int) v.getProperty ("rev", 0);
        i.seq = (juce::int64) v.getProperty ("seq", 0);
        i.modified = (juce::int64) v.getProperty ("modified", 0);
        i.deleted = (bool) v.getProperty ("deleted", false);
        return i;
    }

    bool Item::operator== (const Item& o) const
    {
        return kind == o.kind && id == o.id && name == o.name && data == o.data && deleted == o.deleted && rev == o.rev;
    }

    //==============================================================================
    // Connection

    Connection::Connection (const juce::String& serverUrl, const juce::String& c)
        : server (serverUrl.trimCharactersAtEnd ("/")), code (normaliseCode (c)) {}

    Connection::Connection (const CloudSettings& s) : Connection (s.server(), s.code) {}

    Connection::Reply Connection::post (const juce::String& path, const juce::var& body)
    {
        juce::MemoryBlock bytes;
        const auto text = juce::JSON::toString (body, true);
        bytes.append (text.toRawUTF8(), text.getNumBytesAsUTF8());
        return postBytes (path, bytes, "Content-Type: application/json", nullptr);
    }

    Connection::Reply Connection::postBytes (const juce::String& path, const juce::MemoryBlock& bytes,
                                             const juce::String& extraHeaders, juce::OutputStream* bodyOut)
    {
        Reply r;
        juce::StringPairArray headersBack;
        auto url = juce::URL (server + path).withPOSTData (bytes);
        juce::String headers = "Authorization: Bearer " + code;
        if (extraHeaders.isNotEmpty()) headers << "\r\n" << extraHeaders;
        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                           .withExtraHeaders (headers)
                           .withConnectionTimeoutMs (timeoutMs)
                           .withStatusCode (&r.status)
                           .withResponseHeaders (&headersBack)
                           .withNumRedirectsToFollow (3);
        auto stream = url.createInputStream (options);
        if (stream == nullptr)
        {
            r.error = "offline";
            return r;
        }
        // a file coming down (the reply isn't JSON unless something went wrong)
        juce::String type;
        for (auto& key : headersBack.getAllKeys())
            if (key.equalsIgnoreCase ("Content-Type")) type = headersBack[key];
        if (bodyOut != nullptr && type.startsWith ("application/octet-stream"))
        {
            bodyOut->writeFromInputStream (*stream, -1);
            r.ok = r.status == 200;
            if (! r.ok) r.error = "http-" + juce::String (r.status);
            return r;
        }
        const auto text = stream->readEntireStreamAsString();
        r.json = juce::JSON::parse (text);
        if (r.json.isObject())
        {
            r.ok = (bool) r.json.getProperty ("ok", false);
            r.error = r.json.getProperty ("error", {}).toString();
        }
        else
        {
            r.error = r.status >= 500 ? "server-error" : (r.status == 0 ? "offline" : "bad-reply");
        }
        return r;
    }

    Connection::Reply Connection::health()
    {
        Reply r;
        auto stream = juce::URL (server + "/v1/health").createInputStream (
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (timeoutMs).withStatusCode (&r.status));
        if (stream == nullptr) { r.error = "offline"; return r; }
        r.json = juce::JSON::parse (stream->readEntireStreamAsString());
        r.ok = (bool) r.json.getProperty ("ok", false);
        return r;
    }

    Connection::Reply Connection::create()   { return post ("/v1/create", juce::var (new juce::DynamicObject())); }
    Connection::Reply Connection::join()     { return post ("/v1/join", juce::var (new juce::DynamicObject())); }
    Connection::Reply Connection::usage()    { return post ("/v1/usage", juce::var (new juce::DynamicObject())); }
    Connection::Reply Connection::forget()   { return post ("/v1/forget", juce::var (new juce::DynamicObject())); }

    Connection::Reply Connection::changes (juce::int64 since, const juce::StringArray& apps)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("since", since);
        juce::Array<juce::var> list;
        for (auto& a : apps) list.add (a);
        if (! list.isEmpty()) o->setProperty ("apps", list);
        return post ("/v1/changes", juce::var (o.get()));
    }

    Connection::Reply Connection::put (const Item& item, const juce::StringArray& blobs)
    {
        auto v = item.toVar();
        auto* o = v.getDynamicObject();
        o->setProperty ("baseRev", item.rev);
        o->removeProperty ("rev");
        o->removeProperty ("seq");
        o->removeProperty ("app");
        juce::Array<juce::var> list;
        for (auto& b : blobs) list.add (b);
        o->setProperty ("blobs", list);
        return post ("/v1/put", v);
    }

    Connection::Reply Connection::hasBlobs (const juce::StringArray& hashes)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        juce::Array<juce::var> list;
        for (auto& h : hashes) list.add (h);
        o->setProperty ("hashes", list);
        return post ("/v1/blob/has", juce::var (o.get()));
    }

    Connection::Reply Connection::putBlob (const juce::MemoryBlock& bytes)
    {
        return postBytes ("/v1/blob/put", bytes, "Content-Type: application/octet-stream\r\nX-Blob-Hash: " + hashOf (bytes), nullptr);
    }

    Connection::Reply Connection::putBlob (const juce::File& f)
    {
        juce::MemoryBlock bytes;
        if (! f.loadFileAsData (bytes))
        {
            Reply r;
            r.error = "no-file";
            return r;
        }
        return putBlob (bytes);
    }

    Connection::Reply Connection::getBlob (const juce::String& hash, const juce::File& destination)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("hash", hash);
        const auto text = juce::JSON::toString (juce::var (o.get()), true);
        juce::MemoryBlock bytes (text.toRawUTF8(), text.getNumBytesAsUTF8());
        destination.getParentDirectory().createDirectory();
        juce::TemporaryFile temp (destination);
        Reply r;
        {
            juce::FileOutputStream out (temp.getFile());
            if (! out.openedOk()) { r.error = "cannot-write"; return r; }
            r = postBytes ("/v1/blob/get", bytes, "Content-Type: application/json", &out);
        }
        if (! r.ok) return r;
        if (hashOf (temp.getFile()) != hash)
        {
            r.ok = false;
            r.error = "hash-mismatch";
            return r;
        }
        if (! temp.overwriteTargetFileWithTemporary())
        {
            r.ok = false;
            r.error = "cannot-write";
        }
        return r;
    }

    Connection::Reply Connection::deleteBlob (const juce::String& hash)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("hash", hash);
        return post ("/v1/blob/delete", juce::var (o.get()));
    }

    juce::String Connection::hashOf (const juce::MemoryBlock& bytes)   { return juce::SHA256 (bytes).toHexString(); }
    juce::String Connection::hashOf (const juce::File& f)               { return juce::SHA256 (f).toHexString(); }

    //==============================================================================
    // Sync: the copy on this computer
    //
    // sync.json: { account, seq, items: [the cloud's copies], outbox: [{ item, files, lastWriteWins }],
    //              clashes: [{ mine, files, theirs }] }   (an outbox item's rev is the cloud rev it was changed from)

    namespace
    {
        juce::String keyOf (const juce::var& item)
        {
            return item.getProperty ("kind", {}).toString() + "/" + item.getProperty ("id", {}).toString();
        }

        juce::Array<juce::var>* listIn (juce::var& state, const char* name)
        {
            auto* o = state.getDynamicObject();
            if (! o->getProperty (name).isArray()) o->setProperty (name, juce::Array<juce::var>());
            return o->getProperty (name).getArray();
        }

        int indexIn (const juce::Array<juce::var>& list, const juce::String& key, const char* inner = nullptr)
        {
            for (int i = 0; i < list.size(); ++i)
                if (keyOf (inner != nullptr ? list[i].getProperty (inner, {}) : list[i]) == key) return i;
            return -1;
        }

        // One sync at a time for an app inside this program (two Song Savants in Cubase are one program). A file lock
        // (InterProcessLock) keeps other programs out, but not another thread of this one. Plain C++ only: nothing
        // here outlives JUCE badly when a DAW unloads the plug-in.
        std::mutex& syncMutexFor (const juce::String& appId)
        {
            static std::mutex guard;
            static std::map<std::string, std::unique_ptr<std::mutex>> perApp;
            const std::lock_guard<std::mutex> g (guard);
            auto& m = perApp[appId.toStdString()];
            if (m == nullptr) m = std::make_unique<std::mutex>();
            return *m;
        }

        // which account the copy belongs to (a short fingerprint of the code: never the code itself)
        juce::String accountOf (const juce::String& code)
        {
            return code.isEmpty() ? juce::String() : Connection::hashOf (juce::MemoryBlock (code.toRawUTF8(), code.getNumBytesAsUTF8())).substring (0, 16);
        }
    }

    Sync::Sync (const juce::String& id, const juce::StringArray& a) : juce::Thread ("Grabber Audio Cloud sync"), appId (id), apps (a)
    {
        apps.addIfNotAlreadyThere (appId);
    }

    Sync::~Sync()
    {
        stopBackground();
    }

    juce::File Sync::folder() const        { return sharedFolder().getChildFile ("Cloud").getChildFile (appId); }
    juce::File Sync::stateFile() const     { return folder().getChildFile ("sync.json"); }

    juce::var Sync::load() const
    {
        auto v = juce::JSON::parse (stateFile());
        if (! v.isObject()) v = juce::var (new juce::DynamicObject());
        // another cloud (the code changed): start the copy again, but keep what wasn't sent (it goes to the new one)
        const auto account = accountOf (loadSettings().code);
        if (v.getProperty ("account", {}).toString() != account)
        {
            juce::var fresh (new juce::DynamicObject());
            fresh.getDynamicObject()->setProperty ("account", account);
            fresh.getDynamicObject()->setProperty ("seq", 0);
            auto* out = listIn (fresh, "outbox");
            if (auto* old = v.getProperty ("outbox", {}).getArray())
                for (auto e : *old)
                {
                    auto item = e.getProperty ("item", {});
                    if (auto* o = item.getDynamicObject()) o->setProperty ("rev", 0);
                    out->add (e);
                }
            if (auto* old = v.getProperty ("clashes", {}).getArray())   // (yours from a clash: kept too)
                for (auto c : *old)
                {
                    juce::DynamicObject::Ptr e = new juce::DynamicObject();
                    auto mine = c.getProperty ("mine", {});
                    if (auto* o = mine.getDynamicObject()) o->setProperty ("rev", 0);
                    e->setProperty ("item", mine);
                    e->setProperty ("files", c.getProperty ("files", {}));
                    out->add (juce::var (e.get()));
                }
            listIn (fresh, "items");
            listIn (fresh, "clashes");
            return fresh;
        }
        listIn (v, "items");
        listIn (v, "outbox");
        listIn (v, "clashes");
        return v;
    }

    void Sync::store (const juce::var& state) const
    {
        folder().createDirectory();
        stateFile().replaceWithText (juce::JSON::toString (state, true));
    }

    template <typename Fn>
    void Sync::change (Fn&& fn)
    {
        const juce::ScopedLock sl (lock);
        juce::InterProcessLock between ("GrabberAudioCloud-" + appId);
        const juce::InterProcessLock::ScopedLockType hold (between);
        auto state = load();
        fn (state);
        store (state);
    }

    std::vector<Item> Sync::items (const juce::String& kind) const
    {
        juce::var state;
        {
            const juce::ScopedLock sl (lock);
            juce::InterProcessLock between ("GrabberAudioCloud-" + appId);
            const juce::InterProcessLock::ScopedLockType hold (between);
            state = load();
        }
        std::vector<Item> out;
        auto* cloud = state.getProperty ("items", {}).getArray();
        auto* outbox = state.getProperty ("outbox", {}).getArray();
        for (auto& v : *cloud)
            if (v.getProperty ("kind", {}).toString() == kind && indexIn (*outbox, keyOf (v), "item") < 0)
            {
                auto i = Item::fromVar (v);
                if (! i.deleted) out.push_back (i);
            }
        for (auto& e : *outbox)
        {
            auto i = Item::fromVar (e.getProperty ("item", {}));
            if (i.kind == kind && ! i.deleted) out.push_back (i);
        }
        std::sort (out.begin(), out.end(), [] (const Item& a, const Item& b) { return a.name.compareNatural (b.name) < 0; });
        return out;
    }

    std::optional<Item> Sync::item (const juce::String& kind, const juce::String& id) const
    {
        for (auto& i : items (kind)) if (i.id == id) return i;
        return {};
    }

    void Sync::save (const juce::String& kind, const juce::String& id, const juce::String& name, const juce::String& data,
                     const juce::Array<juce::File>& files, bool lastWriteWins)
    {
        const auto settings = loadSettings();
        Item item;
        item.kind = kind;
        item.id = id;
        item.name = name;
        item.data = data;
        item.device = settings.deviceId;
        item.modified = juce::Time::currentTimeMillis();
        change ([&] (juce::var& state)
        {
            auto* outbox = listIn (state, "outbox");
            const auto key = kind + "/" + id;
            // the cloud version it's a change of: what it was when first changed here (so a clash is noticed)
            if (const int waitingAt = indexIn (*outbox, key, "item"); waitingAt >= 0)
            {
                item.rev = (int) (*outbox)[waitingAt].getProperty ("item", {}).getProperty ("rev", 0);
                outbox->remove (waitingAt);
            }
            else if (const int at = indexIn (*listIn (state, "items"), key); at >= 0)
            {
                item.rev = (int) (*listIn (state, "items"))[at].getProperty ("rev", 0);
            }
            juce::DynamicObject::Ptr e = new juce::DynamicObject();
            e->setProperty ("item", item.toVar());
            juce::Array<juce::var> paths;
            for (auto& f : files) paths.add (f.getFullPathName());
            e->setProperty ("files", paths);
            e->setProperty ("lastWriteWins", lastWriteWins);
            outbox->add (juce::var (e.get()));
        });
        wake.signal();
    }

    void Sync::remove (const juce::String& kind, const juce::String& id)
    {
        const auto settings = loadSettings();
        change ([&] (juce::var& state)
        {
            auto* outbox = listIn (state, "outbox");
            const auto key = kind + "/" + id;
            Item item;
            item.kind = kind;
            item.id = id;
            item.deleted = true;
            item.device = settings.deviceId;
            item.modified = juce::Time::currentTimeMillis();
            if (const int waitingAt = indexIn (*outbox, key, "item"); waitingAt >= 0)
            {
                item.rev = (int) (*outbox)[waitingAt].getProperty ("item", {}).getProperty ("rev", 0);
                outbox->remove (waitingAt);
                if (item.rev == 0) return;                      // never reached the cloud: nothing to tell it
            }
            else if (const int at = indexIn (*listIn (state, "items"), key); at >= 0)
            {
                item.rev = (int) (*listIn (state, "items"))[at].getProperty ("rev", 0);
            }
            else return;
            juce::DynamicObject::Ptr e = new juce::DynamicObject();
            e->setProperty ("item", item.toVar());
            e->setProperty ("files", juce::Array<juce::var>());
            outbox->add (juce::var (e.get()));
        });
        wake.signal();
    }

    int Sync::waiting() const
    {
        const juce::ScopedLock sl (lock);
        juce::InterProcessLock between ("GrabberAudioCloud-" + appId);
        const juce::InterProcessLock::ScopedLockType hold (between);
        auto state = load();
        return listIn (state, "outbox")->size();
    }

    std::vector<Sync::Clash> Sync::clashes() const
    {
        juce::var state;
        {
            const juce::ScopedLock sl (lock);
            juce::InterProcessLock between ("GrabberAudioCloud-" + appId);
            const juce::InterProcessLock::ScopedLockType hold (between);
            state = load();
        }
        std::vector<Clash> out;
        for (auto& c : *listIn (state, "clashes"))
            out.push_back ({ Item::fromVar (c.getProperty ("mine", {})), Item::fromVar (c.getProperty ("theirs", {})) });
        return out;
    }

    void Sync::resolve (const juce::String& kind, const juce::String& id, Keep keep, const juce::String& idForMine)
    {
        change ([&] (juce::var& state)
        {
            auto* clashes = listIn (state, "clashes");
            const int at = indexIn (*clashes, kind + "/" + id, "mine");
            if (at < 0) return;
            const auto clash = (*clashes)[at];
            clashes->remove (at);
            if (keep == Keep::theirs) return;
            auto mine = Item::fromVar (clash.getProperty ("mine", {}));
            const auto theirs = Item::fromVar (clash.getProperty ("theirs", {}));
            if (keep == Keep::mine)
                mine.rev = theirs.rev;                          // a change of what the cloud has now
            else
            {
                mine.id = idForMine.isNotEmpty() ? idForMine : id + "-" + juce::Uuid().toString().substring (0, 6);
                mine.rev = 0;                                   // a new one beside it
            }
            juce::DynamicObject::Ptr e = new juce::DynamicObject();
            e->setProperty ("item", mine.toVar());
            e->setProperty ("files", clash.getProperty ("files", juce::Array<juce::var>()));
            listIn (state, "outbox")->add (juce::var (e.get()));
        });
        wake.signal();
    }

    bool Sync::fetchFile (const juce::String& hash, const juce::File& destination)
    {
        const auto settings = loadSettings();
        if (! settings.isOn()) return false;
        if (destination.existsAsFile() && Connection::hashOf (destination) == hash) return true;
        Connection c (settings);
        const auto r = c.getBlob (hash, destination);
        if (! r.ok) { const juce::ScopedLock sl (lock); error = r.error; }
        return r.ok;
    }

    bool Sync::push (const CloudSettings& settings)
    {
        Connection c (settings);
        juce::Array<juce::var> outbox;
        {
            const juce::ScopedLock sl (lock);
            juce::InterProcessLock between ("GrabberAudioCloud-" + appId);
            const juce::InterProcessLock::ScopedLockType hold (between);
            auto state = load();
            outbox = *listIn (state, "outbox");
        }
        for (auto& entry : outbox)
        {
            auto item = Item::fromVar (entry.getProperty ("item", {}));
            const bool lastWriteWins = (bool) entry.getProperty ("lastWriteWins", false);

            // its files first (only the ones the cloud doesn't have)
            juce::StringArray hashes;
            juce::Array<juce::File> files;
            if (auto* paths = entry.getProperty ("files", {}).getArray())
                for (auto& p : *paths)
                {
                    const juce::File f (p.toString());
                    if (! f.existsAsFile()) continue;           // (gone since: the item goes without it)
                    files.add (f);
                    hashes.add (Connection::hashOf (f));
                }
            if (! hashes.isEmpty())
            {
                const auto have = c.hasBlobs (hashes);
                if (! have.ok) { setError (have.error); return false; }
                juce::StringArray there;
                if (auto* list = have.json.getProperty ("have", {}).getArray()) for (auto& h : *list) there.add (h.toString());
                for (int i = 0; i < files.size(); ++i)
                    if (! there.contains (hashes[i]))
                    {
                        const auto up = c.putBlob (files[i]);
                        if (! up.ok) { setError (up.error); return false; }
                    }
            }

            auto r = c.put (item, hashes);
            for (int tries = 0; ! r.ok && r.error == "conflict" && lastWriteWins && tries < 3; ++tries)
            {
                item.rev = (int) r.json.getProperty ("item", {}).getProperty ("rev", 0);    // over what's there now
                r = c.put (item, hashes);
            }
            if (r.offline() || r.error == "server-error") { setError (r.error); return false; }

            const auto key = item.kind + "/" + item.id;
            const auto sentData = item.data;
            change ([&] (juce::var& state)
            {
                auto* box = listIn (state, "outbox");
                const int at = indexIn (*box, key, "item");
                // changed again while it was on its way: that change stays waiting (now over the new rev)
                const bool changedSince = at >= 0 && box->getReference (at).getProperty ("item", {}).getProperty ("data", {}).toString() != sentData;
                if (r.ok)
                {
                    item.rev = (int) r.json.getProperty ("rev", 0);
                    item.seq = (juce::int64) r.json.getProperty ("seq", 0);
                    auto* cloud = listIn (state, "items");
                    if (const int c2 = indexIn (*cloud, key); c2 >= 0) cloud->remove (c2);
                    cloud->add (item.toVar());
                    if (at >= 0)
                    {
                        if (changedSince)
                        {
                            auto waitingItem = box->getReference (at).getProperty ("item", {});
                            if (auto* o = waitingItem.getDynamicObject()) o->setProperty ("rev", item.rev);
                        }
                        else box->remove (at);
                    }
                }
                else if (r.error == "conflict")
                {
                    // saved on another computer first: theirs is the cloud's now, yours waits for the owner to choose
                    const auto theirs = r.json.getProperty ("item", {});
                    auto* cloud = listIn (state, "items");
                    if (const int c2 = indexIn (*cloud, key); c2 >= 0) cloud->remove (c2);
                    if (theirs.isObject()) cloud->add (theirs);
                    auto* clashes = listIn (state, "clashes");
                    if (const int c3 = indexIn (*clashes, key, "mine"); c3 >= 0) clashes->remove (c3);
                    juce::DynamicObject::Ptr cl = new juce::DynamicObject();
                    cl->setProperty ("mine", at >= 0 ? box->getReference (at).getProperty ("item", {}) : item.toVar());
                    cl->setProperty ("files", entry.getProperty ("files", {}));
                    cl->setProperty ("theirs", theirs);
                    clashes->add (juce::var (cl.get()));
                    if (at >= 0) box->remove (at);
                }
                else if (r.error != "missing-blob")
                {
                    // refused for good (too big, not a kind the cloud knows): said, and not tried again
                    setError ("The cloud refused \"" + item.name + "\": " + r.error);
                    if (at >= 0 && ! changedSince) box->remove (at);
                }
            });
            if (! r.ok && r.error == "conflict" && onChanged) onChanged();
        }
        return true;
    }

    bool Sync::pull (const CloudSettings& settings)
    {
        Connection c (settings);
        bool any = false;
        for (int page = 0; page < 1000; ++page)
        {
            juce::int64 since = 0;
            {
                const juce::ScopedLock sl (lock);
                juce::InterProcessLock between ("GrabberAudioCloud-" + appId);
                const juce::InterProcessLock::ScopedLockType hold (between);
                since = (juce::int64) load().getProperty ("seq", 0);
            }
            const auto r = c.changes (since, apps);
            if (! r.ok) { setError (r.error); return false; }
            auto* list = r.json.getProperty ("items", {}).getArray();
            change ([&] (juce::var& state)
            {
                auto* cloud = listIn (state, "items");
                if (list != nullptr)
                    for (auto& v : *list)
                    {
                        if (const int at = indexIn (*cloud, keyOf (v)); at >= 0) cloud->remove (at);
                        cloud->add (v);
                        any = true;
                    }
                state.getDynamicObject()->setProperty ("seq", r.json.getProperty ("seq", since));
            });
            if (! (bool) r.json.getProperty ("more", false)) break;
        }
        if (any && onChanged) onChanged();
        return true;
    }

    void Sync::setError (const juce::String& e)
    {
        const juce::ScopedLock sl (lock);
        error = e;
    }

    bool Sync::syncNow()
    {
        const auto settings = loadSettings();
        if (! settings.isOn()) { const juce::ScopedLock sl (lock); error = "off"; return false; }
        const std::lock_guard<std::mutex> one (syncMutexFor (appId));
        juce::InterProcessLock between ("GrabberAudioCloudSync-" + appId);
        if (! between.enter (60000)) { setError ("busy"); return false; }
        const bool ok = push (settings) && pull (settings);
        between.exit();
        const juce::ScopedLock sl (lock);
        if (ok)
        {
            synced = juce::Time::currentTimeMillis();
            if (error == "offline" || error == "off" || error == "server-error" || error == "busy") error.clear();
        }
        return ok;
    }

    void Sync::syncSoon()   { wake.signal(); }

    void Sync::startBackground (int everyMs)
    {
        interval = juce::jmax (5000, everyMs);
        if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
    }

    void Sync::stopBackground()
    {
        signalThreadShouldExit();
        wake.signal();
        stopThread (30000);
    }

    void Sync::run()
    {
        while (! threadShouldExit())
        {
            syncNow();
            wake.wait (interval);
            if (threadShouldExit()) break;
            wait (1500);                                        // (a few saves in a row go together)
        }
    }

    juce::String Sync::lastError() const    { const juce::ScopedLock sl (lock); return error; }
    juce::int64 Sync::lastSynced() const    { const juce::ScopedLock sl (lock); return synced; }

    void Sync::describeThisComputer()
    {
        const auto settings = loadSettings();
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("name", settings.deviceName);
        o->setProperty ("role", roleName (settings.role));
        o->setProperty ("os", juce::SystemStats::getOperatingSystemName());
        juce::Array<juce::var> appList;
        for (auto& id : installedApps())
        {
            juce::DynamicObject::Ptr a = new juce::DynamicObject();
            a->setProperty ("id", id);
            a->setProperty ("name", appName (id));
            a->setProperty ("version", findInstalled (id) ? findInstalled (id)->version : juce::String());
            appList.add (juce::var (a.get()));
        }
        o->setProperty ("apps", appList);
        juce::Array<juce::var> drives;
        for (auto& v : volumes())
        {
            if (v.system) continue;
            juce::DynamicObject::Ptr d = new juce::DynamicObject();
            d->setProperty ("id", v.id);
            d->setProperty ("label", v.label);
            d->setProperty ("removable", v.removable);
            drives.add (juce::var (d.get()));
        }
        o->setProperty ("drives", drives);
        save ("device", settings.deviceId, settings.deviceName, juce::JSON::toString (juce::var (o.get())), {}, true);
    }

    //==============================================================================
    // On and off

    Connection::Reply startCloud (Role role, juce::String& codeOut)
    {
        auto settings = loadSettings();
        const auto code = newSyncCode();
        Connection c (settings.server(), code);
        auto r = c.create();
        if (r.ok)
        {
            settings.code = code;
            settings.role = role;
            saveSettings (settings);
            codeOut = code;
        }
        return r;
    }

    Connection::Reply joinCloud (const juce::String& typed, Role role)
    {
        Connection::Reply r;
        const auto code = normaliseCode (typed);
        if (code.isEmpty()) { r.error = "bad-code"; return r; }
        auto settings = loadSettings();
        Connection c (settings.server(), code);
        r = c.join();
        if (r.ok)
        {
            settings.code = code;
            settings.role = role;
            saveSettings (settings);
        }
        return r;
    }

    void leaveCloud()
    {
        auto settings = loadSettings();
        settings.code.clear();
        saveSettings (settings);
    }
}
