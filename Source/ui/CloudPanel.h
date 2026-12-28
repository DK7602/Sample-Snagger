#pragma once

#include "Page.h"
#include "../core/CloudSnags.h"

namespace snag
{

//==============================================================================
/** The header's cloud button: an outline when the cloud is off, filled when it's on, a gold dot when snags reached home
    and their cloud copies can be cleared. */
class CloudButton : public juce::Button
{
public:
    CloudButton() : juce::Button ("cloud")  { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool on = false, dot = false;
};

//==============================================================================
/** The CLOUD panel (the Grabber Audio Cloud, adapted from Song Savant's): working away from home.
    Off: turn it on here (this is my home computer) or type the code from it (this is my laptop).
    On: this computer, how the syncing is going, the snags sent home (on their way / at home), CLEAR CLOUD COPIES,
    SYNC NOW, the code, switching home / laptop, TURN OFF HERE. Turned on in any Grabber Audio app on this computer
    (Song Savant...), it's on here too: one code for all of them. */
class CloudPanel : public juce::Component, private cloud::Link::Listener, private juce::Timer
{
public:
    explicit CloudPanel (EditorContext&);
    ~CloudPanel() override;

    void open();
    void close();
    std::function<void()> onChanged;        // turned on / off, home <-> laptop (the pages show or hide SEND HOME)

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // (the tests and the screenshots)
    void showCodeForTests (bool b)          { codeShown = b; refresh(); }
    void typeCodeForTests()                 { typingCode = true; refresh(); }
    juce::String statusLine() const;
    juce::StringArray infoLines() const;
    juce::String getMessage() const         { return message; }
    void clickSyncNowForTests()             { syncBtn.onClick(); }
    /** After SYNC NOW: says how it went ("Synced just now", the problem in plain words, or no answer yet). */
    void checkSync (juce::int64 nowMs);
    /** What a sync problem means, in plain words. */
    static juce::String problemText (const juce::String& error);
    juce::String snagsLine() const;

private:
    EditorContext& ctx;
    cloud::Link& link;

    juce::Rectangle<int> card;
    juce::Rectangle<float> textArea, codeArea, listArea;
    IconButton closeBtn { "close", theme::icons::close(), {}, "icon" };
    juce::TextButton homeBtn { "THIS IS MY HOME COMPUTER: TURN IT ON" }, laptopBtn { "THIS IS MY LAPTOP: I HAVE A CODE" },
                     joinBtn { "JOIN" }, codeBtn { "SHOW MY CODE" }, syncBtn { "SYNC NOW" }, clearBtn { "CLEAR CLOUD COPIES" },
                     roleBtn { "SWITCH" }, offBtn { "TURN OFF HERE" }, openFolderBtn { "OPEN THE FOLDER" };
    juce::TextEditor codeBox;
    bool typingCode = false, codeShown = false, busy = false, offArmed = false;
    juce::int64 syncAskedAt = 0;            // SYNC NOW was clicked then (ms): the message then says how it went
    juce::String message;
    std::vector<cloud::Snag> sent;

    void refresh();
    void startHome();
    void startJoin();
    void cloudChanged() override            { refresh(); if (onChanged) onChanged(); }
    void timerCallback() override           { if (isVisible()) { checkSync (juce::Time::currentTimeMillis()); refresh(); } }
    juce::String offText() const;
};

} // namespace snag
