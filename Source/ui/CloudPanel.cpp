#include "CloudPanel.h"
#include "../PluginProcessor.h"

namespace snag
{
using namespace theme;

namespace
{
    juce::String ago (juce::int64 ms)
    {
        if (ms <= 0) return "not yet";
        const auto mins = (juce::Time::currentTimeMillis() - ms) / 60000;
        if (mins < 1) return "just now";
        if (mins < 60) return juce::String (mins) + (mins == 1 ? " minute ago" : " minutes ago");
        if (mins < 60 * 24) return juce::String (mins / 60) + (mins / 60 == 1 ? " hour ago" : " hours ago");
        return juce::Time (ms).formatted ("%b %d");
    }

    juce::Path cloudShape (juce::Rectangle<float> c)
    {
        // three bumps on a flat bottom
        juce::Path p;
        const float bh = c.getHeight();
        p.addEllipse (c.getX(), c.getBottom() - bh * 0.62f, bh * 0.62f, bh * 0.62f);
        p.addEllipse (c.getX() + c.getWidth() * 0.22f, c.getY(), bh * 0.95f, bh * 0.95f);
        p.addEllipse (c.getRight() - bh * 0.7f, c.getBottom() - bh * 0.7f, bh * 0.7f, bh * 0.7f);
        p.addRectangle (c.getX() + bh * 0.31f, c.getBottom() - bh * 0.31f, c.getWidth() - bh * 0.66f, bh * 0.31f);
        return p;
    }
}

//==============================================================================
void CloudButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    satinSurface (g, r, r.getHeight() * 0.5f, over, down);
    goldBorder (g, r, r.getHeight() * 0.5f, 1.0f, over || on ? 1.0f : 0.7f);
    auto c = r.reduced (r.getWidth() * 0.22f, r.getHeight() * 0.3f).translated (0.0f, 1.0f);
    auto shape = cloudShape (c);
    if (on)
    {
        neonGlow (g, shape, col::gold, 6.0f, 0.5f);
        g.setGradientFill (goldGradient (c));
        g.fillPath (shape);
    }
    else
    {
        // (the outline of the union: stroke each part, then cover the inside)
        g.setColour (over ? col::goldLight : col::goldPale.withAlpha (0.8f));
        g.strokePath (shape, juce::PathStrokeType (1.4f));
        g.setColour (col::bg1);
        g.fillPath (cloudShape (c.reduced (1.3f)));
    }
    if (dot)
        led (g, { r.getRight() - 6.0f, r.getY() + 6.0f }, 4.0f, true, col::red);
}

//==============================================================================
CloudPanel::CloudPanel (EditorContext& c) : ctx (c), link (c.getProcessor().getCloud())
{
    setWantsKeyboardFocus (true);
    closeBtn.onClick = [this] { close(); };
    addAndMakeVisible (closeBtn);

    setStyle (homeBtn, "redFill");
    setStyle (laptopBtn, "gold");
    setStyle (joinBtn, "redFill");
    setStyle (syncBtn, "gold");
    setStyle (clearBtn, "redFill");
    setStyle (codeBtn, "ghost");
    setStyle (roleBtn, "ghost");
    setStyle (offBtn, "ghost");
    setStyle (openFolderBtn, "gold");

    homeBtn.onClick = [this] { startHome(); };
    laptopBtn.onClick = [this] { typingCode = true; message.clear(); refresh(); codeBox.grabKeyboardFocus(); };
    joinBtn.onClick = [this] { startJoin(); };
    codeBtn.onClick = [this] { codeShown = ! codeShown; refresh(); };
    syncBtn.onClick = [this]
    {
        syncAskedAt = juce::Time::currentTimeMillis();
        link.syncNow();
        message = "Syncing...";
        refresh();
    };
    clearBtn.onClick = [this]
    {
        const int n = link.clearReceived();
        message = n == 0 ? juce::String ("Nothing to clear yet: your home computer hasn't picked anything up.")
                         : "Cleared " + juce::String (n) + (n == 1 ? " snag" : " snags") + " from the cloud. Your home computer keeps its copies.";
        refresh();
    };
    openFolderBtn.onClick = [this]
    {
        auto f = link.sentFolder();
        f.createDirectory();
        f.revealToUser();
    };
    roleBtn.onClick = [this]
    {
        link.setRole (cloud::Link::isHome() ? ga::Role::away : ga::Role::home);
        message = cloud::Link::isHome() ? "This is your home computer now: snags sent from your laptop come down into its library."
                                        : "This is your laptop now: SEND HOME sends snags to your home computer.";
        if (onChanged) onChanged();
        refresh();
    };
    offBtn.onClick = [this]
    {
        if (! offArmed) { offArmed = true; message = "Click again to stop syncing on this computer (the cloud keeps everything)."; refresh(); return; }
        offArmed = false;
        link.turnOff();
        codeShown = typingCode = false;
        message = "The cloud is off on this computer (in every Grabber Audio app here). Nothing was deleted.";
        if (onChanged) onChanged();
        refresh();
    };
    for (auto* b : { &homeBtn, &laptopBtn, &joinBtn, &codeBtn, &syncBtn, &clearBtn, &roleBtn, &offBtn, &openFolderBtn })
        addChildComponent (b);

    codeBox.setFont (ui (20.0f, true));
    codeBox.setJustification (juce::Justification::centred);
    codeBox.setTextToShowWhenEmpty ("ABCD-EFGH-JKLM-NPQR-STUV", col::textFaint);
    codeBox.setInputRestrictions (40);
    codeBox.onReturnKey = [this] { startJoin(); };
    addChildComponent (codeBox);

    link.addListener (this);
    setVisible (false);
}

CloudPanel::~CloudPanel()
{
    link.removeListener (this);
}

void CloudPanel::open()
{
    message.clear();
    syncAskedAt = 0;
    typingCode = offArmed = false;
    setVisible (true);
    toFront (true);
    refresh();
    grabKeyboardFocus();
    startTimer (1000);
}

void CloudPanel::close()
{
    stopTimer();
    typingCode = codeShown = offArmed = false;
    setVisible (false);
}

void CloudPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! card.contains (e.getPosition())) close();
}

bool CloudPanel::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void CloudPanel::startHome()
{
    if (busy) return;
    busy = true;
    message = "Turning it on...";
    refresh();
    juce::Component::SafePointer<CloudPanel> safe (this);
    auto* l = &link;
    juce::Thread::launch ([safe, l]
    {
        juce::String code;
        const auto problem = l->turnOn (ga::Role::home, code);
        juce::MessageManager::callAsync ([safe, problem]
        {
            if (safe == nullptr) return;
            safe->busy = false;
            safe->codeShown = problem.isEmpty();
            safe->message = problem.isEmpty() ? juce::String ("It's on. Type this code on your laptop.") : problem;
            if (safe->onChanged) safe->onChanged();
            safe->refresh();
        });
    });
}

void CloudPanel::startJoin()
{
    if (busy) return;
    if (ga::normaliseCode (codeBox.getText()).isEmpty())
    {
        message = "The code is 20 letters and numbers (dashes and spaces don't matter). It's on your home computer: CLOUD > SHOW MY CODE.";
        refresh();
        return;
    }
    busy = true;
    message = "Joining...";
    refresh();
    juce::Component::SafePointer<CloudPanel> safe (this);
    auto* l = &link;
    const auto typed = codeBox.getText();
    juce::Thread::launch ([safe, l, typed]
    {
        const auto problem = l->join (typed, ga::Role::away);
        juce::MessageManager::callAsync ([safe, problem]
        {
            if (safe == nullptr) return;
            safe->busy = false;
            if (problem.isEmpty()) { safe->typingCode = false; safe->codeBox.clear(); }
            safe->message = problem.isEmpty() ? juce::String ("Joined. SEND HOME now sends snags to your home computer.") : problem;
            if (safe->onChanged) safe->onChanged();
            safe->refresh();
        });
    });
}

juce::String CloudPanel::problemText (const juce::String& err)
{
    if (err == "offline" || err == "server-error") return "Couldn't reach the cloud (no internet?). It keeps trying by itself.";
    if (err == "unknown-code")
        return "The cloud doesn't know this computer's code. Compare it with your home computer's (SHOW MY CODE on both): "
               "if they differ, TURN OFF HERE and join again with the home computer's code.";
    if (err == "bad-code") return "This computer's code isn't a whole code. TURN OFF HERE and join again with your home computer's code.";
    if (err == "busy") return "Another Grabber Audio app on this computer is syncing: Sample Snagger tries again in a moment.";
    if (err == "cloud-full") return "Your cloud is full (8 GB). Clear what's home (CLEAR CLOUD COPIES) to make room.";
    if (err.startsWith ("The cloud refused")) return err;
    return "The cloud's answer wasn't what Sample Snagger expected (" + err + "). It tries again every few minutes.";
}

juce::String CloudPanel::statusLine() const
{
    if (! cloud::Link::isOn()) return "Off";
    auto err = link.lastError();
    if (err == "off") err.clear();
    const int waiting = link.waiting();
    const bool neverSynced = link.lastSynced() <= 0;
    if (err == "offline" || err == "server-error")
        return waiting > 0 ? "No internet right now: " + juce::String (waiting) + (waiting == 1 ? " change waits" : " changes wait") + " to go up (it catches up by itself)"
                           : "No internet right now: it catches up by itself";
    if (err.startsWith ("The cloud refused") || err == "cloud-full" || (err.isNotEmpty() && neverSynced)) return problemText (err);
    if (waiting > 0) return juce::String (waiting) + (waiting == 1 ? " change" : " changes") + " going up...";
    if (neverSynced) return "Syncing for the first time...";
    return "Up to date (synced " + ago (link.lastSynced()) + ")";
}

juce::String CloudPanel::snagsLine() const
{
    if (cloud::Link::isHome())
    {
        const int n = link.receivedCount();
        return "Snags: " + juce::String (n) + " from your laptop so far";
    }
    int going = 0, up = 0, home = 0;
    for (auto& x : link.sentFromHere()) { if (x.received) ++home; else if (x.uploaded) ++up; else ++going; }
    return "Snags: " + juce::String (up) + " in the cloud for home, " + juce::String (home) + " at home, " + juce::String (going) + " waiting to go up";
}

void CloudPanel::checkSync (juce::int64 now)
{
    if (syncAskedAt <= 0) return;
    const auto err = link.lastError();
    if (link.lastSynced() >= syncAskedAt)
    {
        message = "Synced just now. " + snagsLine() + ".";
        syncAskedAt = 0;
    }
    else if (now - syncAskedAt > 6000 && err.isNotEmpty() && err != "off")
    {
        message = "Couldn't sync: " + problemText (err);
        syncAskedAt = 0;
    }
    else if (now - syncAskedAt > 90000)
    {
        message = "No answer from the cloud yet. It keeps trying by itself; check the internet connection.";
        syncAskedAt = 0;
    }
}

juce::String CloudPanel::offText() const
{
    if (typingCode)
        return "Type the code your home computer shows (CLOUD > SHOW MY CODE, in Sample Snagger or any Grabber Audio app). "
               "Then SEND HOME on a sample, a chop or a stem sends it to your home computer's library.";
    return "Snag on your laptop, find it at home. Your own cloud (on your Cloudflare account) carries the samples you SEND HOME "
           "to the Sample Snagger on your home computer, into its library under \"Sent from the laptop\".\n\n"
           "Start on your home computer and turn it on there: it shows a code. Type that code on your laptop. "
           "Already did this in Song Savant or another Grabber Audio app? Then it's on here too.";
}

juce::StringArray CloudPanel::infoLines() const
{
    juce::StringArray lines;
    const auto s = ga::loadSettings();
    lines.add ("This computer: " + s.deviceName + (s.role == ga::Role::home ? ", your home computer" : ", your laptop (away from home)"));
    lines.add (statusLine());
    if (s.role == ga::Role::home)
    {
        const int n = link.receivedCount();
        lines.add (n == 0 ? juce::String ("Snags from your laptop come down into LIBRARY > Sent from the laptop")
                          : juce::String (n) + (n == 1 ? " snag" : " snags") + " from your laptop so far, in LIBRARY > Sent from the laptop");
    }
    else
    {
        int going = 0, up = 0, home = 0;
        for (auto& x : sent) { if (x.received) ++home; else if (x.uploaded) ++up; else ++going; }
        if (sent.empty())
            lines.add ("Nothing sent yet: SEND HOME is in STUDIO, on each stem, and in the tray's menu");
        else
        {
            juce::StringArray parts;
            if (going > 0) parts.add (juce::String (going) + " on the way up");
            if (up > 0) parts.add (juce::String (up) + " waiting in the cloud for your home computer");
            if (home > 0) parts.add (juce::String (home) + " at home (their cloud copies can go)");
            lines.add ("Sent home: " + parts.joinIntoString (", "));
        }
    }
    juce::StringArray others;
    for (auto& d : link.computers())
        if (d.id != s.deviceId)
        {
            const auto role = juce::JSON::parse (d.data).getProperty ("role", {}).toString();
            others.add (d.name + (role == "home" ? " (home)" : role == "away" ? " (laptop)" : "") + ", seen " + ago (d.modified));
        }
    lines.add (others.isEmpty() ? juce::String ("Your other computers: none yet")
                                : "Your other computers: " + others.joinIntoString ("; "));
    return lines;
}

void CloudPanel::refresh()
{
    const bool on = cloud::Link::isOn();
    const bool away = cloud::Link::isAway();
    sent = on && away ? link.sentFromHere() : std::vector<cloud::Snag> {};
    homeBtn.setVisible (! on && ! typingCode);
    laptopBtn.setVisible (! on && ! typingCode);
    codeBox.setVisible (! on && typingCode);
    joinBtn.setVisible (! on && typingCode);
    joinBtn.setEnabled (! busy);
    homeBtn.setEnabled (! busy);
    for (auto* b : { &codeBtn, &syncBtn, &roleBtn, &offBtn }) b->setVisible (on);
    int ready = 0;
    for (auto& x : sent) if (x.received) ++ready;
    clearBtn.setVisible (on && away);
    clearBtn.setEnabled (ready > 0);
    clearBtn.setButtonText (ready > 0 ? "CLEAR CLOUD COPIES (" + juce::String (ready) + ")" : juce::String ("CLEAR CLOUD COPIES"));
    openFolderBtn.setVisible (on && ! away);
    codeBtn.setButtonText (codeShown ? "HIDE MY CODE" : "SHOW MY CODE");
    roleBtn.setButtonText (cloud::Link::isHome() ? "MAKE THIS MY LAPTOP" : "MAKE THIS MY HOME COMPUTER");
    offBtn.setButtonText (offArmed ? "YES, TURN IT OFF" : "TURN OFF HERE");
    resized();
    repaint();
}

void CloudPanel::resized()
{
    card = getLocalBounds().withSizeKeepingCentre (juce::jmin (860, getWidth() - 40), juce::jmin (620, getHeight() - 40));
    auto r = card.reduced (28, 20);
    closeBtn.setBounds (r.getRight() - 30, r.getY(), 30, 30);
    r.removeFromTop (84);                                  // the title

    auto bottom = r.removeFromBottom (36);
    if (cloud::Link::isOn())
    {
        offBtn.setBounds (bottom.removeFromRight (150));
        bottom.removeFromRight (8);
        roleBtn.setBounds (bottom.removeFromRight (250));
        syncBtn.setBounds (bottom.removeFromLeft (130));
        bottom.removeFromLeft (10);
        if (clearBtn.isVisible()) clearBtn.setBounds (bottom.removeFromLeft (250));
        if (openFolderBtn.isVisible()) openFolderBtn.setBounds (bottom.removeFromLeft (190));
        r.removeFromBottom (14);
        codeArea = r.removeFromBottom (codeShown ? 92.0f : 48.0f).toFloat();
        codeBtn.setBounds (codeArea.toNearestInt().removeFromTop (48).removeFromRight (170).reduced (10, 8));
        r.removeFromBottom (12);
        textArea = r.removeFromTop (4 * 26 + 50).toFloat();
        r.removeFromTop (6);
        listArea = sent.empty() ? juce::Rectangle<float>() : r.toFloat();
    }
    else
    {
        textArea = r.removeFromTop (150).toFloat();
        auto buttons = r.removeFromTop (110);
        if (typingCode)
        {
            auto row = buttons.removeFromTop (46);
            joinBtn.setBounds (row.removeFromRight (110));
            row.removeFromRight (10);
            codeBox.setBounds (row);
        }
        else
        {
            homeBtn.setBounds (buttons.removeFromTop (42).withWidth (400));
            buttons.removeFromTop (12);
            laptopBtn.setBounds (buttons.removeFromTop (42).withWidth (400));
        }
        codeArea = listArea = {};
    }
}

void CloudPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));

    auto c = card.toFloat();
    juce::Path shape; shape.addRoundedRectangle (c, 12.0f);
    neonGlow (g, shape, col::gold, 24.0f, 0.25f);
    glassWindow (g, c, 12.0f, 0.8f, false);
    goldBorder (g, c, 12.0f, 1.2f, 0.9f);

    auto r = card.reduced (28, 20).toFloat();
    auto titleRow = r.removeFromTop (34.0f);
    goldText (g, "Work away from home", titleRow, display (26.0f, true));
    g.setColour (col::red);
    g.fillRect (juce::Rectangle<float> (titleRow.getX(), titleRow.getBottom() + 2.0f, 42.0f, 2.0f));
    r.removeFromTop (12.0f);
    g.setColour (col::goldPale);
    g.setFont (ui (13.5f, true));
    g.drawText ("SEND HOME: snags from your laptop land in your home computer's library", r.removeFromTop (24.0f), juce::Justification::centredLeft, true);

    auto t = textArea;
    if (! cloud::Link::isOn())
    {
        g.setColour (col::text);
        g.setFont (ui (14.0f));
        g.drawFittedText (offText(), t.removeFromTop (116.0f).toNearestInt(), juce::Justification::topLeft, 7, 1.0f);
    }
    else
    {
        g.setFont (ui (13.5f));
        for (auto& line : infoLines())
        {
            auto row = t.removeFromTop (26.0f);
            led (g, { row.getX() + 4.0f, row.getCentreY() }, 3.0f, true, col::gold);
            g.setColour (col::text);
            g.drawText (line, row.withTrimmedLeft (16.0f), juce::Justification::centredLeft, true);
        }

        // the snags sent from here, newest first
        if (! listArea.isEmpty())
        {
            auto l = listArea;
            sectionLabel (g, "Sent home", l.removeFromTop (22.0f));
            for (auto& s : sent)
            {
                if (l.getHeight() < 30.0f) break;
                auto row = l.removeFromTop (30.0f).reduced (0.0f, 2.0f);
                glassWell (g, row, 6.0f);
                auto in = row.reduced (12.0f, 0.0f);
                const auto state = s.received ? "at home" + (s.receivedBy.isNotEmpty() ? " (" + s.receivedBy + ")" : juce::String())
                                 : s.uploaded ? juce::String ("in the cloud, waiting for home")
                                              : juce::String ("on the way up");
                g.setFont (ui (11.5f, true));
                g.setColour (s.received ? col::ok : s.uploaded ? col::goldLight : col::redHot);
                g.drawText (state, in.removeFromRight (250.0f), juce::Justification::centredRight, true);
                juce::String detail;
                if (s.bpm > 0) detail << "  " << juce::roundToInt (s.bpm) << " BPM";
                if (s.key.isNotEmpty()) detail << "  " << s.key;
                detail << "  " << (s.seconds < 10.0 ? juce::String (s.seconds, 1) + " s" : formatTime (s.seconds));
                g.setColour (col::text);
                g.setFont (ui (12.5f, true));
                g.drawText (s.name + "  -  " + s.what + detail, in, juce::Justification::centredLeft, true);
            }
        }

        // the code
        auto cd = codeArea;
        glassWell (g, cd, 8.0f);
        auto in = cd.reduced (16.0f, 8.0f);
        g.setColour (col::textDim);
        g.setFont (ui (11.5f, true));
        g.drawText ("YOUR SYNC CODE", in.removeFromTop (32.0f), juce::Justification::centredLeft, true);
        if (codeShown)
        {
            g.setColour (col::goldLight);
            g.setFont (mono (22.0f));
            g.drawText (ga::showCode (ga::loadSettings().code), in.removeFromTop (28.0f), juce::Justification::centredLeft, true);
            g.setColour (col::textDim);
            g.setFont (ui (11.5f));
            g.drawText ("Type it on your other computer. Keep it to yourself: it works like a password.", in, juce::Justification::centredLeft, true);
        }
    }
    if (message.isNotEmpty())
    {
        g.setColour (col::goldLight);
        g.setFont (ui (13.0f, true));
        // (two lines: a problem said in plain words can be long)
        auto line = cloud::Link::isOn() ? textArea.withTop (textArea.getBottom() - 44.0f).translated (0.0f, 4.0f)
                                        : textArea.withTop (textArea.getBottom() - 34.0f);
        g.drawFittedText (message, line.toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
    }
}

} // namespace snag
