# Sample Snagger

**Capture · Chop · Separate.** A sampling plug-in and standalone app: black glass flecked with gold and red glitter,
a polished 24k gold title bar, gold-rimmed glass windows, brushed black knobs with neon red rings.
Browse YouTube (or any site) inside the plug-in, grab the audio the moment you hear something,
chop it, pitch it, split vocals from music, and drag the result straight onto a DAW track.

![Studio](docs/screenshots/studio.png)
![Stems](docs/screenshots/stems.png)
![Separating](docs/screenshots/separating.png)

| Format | Where it works |
|---|---|
| **VST3** | Ableton Live, FL Studio, Cubase, Studio One, Reaper, Bitwig, Cakewalk... (Mac + Windows) |
| **AU** | Logic Pro, GarageBand, MainStage, Ableton on Mac |
| **Standalone app** | Mac + Windows (+ Linux) |
| **AAX** (optional) | Pro Tools (see [BUILD.md](BUILD.md#pro-tools-aax)) |
| **LV2** | Linux hosts |

---

## What it does

### 1. BROWSE - get audio from anywhere
- **Built-in web browser.** YouTube opens by default; one-click links for SoundCloud, TikTok, Instagram,
  Vimeo, Bandcamp, Internet Archive and Freesound. Type search words in the address bar to search YouTube.
- **LIVE REC** records whatever is playing on the page, like a tape deck. Press it, play the video, press again.
  On Windows 11 it records the built-in browser's own sound output, so it works on every site - including
  sound-effect libraries whose players a web page isn't allowed to listen to.
- **Hindsight: GRAB LAST 10s / 20s / 30s / 60s.** Sample Snagger quietly keeps the last minute of audio that played,
  so when you hear something great you can grab it *after* it happened.
- **HQ SNAG** downloads the page's audio in full quality (via yt-dlp - works with YouTube and 1,000+ sites).
  On sites yt-dlp doesn't know, it grabs the audio file the page is actually playing instead.
  Use **SET IN / SET OUT** while the video plays to snag just a section.
- **IMPORT** any audio or video file (mp3, wav, flac, aiff, ogg, m4a, mp4, mov, mkv, webm, avi...) - or just drop
  files anywhere on the window.
- **REC INPUT** records your audio interface (standalone) or whatever your DAW routes into the plug-in.

Every capture lands in the **Session tray** at the bottom. Tray clips are saved with your DAW project.

### 2. STUDIO - edit and chop
- Zoomable waveform with overview, selection, playhead and loop playback (Space = play/stop).
- **Edit:** Trim, Cut, Silence, Normalize, Fade in / out, Reverse, Mono - with 30 levels of undo / redo.
- **Pitch & Time:** high-quality pitch shifting and time-stretching (Signalsmith Stretch) with formant
  preservation, old-school *Tape* varispeed, BPM detection and **MATCH BPM** to your DAW's tempo.
- **Tone:** gain, 24 dB/oct low cut / high cut.
- The PITCH & TIME and TONE knobs apply as you turn them (you hear the change, even while it plays) and always
  work from the original sound; **DEFAULT** puts that panel back to the original. Each sample remembers its knobs.
- **Double-click the number under any knob** to type an exact value (`-3.5`, `+7`, `8k`, `off`...), then Return
  (Esc cancels).
- **Chop:** pick how many chops (2, 3, 4 ... 32) and AUTO CHOP cuts exactly that many at the strongest hits, or EQUAL
  cuts them evenly. "Every hit" puts a chop on each hit instead, with SENSITIVITY deciding how many. With a selection,
  only the selection is chopped. Alt-click adds a marker by hand.
- **MIDI pads:** chop 1 plays on C3, chop 2 on C#3, and so on. Play them from your MIDI keyboard or the on-screen pads.
  One-shot or gated. **KEYS mode** plays the sample chromatically instead.
- **Drag to DAW:** drag the selection, the whole sample, or *any single pad* onto a track.
- **SAVE** writes a WAV into your sample library.
- **Key detection:** the key and its Camelot code (e.g. *Am 8A*) show next to the BPM, found by itself when you
  open a sample (tuning-aware, so slightly-off vinyl rips still work). Click it to pick from the likeliest keys or
  set it yourself. **TO KEY** in PITCH & TIME shifts the sample into any key, and the PITCH knob shows the key it
  lands on.

The tool area has four tabs:

- **SAMPLE** - Edit, Pitch & Time, Tone and Chop & Play (above).
- **PADS** - click a pad and shape its sound: **GAIN, PITCH** (sampler style, like an MPC), **ATTACK, RELEASE,
  FILTER** (low-pass one way, high-pass the other) and **REVERSE**; **COPY TO ALL PADS**. Dragging a pad into your
  DAW gives you exactly what the pad plays.
- **FX** - a rack for the pads and STUDIO playback: **LO-FI** (bits, sample rate, *vinyl*: crackle, hiss, wow &
  flutter), **DRIVE** (warm saturation), **DELAY** (ping-pong, locked to your DAW's tempo - 1/32 to 1 bar, dotted
  and triplets) and **REVERB**. Drags and saves include the effects, echoes and reverb tails included.
- **MIDI** - **audio to MIDI**: FIND NOTES turns the sample (or the selection) into notes - melodies, bass lines
  and chords - with Spotify's *Basic Pitch* model, built in and offline. SENSITIVITY and MIN NOTE re-shape the
  result instantly, *Melody only* keeps one note at a time. **LISTEN**, **SAVE .MID**, or **DRAG MIDI** onto a
  track. Tip: separate the part in STEMS first for the cleanest notes.

![Pads](docs/screenshots/studio-pads.png)
![FX](docs/screenshots/studio-fx.png)
![MIDI](docs/screenshots/studio-midi.png)

### 3. STEMS - separate vocals and music
- **Pick the parts you want** from the menu: any mix of *Vocals, Music (everything but vocals), Drums, Bass,
  Guitar, Piano, Other* - or a preset. Sample Snagger picks the right AI model for you.
- **AI Studio (built in, the default):** studio-quality AI separation (Demucs v4) running natively inside the
  plug-in on all your CPU cores - no Python, no GPU, works offline. Each model (about 50-80 MB) downloads once,
  the first time it's needed.
  - *Vocals + Music* uses the fine-tuned vocal model. The music is the original with the voice taken out by a
    spectral mask (not just subtracted), so echoes and bits of voice the AI only half caught don't leak through.
  - *Drums / Bass / Other* use the 4-part model; *Guitar / Piano* the 6-part model.
  - *AI Studio Max:* four fine-tuned models, one per part - the cleanest result, about 4x slower. For
    *Vocals + Music* the music is built from all four, so it's the cleanest instrumental.
- While it works, the gold claw grabs the sound and pulls a piece out, over and over, with the progress below;
  when the stems are ready the track bursts into pieces and the stems appear. It scales with the window.
- **Quick Split:** instant and rough - handy for a quick preview on stereo mixes.
- **AI via Python (optional):** the same models through PyTorch - only worth it if you have an NVIDIA graphics card.
- Play / stop each stem, or the mix. Click or drag in any stem to move the playhead - playback starts there,
  or jumps there if it's already playing.
- Solo / mute each stem, open any stem in STUDIO to chop it, save it, or drag it into your DAW.
  **DRAG MIX** exports just the stems you left un-muted (e.g. drums + bass only).

### 4. LIBRARY
Your saved samples (a normal folder, default `Documents/Sample Snagger/Samples`). Click to audition,
double-click to load into the tray, drag rows into your DAW.

### 5. Working away from home (the cloud button)
Snag on your laptop, find it at home. Sample Snagger is part of the **Grabber Audio Cloud**: your own cloud, on your
own Cloudflare account, shared by all five Grabber Audio apps (Song Savant, Groove Grabber, Koolaid Man, Sample
Snagger, Key Compass) with **one sync code**.

- **Turn it on once** (the cloud button at the top, next to the gear). On your **home computer** (the one with your
  sounds) click *THIS IS MY HOME COMPUTER: TURN IT ON*: it shows a code. On your **laptop** click
  *THIS IS MY LAPTOP: I HAVE A CODE* and type it. Already did this in Song Savant or another Grabber Audio app on that
  computer? Then it's on in Sample Snagger too.
- **The code is like a password.** Anyone with it can reach your cloud, so keep it to yourself.
- **SEND HOME** (on the laptop): in STUDIO next to SAVE (the selection, or the whole sample), on each stem in STEMS,
  on a chop (right-click its pad), and in a tray clip's menu (right-click). It sends what you hear (with the FX rack),
  as a FLAC file (lossless, about half the size of a WAV).
- **At home**, Sample Snagger downloads each one into your library, in a folder called **Sent from the laptop**,
  named with its tempo and key (e.g. `Dusty Loop - chop 3 (90 BPM Am).flac`). LIBRARY tags them *FROM THE LAPTOP*,
  and a message pops up when they arrive. Sample Snagger needs to be open at home (the app or the plug-in) for this.
- **Then clear the cloud copies**: the laptop's cloud panel shows which snags are *at home* (and a red dot on the cloud
  button); **CLEAR CLOUD COPIES** removes them from the cloud to save space. Your home computer keeps its files.
  The cloud holds up to 8 GB, and one snag can be up to 100 MB.
- **SYNC NOW** syncs straight away and then says how it went: "Synced just now", or what's wrong in plain words (no
  internet, or a code the cloud doesn't know: compare SHOW MY CODE on both computers).
- **No internet?** SEND HOME still works: snags wait on the laptop and go up by themselves when you're back online.
- **TURN OFF HERE** stops syncing on that computer (for every Grabber Audio app on it). Nothing is deleted.

**Your SanDisk drive:** in Settings (gear), **SAVE TO DRIVE** > **CHOOSE** a folder on your portable drive and switch
on **SAVE THERE**. While the drive is plugged in, SAVE writes straight into that folder, so the snag is already with
your other samples and nothing needs to travel. Sample Snagger remembers the drive itself, not its letter, so it's
found whether Windows calls it E: at home or D: on the laptop. Unplugged, SAVE uses your library folder meanwhile.
The library folder is remembered the same way, so a library on the drive keeps working on both computers.

![Cloud](docs/screenshots/cloud.png)

---

## Install

Grab the installer for your system from the **Releases** page (built automatically by GitHub Actions - see below):

- **Mac:** `Sample-Snagger-x.y.z-macOS.pkg` - installs the AU, VST3 and the app.
  The builds are not notarised by Apple yet, so the first time: right-click the .pkg -> **Open**.
  If a DAW refuses to load the plug-in, run once in Terminal:
  `sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/Components/Sample Snagger.component" "/Library/Audio/Plug-Ins/VST3/Sample Snagger.vst3" "/Applications/Sample Snagger.app"`
- **Windows:** `Sample-Snagger-x.y.z-Windows-Setup.exe` - installs the VST3 into `C:\Program Files\Common Files\VST3`
  and the standalone app. (SmartScreen may warn about an unknown publisher -> *More info* -> *Run anyway*.)
- **Linux:** unpack the `.tar.gz` and run `./install.sh`.

Then rescan plug-ins in your DAW. Sample Snagger is an **instrument** plug-in - put it on an instrument / MIDI track.

### First run: helper tools (one click)
Open **Settings** (gear icon, top right):

| Tool | What it's for | Size |
|---|---|---|
| **FFmpeg** | video files + exotic audio formats, needed for HQ SNAG | ~30 MB |
| **yt-dlp** | HQ SNAG from YouTube and 1,000+ sites | ~35 MB |
| **Deno** | helps yt-dlp read YouTube reliably | ~40 MB |
| **AI Stem Models** | the built-in AI stem separation (also downloads by itself the first time you split) | 80-160 MB |
| **Python AI Engine** | optional - AI stems on an NVIDIA GPU (needs Python 3.9-3.13 from python.org) | ~2-3 GB |

Click **INSTALL ALL** for everything except the optional Python engine. They download from their official GitHub releases into
Sample Snagger's own folder - nothing else on your system is touched. LIVE REC, hindsight grabs,
Quick Split and everything in STUDIO work with no tools at all.

---

## Tips
- **YouTube asks you to sign in / age-restricted videos:** Settings -> *Use cookies from* -> pick the browser
  you're logged into. Or just use LIVE REC / hindsight.
- **HQ SNAG fails on YouTube after a while:** click **UPDATE** next to yt-dlp - sites change often and yt-dlp keeps up.
- **Record system audio from other apps (Spotify, a game...):** use the standalone app, choose a loopback
  input in Audio Settings (BlackHole on Mac, "Stereo Mix" or VB-Cable on Windows) and press REC INPUT.
- **Recording inside a DAW:** enable Sample Snagger's side-chain / audio input in your DAW and route a track into it,
  then REC INPUT. (Some DAWs, such as Ableton and FL Studio, don't feed audio into instrument plug-ins - use the
  browser capture, IMPORT or the standalone app there.)
- **Keyboard:** Space play/stop · Cmd/Ctrl+Z undo · Shift+Cmd/Ctrl+Z redo · Delete cuts the selection ·
  Cmd/Ctrl+1-4 switch tabs · Cmd/Ctrl+scroll zooms the waveform · double-click a chop selects it.

## Where things are stored
| | Mac | Windows |
|---|---|---|
| Sample library | `~/Documents/Sample Snagger/Samples` | `Documents\Sample Snagger\Samples` |
| Helper tools, AI models (`Models`), session cache, settings | `~/Library/Application Support/Sample Snagger` | `%APPDATA%\Sample Snagger` |
| Snags sent from the laptop (at home) | `Sent from the laptop` inside the library | `Sent from the laptop` inside the library |
| The cloud settings (shared by every Grabber Audio app), snags waiting to go up | `~/Library/Application Support/Grabber Audio` | `%APPDATA%\Grabber Audio` |

Session clips are cached as WAVs so projects reopen with their samples. You can delete old folders in
`Sessions` whenever you like.

## Sampling responsibly
Sample Snagger captures audio you can already hear or have on disk. Clear any samples you use in released music,
and follow the terms of the sites you capture from.

## Building from source
See [BUILD.md](BUILD.md). Short version: push this folder to a GitHub repository and the included workflow
builds installers for macOS, Windows and Linux; or build locally with CMake.

## Credits & licences
- [JUCE](https://juce.com) 8 - audio plug-in framework (AGPLv3 or JUCE commercial licence; if you sell this, check JUCE's licence tiers)
- [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) - pitch / time (MIT)
- [demucs.cpp](https://github.com/sevagh/demucs.cpp) (MIT) with [Eigen](https://eigen.tuxfamily.org) (MPL 2.0) - the built-in
  AI engine; models are Meta's [Demucs v4](https://github.com/facebookresearch/demucs) (MIT), converted by demucs.cpp
- [Basic Pitch](https://github.com/spotify/basic-pitch) (Apache 2.0, Spotify) - the built-in audio to MIDI; its model
  is included unmodified (`Resources/Models`) and runs on Sample Snagger's own small ONNX reader
- [yt-dlp](https://github.com/yt-dlp/yt-dlp) (Unlicense), [FFmpeg](https://ffmpeg.org) (LGPL/GPL, downloaded separately),
  [Deno](https://deno.com) (MIT), Python Demucs (MIT) - installed on demand, not bundled
- Fonts: Cinzel and Montserrat (SIL Open Font License, see `Resources/Fonts`)
