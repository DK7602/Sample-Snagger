#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace ga
{
    namespace
    {
        std::function<std::vector<Volume>()>& testVolumes()
        {
            static std::function<std::vector<Volume>()> f;
            return f;
        }

        juce::File& testHome()
        {
            static juce::File f;
            return f;
        }

        juce::File homeFolder()
        {
            return testHome() != juce::File() ? testHome() : juce::File::getSpecialLocation (juce::File::userHomeDirectory);
        }

        // "Samples\Kick 01.wav" -> "Samples/Kick 01.wav" (the same on every computer)
        juce::String relativeOf (const juce::File& f, const juce::File& root)
        {
            return f.getRelativePathFrom (root).replaceCharacter ('\\', '/');
        }

        juce::File childOf (const juce::File& root, const juce::String& rel)
        {
           #if JUCE_WINDOWS
            return root.getChildFile (rel.replaceCharacter ('/', '\\'));
           #else
            return root.getChildFile (rel);
           #endif
        }

        bool inside (const juce::File& f, const juce::File& folder)
        {
            return folder != juce::File() && (f == folder || f.isAChildOf (folder));
        }

        std::vector<Volume> realVolumes()
        {
            std::vector<Volume> out;
           #if JUCE_WINDOWS
            wchar_t windowsDir[MAX_PATH] = {};
            GetWindowsDirectoryW (windowsDir, MAX_PATH);
            const juce::File windows { juce::String (windowsDir) };
            juce::Array<juce::File> roots;
            juce::File::findFileSystemRoots (roots);
            for (auto& root : roots)
            {
                const auto path = root.getFullPathName();
                const auto rootPath = path.endsWithChar ('\\') ? path : path + "\\";
                const auto type = GetDriveTypeW (rootPath.toWideCharPointer());
                if (type == DRIVE_NO_ROOT_DIR || type == DRIVE_UNKNOWN) continue;
                wchar_t label[MAX_PATH + 1] = {};
                DWORD serial = 0;
                if (! GetVolumeInformationW (rootPath.toWideCharPointer(), label, MAX_PATH + 1, &serial, nullptr, nullptr, nullptr, 0))
                    continue;                                   // (an empty card reader: nothing there)
                Volume v;
                v.id = juce::String::toHexString ((int) (serial >> 16)).paddedLeft ('0', 4).toUpperCase() + "-"
                       + juce::String::toHexString ((int) (serial & 0xffff)).paddedLeft ('0', 4).toUpperCase();
                v.label = juce::String (label);
                v.root = juce::File (rootPath);
                v.system = inside (windows, v.root);
                v.removable = type == DRIVE_REMOVABLE;
                out.push_back (v);
            }
           #else
            // a Mac's /Volumes, Linux's /media/<user>, /run/media/<user> and /mnt: each folder there is a drive
            Volume system;
            system.id = "name:/";
            system.label = "System";
            system.root = juce::File ("/");
            system.system = true;
            out.push_back (system);
            const auto user = juce::SystemStats::getLogonName();
            for (auto* place : { "/Volumes", "/media", "/mnt", "/run/media" })
            {
                juce::Array<juce::File> dirs;
                juce::File base (place);
                if (! base.isDirectory()) continue;
                auto found = base.findChildFiles (juce::File::findDirectories, false);
                for (auto& d : found)
                {
                    // /media/<user>/<drive>, /run/media/<user>/<drive>
                    if ((juce::String (place) == "/media" || juce::String (place) == "/run/media") && d.getFileName() == user)
                        dirs.addArray (d.findChildFiles (juce::File::findDirectories, false));
                    else if (juce::String (place) != "/run/media")
                        dirs.add (d);
                }
                for (auto& d : dirs)
                {
                    if (d.getFullPathName() == "/Volumes/Macintosh HD") continue;
                    Volume v;
                    v.id = "name:" + d.getFileName();
                    v.label = d.getFileName();
                    v.root = d;
                    v.removable = true;
                    out.push_back (v);
                }
            }
           #endif
            return out;
        }

        // the drive a file is on: the deepest root it's inside (a drive mounted in a folder counts)
        const Volume* volumeOf (const juce::File& f, const std::vector<Volume>& all)
        {
            const Volume* best = nullptr;
            for (auto& v : all)
                if (inside (f, v.root) && (best == nullptr || v.root.getFullPathName().length() > best->root.getFullPathName().length()))
                    best = &v;
            return best;
        }

        struct Parsed { juce::String kind, id, label, rel; };
        Parsed parse (const juce::String& s)
        {
            Parsed p;
            if (s.startsWith ("vol|"))
            {
                auto rest = s.substring (4);
                p.kind = "vol";
                p.id = rest.upToFirstOccurrenceOf ("|", false, false);
                rest = rest.fromFirstOccurrenceOf ("|", false, false);
                p.label = rest.upToFirstOccurrenceOf ("|", false, false);
                p.rel = rest.fromFirstOccurrenceOf ("|", false, false);
            }
            else if (s.startsWith ("home|"))
            {
                p.kind = "home";
                p.rel = s.substring (5);
            }
            return p;
        }
    }

    std::vector<Volume> volumes()   { return testVolumes() ? testVolumes()() : realVolumes(); }
    void setVolumesForTests (std::function<std::vector<Volume>()> f)   { testVolumes() = std::move (f); }
    void setHomeForTests (const juce::File& f)                        { testHome() = f; }

    bool isPortable (const juce::String& s)   { return s.startsWith ("vol|") || s.startsWith ("home|"); }

    juce::String toPortable (const juce::File& f)
    {
        if (f == juce::File()) return {};
        // your own folders first (Documents, the app data...): the same place on every computer
        if (inside (f, homeFolder()))
            return "home|" + relativeOf (f, homeFolder());
        const auto all = volumes();
        if (const auto* v = volumeOf (f, all); v != nullptr && ! v->system && v->id.isNotEmpty())
            return "vol|" + v->id + "|" + v->label.removeCharacters ("|") + "|" + relativeOf (f, v->root);
        return f.getFullPathName();
    }

    Found fromPortable (const juce::String& stored)
    {
        Found out;
        const auto p = parse (stored);
        if (p.kind == "home")
        {
            out.file = childOf (homeFolder(), p.rel);
            return out;
        }
        if (p.kind != "vol")
        {
            out.file = juce::File (stored);
            return out;
        }
        out.volumeLabel = p.label;
        const auto all = volumes();
        for (auto& v : all)
            if (v.id == p.id)
            {
                out.file = childOf (v.root, p.rel);
                return out;
            }
        // not that drive: one with the same name that has the file (the drive reformatted, or a copy of it)
        const Volume* same = nullptr;
        int count = 0;
        for (auto& v : all)
            if (! v.system && p.label.isNotEmpty() && v.label == p.label) { same = &v; ++count; }
        if (count == 1 && childOf (same->root, p.rel).exists())
        {
            out.file = childOf (same->root, p.rel);
            return out;
        }
        out.connected = false;
        return out;
    }

    juce::String upgradePath (const juce::String& stored)
    {
        if (stored.isEmpty() || isPortable (stored)) return stored;
        if (! juce::File::isAbsolutePath (stored)) return stored;
        return toPortable (juce::File (stored));
    }

    juce::String volumeIdOf (const juce::String& stored)
    {
        const auto p = parse (stored);
        return p.kind == "vol" ? p.id : juce::String();
    }
}
