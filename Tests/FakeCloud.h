// Sample Snagger tests - a pretend Grabber Audio Cloud inside the test runner (on 127.0.0.1, a free port), speaking
// the same few requests the real one does (create, join, changes, put, blob has / put / get / delete), so SEND HOME
// can go from a "laptop" to a "home computer" without the internet and without touching the owner's real cloud.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#if ! JUCE_WINDOWS
 #include <sys/socket.h>
#endif

namespace snagtest
{
    class FakeCloud : private juce::Thread
    {
    public:
        FakeCloud() : juce::Thread ("fake cloud")
        {
            for (int p = 47311; p < 47400 && port == 0; ++p)
                if (listener.createListener (p, "127.0.0.1")) port = p;
            if (port != 0) startThread();
        }

        ~FakeCloud() override
        {
            signalThreadShouldExit();
            listener.close();
            stopThread (4000);
        }

        juce::String url() const               { return "http://127.0.0.1:" + juce::String (port); }
        bool running() const                   { return port != 0; }

        // what the tests look at
        int itemCount (const juce::String& kind, bool includeDeleted = false)
        {
            const std::lock_guard<std::mutex> g (m);
            int n = 0;
            for (auto& [key, it] : items)
                if (it.getProperty ("kind", {}).toString() == kind && (includeDeleted || ! (bool) it.getProperty ("deleted", false))) ++n;
            return n;
        }
        bool hasBlob (const juce::String& hash)  { const std::lock_guard<std::mutex> g (m); return blobs.count (hash) > 0; }
        int blobCount()                          { const std::lock_guard<std::mutex> g (m); return (int) blobs.size(); }
        juce::StringArray codesSeen()            { const std::lock_guard<std::mutex> g (m); return seenCodes; }
        juce::StringArray pathsSeen()            { const std::lock_guard<std::mutex> g (m); return seenPaths; }

    private:
        juce::StreamingSocket listener;
        int port = 0;
        std::mutex m;
        std::set<juce::String> accounts;
        std::map<juce::String, juce::var> items;            // "kind/id" -> item
        std::map<juce::String, juce::MemoryBlock> blobs;
        juce::int64 seq = 0;
        juce::StringArray seenCodes, seenPaths;

        void run() override
        {
            while (! threadShouldExit())
            {
                std::unique_ptr<juce::StreamingSocket> s (listener.waitForNextConnection());
                if (s == nullptr) { if (threadShouldExit()) break; continue; }
                handle (*s);
                closePolitely (*s);
            }
        }

        // Say "that's all" and wait for the other side to hang up, rather than cutting it off: closing a socket that
        // still has unread bytes resets the connection, and a Mac then throws away the reply it hadn't read yet.
        static void closePolitely (juce::StreamingSocket& s)
        {
           #if ! JUCE_WINDOWS
            ::shutdown (s.getRawSocketHandle(), SHUT_WR);
           #endif
            char tmp[4096];
            for (int i = 0; i < 40; ++i)
            {
                const int ready = s.waitUntilReady (true, 50);
                if (ready < 0) break;
                if (ready == 0) continue;
                if (s.read (tmp, sizeof (tmp), false) <= 0) break;
            }
        }

        static bool readLine (juce::StreamingSocket& s, juce::String& line, juce::MemoryBlock& buffered)
        {
            line.clear();
            for (;;)
            {
                const auto* d = static_cast<const char*> (buffered.getData());
                for (size_t i = 0; i + 1 < buffered.getSize(); ++i)
                    if (d[i] == '\r' && d[i + 1] == '\n')
                    {
                        line = juce::String (juce::CharPointer_UTF8 (d), i);
                        buffered.removeSection (0, i + 2);
                        return true;
                    }
                if (s.waitUntilReady (true, 5000) != 1) return false;
                char tmp[4096];
                const int n = s.read (tmp, sizeof (tmp), false);
                if (n <= 0) return false;
                buffered.append (tmp, (size_t) n);
            }
        }

        void handle (juce::StreamingSocket& s)
        {
            juce::MemoryBlock buffered;
            juce::String requestLine, line;
            if (! readLine (s, requestLine, buffered)) return;
            juce::StringPairArray headers;
            while (readLine (s, line, buffered) && line.isNotEmpty())
                headers.set (line.upToFirstOccurrenceOf (":", false, false).trim().toLowerCase(),
                             line.fromFirstOccurrenceOf (":", false, false).trim());
            const auto path = requestLine.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
            const auto length = headers["content-length"].getLargeIntValue();
            if (headers["expect"].equalsIgnoreCase ("100-continue"))
                write (s, "HTTP/1.1 100 Continue\r\n\r\n");
            juce::MemoryBlock body (buffered);
            while ((juce::int64) body.getSize() < length)
            {
                if (s.waitUntilReady (true, 5000) != 1) return;
                char tmp[65536];
                const int n = s.read (tmp, sizeof (tmp), false);
                if (n <= 0) return;
                body.append (tmp, (size_t) n);
            }
            const auto code = headers["authorization"].fromFirstOccurrenceOf ("Bearer ", false, false).trim();
            {
                const std::lock_guard<std::mutex> g (m);
                seenCodes.addIfNotAlreadyThere (code);
                seenPaths.add (path);
            }
            juce::MemoryBlock binary;
            int status = 200;
            const auto reply = answer (path, code, headers["x-blob-hash"], body, binary, status);
            juce::String head;
            if (binary.getSize() > 0 || (status == 200 && path == "/v1/blob/get"))
            {
                head << "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: " << (int) binary.getSize()
                     << "\r\nConnection: close\r\n\r\n";
                write (s, head);
                writeAll (s, binary.getData(), binary.getSize());
            }
            else
            {
                const auto text = juce::JSON::toString (reply, true);
                head << "HTTP/1.1 " << status << (status == 200 ? " OK" : " Error") << "\r\nContent-Type: application/json\r\nContent-Length: "
                     << (int) text.getNumBytesAsUTF8() << "\r\nConnection: close\r\n\r\n" << text;
                write (s, head);
            }
        }

        // (one send can take only part of a big reply - on a Mac it often does - so keep going until it's all out)
        static void writeAll (juce::StreamingSocket& s, const void* data, size_t size)
        {
            auto* p = static_cast<const char*> (data);
            while (size > 0)
            {
                if (s.waitUntilReady (false, 5000) != 1) return;
                const int n = s.write (p, (int) juce::jmin (size, (size_t) 65536));
                if (n <= 0) return;
                p += n;
                size -= (size_t) n;
            }
        }
        static void write (juce::StreamingSocket& s, const juce::String& t)   { writeAll (s, t.toRawUTF8(), t.getNumBytesAsUTF8()); }

        static juce::var fail (const juce::String& e, int& status, int code = 400)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("ok", false);
            o->setProperty ("error", e);
            status = code;
            return juce::var (o.get());
        }
        static juce::var okWith (juce::DynamicObject::Ptr o)    { o->setProperty ("ok", true); return juce::var (o.get()); }

        juce::var answer (const juce::String& path, const juce::String& code, const juce::String& blobHash,
                          const juce::MemoryBlock& body, juce::MemoryBlock& binary, int& status)
        {
            const std::lock_guard<std::mutex> g (m);
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            if (code.length() != 20) return fail ("bad-code", status, 401);
            if (path == "/v1/create") { accounts.insert (code); return okWith (o); }
            if (accounts.count (code) == 0) return fail ("unknown-code", status, 401);
            if (path == "/v1/join") return okWith (o);
            if (path == "/v1/blob/put")
            {
                const auto h = juce::SHA256 (body).toHexString();
                if (blobHash.isNotEmpty() && blobHash != h) return fail ("hash-mismatch", status);
                o->setProperty ("existed", blobs.count (h) > 0);
                blobs[h] = body;
                o->setProperty ("size", (int) body.getSize());
                return okWith (o);
            }
            const auto req = juce::JSON::parse (body.toString());
            if (path == "/v1/blob/has")
            {
                juce::Array<juce::var> have;
                if (auto* list = req.getProperty ("hashes", {}).getArray())
                    for (auto& h : *list) if (blobs.count (h.toString()) > 0) have.add (h);
                o->setProperty ("have", have);
                return okWith (o);
            }
            if (path == "/v1/blob/get")
            {
                const auto h = req.getProperty ("hash", {}).toString();
                if (blobs.count (h) == 0) return fail ("not-found", status, 404);
                binary = blobs[h];
                return okWith (o);
            }
            if (path == "/v1/blob/delete")
            {
                blobs.erase (req.getProperty ("hash", {}).toString());
                return okWith (o);
            }
            if (path == "/v1/changes")
            {
                const auto since = (juce::int64) req.getProperty ("since", 0);
                juce::StringArray apps;
                if (auto* list = req.getProperty ("apps", {}).getArray()) for (auto& a : *list) apps.add (a.toString());
                juce::Array<juce::var> out;
                for (auto& [key, it] : items)
                {
                    const auto app = it.getProperty ("app", {}).toString();
                    if ((juce::int64) it.getProperty ("seq", 0) > since && (app == "device" || apps.isEmpty() || apps.contains (app)))
                        out.add (it);
                }
                o->setProperty ("items", out);
                o->setProperty ("seq", seq);
                o->setProperty ("more", false);
                return okWith (o);
            }
            if (path == "/v1/put")
            {
                const auto kind = req.getProperty ("kind", {}).toString();
                const auto key = kind + "/" + req.getProperty ("id", {}).toString();
                const int baseRev = (int) req.getProperty ("baseRev", 0);
                const int rev = items.count (key) > 0 ? (int) items[key].getProperty ("rev", 0) : 0;
                if (rev != baseRev)
                {
                    auto r = fail ("conflict", status, 409);
                    r.getDynamicObject()->setProperty ("item", items[key]);
                    return r;
                }
                if (auto* list = req.getProperty ("blobs", {}).getArray())
                    for (auto& h : *list) if (blobs.count (h.toString()) == 0) return fail ("missing-blob", status);
                juce::DynamicObject::Ptr it = new juce::DynamicObject();
                for (auto* name : { "kind", "id", "name", "device", "data", "modified", "deleted" })
                    it->setProperty (name, req.getProperty (name, {}));
                it->setProperty ("app", kind == "device" ? juce::String ("device") : kind.upToFirstOccurrenceOf (".", false, false));
                it->setProperty ("rev", rev + 1);
                it->setProperty ("seq", ++seq);
                items[key] = juce::var (it.get());
                o->setProperty ("rev", rev + 1);
                o->setProperty ("seq", seq);
                return okWith (o);
            }
            return fail ("not-found", status, 404);
        }
    };
}
