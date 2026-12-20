# Grabber Audio Cloud: Sample Snagger's part (step 5) progress

The plan is `docs/CLOUD-PLAN.md` in Song Savant (https://github.com/DK7602/Song-Savant, Part 2 "Sample Snagger").
The cloud and the shared `grabber_cloud` module live in https://github.com/DK7602/Grabber-Audio-Cloud. Each piece here
is committed and pushed as soon as it works, and ticked, so a session that stops (a usage limit, a container reset)
carries on from the first unticked item.
Release: Sample Snagger 1.6.0 (version bump, README "Working away from home", CI green, the Windows artifact link to
the owner).

- [x] 1. The module in the build: a copy of `grabber_cloud` in `ThirdParty/grabber_cloud` (from Song Savant's copy of
        Grabber-Audio-Cloud `client/grabber_cloud`), linked into SnaggerShared (curl is already on); the tests use a
        made-up shared folder (`GRABBER_AUDIO_TEST_FOLDER` + `ga::setSharedFolderForTests`)
- [x] 2. "Only what you have": `ga::markInstalled ("snag", ...)` when the app or plug-in starts
- [x] 3. The drive rule: the library folder and the new "save snags to a drive folder" setting are kept by their drive
        (`ga::toPortable` / `ga::fromPortable`, old paths through `ga::upgradePath`)
- [x] 4. `Source/core/CloudSnags.*` (no UI): SEND HOME (FLAC blob + `snag.sample` item), the home computer downloads
        new ones into "<library>/Sent from the laptop" and marks them received, the laptop clears the cloud copies
- [x] 5. The CLOUD panel (header button, from Song Savant's `CloudPanel`): turn on (home / laptop), the code, status,
        SYNC NOW, snags on their way / at home, CLEAR CLOUD COPIES, TURN OFF HERE
- [x] 6. SEND HOME buttons (only when the cloud is on and this is the laptop): STUDIO (sample or selection), a pad's
        chop, each stem, the tray's menu
- [ ] 7. Tests (`testCloud`, with a fake cloud in the test runner): laptop sends, home receives into "Sent from the
        laptop", the laptop clears it; the drive rule; nothing happens while off; offline then catching up
- [ ] 8. Release 1.6.0: README "Working away from home", screenshots looked at, CI green on Windows / macOS / Linux

## Notes for whoever carries on
- The module copy is Song Savant's (`ThirdParty/grabber_cloud`, module version 1.0.0, from Song Savant commit
  58cf8e4). Change the module in Grabber-Audio-Cloud first, then copy it here.
