namespace ga
{
    namespace
    {
        const char* const codeAlphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";

        juce::File& testFolder()
        {
            static juce::File f;                      // (a plain File: nothing to release at shutdown)
            return f;
        }

        juce::File settingsFile()   { return sharedFolder().getChildFile ("Cloud").getChildFile ("settings.json"); }
    }

    juce::String roleName (Role r)
    {
        return r == Role::home ? "home" : r == Role::away ? "away" : "";
    }

    Role roleFromName (const juce::String& s)
    {
        return s == "home" ? Role::home : s == "away" ? Role::away : Role::unset;
    }

    juce::String CloudSettings::server() const
    {
        return serverUrl.isNotEmpty() ? serverUrl.trimCharactersAtEnd ("/") : defaultServerUrl();
    }

    juce::File sharedFolder()
    {
        if (testFolder() != juce::File()) return testFolder();
        // an app's test runner sets this for the programs it starts too (a plug-in it loads in another process)
        if (const auto env = juce::SystemStats::getEnvironmentVariable ("GRABBER_AUDIO_TEST_FOLDER", {}); env.isNotEmpty())
            return juce::File (env);
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Application Support").getChildFile ("Grabber Audio");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Grabber Audio");
       #endif
    }

    void setSharedFolderForTests (const juce::File& f)   { testFolder() = f; }

    juce::String defaultServerUrl()   { return "https://grabber-audio-cloud.dking7602.workers.dev"; }

    CloudSettings loadSettings()
    {
        juce::InterProcessLock lock ("GrabberAudioCloudSettings");
        const juce::InterProcessLock::ScopedLockType hold (lock);
        CloudSettings s;
        const auto v = juce::JSON::parse (settingsFile());
        if (auto* o = v.getDynamicObject())
        {
            s.serverUrl = o->getProperty ("server").toString();
            s.code = normaliseCode (o->getProperty ("code").toString());
            s.deviceId = o->getProperty ("deviceId").toString();
            s.deviceName = o->getProperty ("deviceName").toString();
            s.role = roleFromName (o->getProperty ("role").toString());
        }
        if (s.deviceId.isEmpty())
        {
            // this computer's id, made once and kept (every app on it then agrees)
            s.deviceId = juce::Uuid().toDashedString();
            if (s.deviceName.isEmpty()) s.deviceName = juce::SystemStats::getComputerName();
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("server", s.serverUrl);
            o->setProperty ("code", s.code);
            o->setProperty ("deviceId", s.deviceId);
            o->setProperty ("deviceName", s.deviceName);
            o->setProperty ("role", roleName (s.role));
            settingsFile().getParentDirectory().createDirectory();
            settingsFile().replaceWithText (juce::JSON::toString (juce::var (o.get())));
        }
        if (s.deviceName.isEmpty()) s.deviceName = juce::SystemStats::getComputerName();
        return s;
    }

    bool saveSettings (const CloudSettings& s)
    {
        juce::InterProcessLock lock ("GrabberAudioCloudSettings");
        const juce::InterProcessLock::ScopedLockType hold (lock);
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("server", s.serverUrl);
        o->setProperty ("code", normaliseCode (s.code));
        o->setProperty ("deviceId", s.deviceId);
        o->setProperty ("deviceName", s.deviceName);
        o->setProperty ("role", roleName (s.role));
        settingsFile().getParentDirectory().createDirectory();
        return settingsFile().replaceWithText (juce::JSON::toString (juce::var (o.get())));
    }

    juce::String newSyncCode()
    {
        juce::Random r;
        r.setSeedRandomly();
        juce::String code;
        const juce::String alphabet (codeAlphabet);
        for (int i = 0; i < 20; ++i) code << alphabet[r.nextInt (alphabet.length())];
        return code;
    }

    juce::String normaliseCode (const juce::String& raw)
    {
        const auto code = raw.toUpperCase().retainCharacters ("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ");
        return code.length() == 20 && code.containsOnly (codeAlphabet) ? code : juce::String();
    }

    juce::String showCode (const juce::String& raw)
    {
        const auto code = normaliseCode (raw);
        juce::String out;
        for (int i = 0; i < code.length(); i += 4) out << (i > 0 ? "-" : "") << code.substring (i, i + 4);
        return out;
    }
}
