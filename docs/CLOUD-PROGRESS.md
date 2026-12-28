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
- [x] 7. Tests (`testCloud`, with a fake cloud in the test runner): laptop sends, home receives into "Sent from the
        laptop", the laptop clears it; the drive rule; nothing happens while off; offline then catching up
- [x] 8. Release 1.6.0: README "Working away from home", screenshots looked at, CI green on Windows / macOS / Linux

## Notes for whoever carries on
- The module copy is Song Savant's (`ThirdParty/grabber_cloud`, module version 1.0.0, from Song Savant commit
  58cf8e4). Change the module in Grabber-Audio-Cloud first, then copy it here.
- Step 5 is done: Sample Snagger 1.6.0, 241 checks (the cloud's included, with a pretend cloud in the test runner:
  `Tests/FakeCloud.h`), CI green on Windows, macOS and Linux before the release.
- How it fits together: `Source/core/CloudSnags.*` (`snag::cloud::Link`, one per program in `SharedServices`),
  `Source/ui/CloudPanel.*` (the header's cloud button), SEND HOME in `actions::sendHome` / `sendPadHome`. The item
  (`snag.sample`, id `snag-<first 40 of the FLAC's SHA-256>`) carries `file` (the blob's hash), `what`, `bpm`, `key`,
  `tags`, `seconds`, `bytes`, `sent`, `fromComputer`, `fromDevice`, and once home has it `received`, `receivedBy`,
  `receivedAs`, `receivedAt` (home saves it back with last-write-wins). The laptop's CLEAR CLOUD COPIES removes the
  item and asks the cloud to delete the blob (best effort: the cloud also tidies blobs nothing refers to after 30 days).
- Home downloads only while Sample Snagger (the app or a plug-in) is open there; a download that failed is tried again
  at the next sync or start.
- Not tried on the owner's two computers yet (they weren't at hand): the first real check is turning it on at home,
  joining on the laptop, SEND HOME, and seeing it arrive in LIBRARY > Sent from the laptop.
- 1.6.1 (from the owner's first try, reported by the Song Savant session): SYNC NOW used to leave "Syncing..." up for
  good when a sync failed. Now it says "Synced just now" or the problem in plain words (`CloudPanel::checkSync`,
  `problemText`, the same wording as Song Savant 1.24.1), the status line shows a real problem instead of
  "Syncing...", and SYNC NOW also starts the background sync if it wasn't running (`testCloudPanel`).
