namespace ga
{
    namespace
    {
        juce::File installedFile (const juce::String& appId)
        {
            return sharedFolder().getChildFile ("Installed").getChildFile (appId + ".json");
        }

        Format formatFromName (const juce::String& s)
        {
            for (auto f : { Format::standalone, Format::vst3, Format::au, Format::lv2, Format::android })
                if (formatName (f) == s) return f;
            return Format::standalone;
        }
    }

    juce::StringArray allAppIds()   { return { apps::songSavant, apps::grooveGrabber, apps::koolaidMan, apps::sampleSnagger, apps::keyCompass }; }

    juce::String appName (const juce::String& id)
    {
        if (id == apps::songSavant) return "Song Savant";
        if (id == apps::grooveGrabber) return "Groove Grabber";
        if (id == apps::koolaidMan) return "Koolaid Man";
        if (id == apps::sampleSnagger) return "Sample Snagger";
        if (id == apps::keyCompass) return "Key Compass";
        return id;
    }

    juce::String formatName (Format f)
    {
        switch (f)
        {
            case Format::standalone: return "standalone";
            case Format::vst3:       return "vst3";
            case Format::au:         return "au";
            case Format::lv2:        return "lv2";
            case Format::android:    return "android";
        }
        return "standalone";
    }

    bool InstalledApp::present() const
    {
        for (auto& c : copies) if (c.file.exists()) return true;
        return false;
    }

    std::optional<InstalledApp> findInstalled (const juce::String& appId)
    {
        const auto v = juce::JSON::parse (installedFile (appId));
        auto* o = v.getDynamicObject();
        if (o == nullptr) return {};
        InstalledApp a;
        a.id = appId;
        a.version = o->getProperty ("version").toString();
        if (auto* list = o->getProperty ("copies").getArray())
            for (auto& c : *list)
            {
                InstalledApp::Copy copy;
                copy.format = formatFromName (c.getProperty ("format", {}).toString());
                copy.file = juce::File (c.getProperty ("file", {}).toString());
                copy.version = c.getProperty ("version", {}).toString();
                copy.lastRun = (juce::int64) c.getProperty ("lastRun", 0);
                if (copy.file != juce::File()) a.copies.push_back (copy);
            }
        return a;
    }

    void markInstalled (const juce::String& appId, const juce::String& version, Format format, const juce::File& binary)
    {
        juce::InterProcessLock lock ("GrabberAudioInstalled");
        const juce::InterProcessLock::ScopedLockType hold (lock);
        auto a = findInstalled (appId).value_or (InstalledApp());
        a.id = appId;
        const auto now = juce::Time::currentTimeMillis();
        bool changed = true;
        bool found = false;
        for (auto& c : a.copies)
            if (c.format == format && c.file == binary)
            {
                found = true;
                changed = c.version != version || now - c.lastRun > 86'400'000;
                c.version = version;
                if (changed) c.lastRun = now;
            }
        if (! found) a.copies.push_back ({ format, binary, version, now });
        // copies that aren't there any more go (an old version's folder, a plug-in moved)
        const auto before = a.copies.size();
        a.copies.erase (std::remove_if (a.copies.begin(), a.copies.end(), [] (auto& c) { return ! c.file.exists(); }), a.copies.end());
        changed = changed || a.copies.size() != before;
        // the newest version among the copies
        a.version = version;
        for (auto& c : a.copies)
            if (juce::String (c.version).compareNatural (a.version) > 0) a.version = c.version;
        if (! changed) return;

        juce::Array<juce::var> copies;
        for (auto& c : a.copies)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("format", formatName (c.format));
            o->setProperty ("file", c.file.getFullPathName());
            o->setProperty ("version", c.version);
            o->setProperty ("lastRun", c.lastRun);
            copies.add (juce::var (o.get()));
        }
        juce::DynamicObject::Ptr root = new juce::DynamicObject();
        root->setProperty ("app", appName (appId));
        root->setProperty ("version", a.version);
        root->setProperty ("copies", copies);
        installedFile (appId).getParentDirectory().createDirectory();
        installedFile (appId).replaceWithText (juce::JSON::toString (juce::var (root.get())));
    }

    bool isInstalled (const juce::String& appId)
    {
        const auto a = findInstalled (appId);
        return a.has_value() && a->present();
    }

    juce::StringArray installedApps()
    {
        juce::StringArray out;
        for (auto& id : allAppIds()) if (isInstalled (id)) out.add (id);
        return out;
    }
}
