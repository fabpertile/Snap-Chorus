# Snap Chorus - VST3 plugin

A chorus that snaps instead of gliding.

A normal chorus mixes in a copy of the signal whose speed is nudged slower and faster by a sine wave, so the pitch of
the copy glides up and down. Snap Chorus uses a **square wave** instead: the copy snaps to its slow speed, holds it,
snaps to its fast speed, holds that, and repeats. The pitch of the copy jumps between two fixed values, and the delay
moves in straight ramps with sharp corners rather than a smooth sine curve.

## Controls

* **SPEED** (0.25 - 12 Hz): how fast the copy snaps from slow to fast and back. One full cycle is one slow half and one fast half.
* **PITCH** (0 - 30 %): how far the copy's speed snaps either side of normal. Default 4 % (about +/-67 cents). At 30 % the copy
  plays 30 % slower in the slow half (about -6.2 semitones) and 30 % faster in the fast half (about +4.5 semitones).
  0 % turns the pitch change off, leaving a plain short delay. Moving it while playing glides over about 100 ms.
* **DEPTH** (0 - 100 %): how much of the copy is added to the untouched signal. 0 % is the dry signal exactly.
* **LFO** (sine): **RATE** (0.05 - 10 Hz) and **AMOUNT** (0 - 100 %) knobs, and three plates, **LFO ON FOR: SPEED / PITCH / DEPTH**.
  Each plate is its own on/off switch: press an unlit plate to switch the LFO on for that knob, press it again to switch it off.
  Any mix works (one, two or all three), and with none lit the LFO does nothing. The LFO swings each switched-on knob around
  wherever you have set it: at 100 % a knob set to its middle is swept across its whole range. AMOUNT 0 % is LFO off (the default),
  and DEPTH is the plate lit at start. DEPTH is the clean one to start with; SPEED and PITCH change how far the delay travels as they
  move, so at high AMOUNT and RATE they add extra bends and wobbles to the snaps (which is the point).
* **BYPASS**, input / output peak meters, and a display showing the copy's speed (slow / fast) for left and right with a lamp riding along it.
* Double-click a knob to return it to its default (SPEED 2 Hz, PITCH 4 %, DEPTH 50 %, LFO RATE 0.5 Hz, LFO AMOUNT 0 %).

## What the copy does

* Slow half: the copy plays slower by the PITCH amount. Fast half: faster by the same amount (default 4 %, about 69 cents flat / 67 cents sharp).
  The change between them is instant, with no glide and no click (the waveform stays continuous, only the speed changes).
* Left and right run **half a cycle apart**: when the left copy is slow the right one is fast, which gives the width.
* Delay never goes below 1.5 ms. How far it travels depends on PITCH and SPEED: at the default 4 % it is about 80 ms at 0.25 Hz;
  at 30 % it is about 600 ms at 0.25 Hz (the copy then sounds like a slapback echo that bends), and about 12 ms at 12 Hz.
* Works on **mono or stereo** tracks: mono in / mono out, stereo in / stereo out, and mono in / stereo out (the two copies snap in
  opposite halves, which spreads a mono source wide). On a mono track the output carries **both** the left and right copies mixed
  (their average, so DEPTH means the same as on a stereo track). Stereo in / mono out is not offered.
* The dry signal is never delayed, so there is no latency to report.
* Moving SPEED glides over about 100 ms; DEPTH over 20 ms. Bypass crossfades.

To change the PITCH range or its default, edit `kMaxPitch` / `kDefaultPitch` in `Source/Dsp.h`.

## Building it without installing anything (GitHub does it for you)

1. Make a free account at github.com and sign in.
2. Click **+** (top right) > **New repository**. Name it `snap-chorus`, choose **Public**, click **Create repository**.
3. On the next page click **uploading an existing file**. Unzip the project folder on your Mac, then drag
   **everything inside it** into the browser (the `Source` and `tests` folders, `CMakeLists.txt`,
   `README.md`, `.gitignore` and the hidden `.github` folder - Cmd + Shift + . shows hidden files in Finder).
   Click **Commit changes**.
4. Open the **Actions** tab. Choose **Build Snap Chorus (macOS VST3)** on the left and click **Run workflow**
   (it also runs by itself after your upload). It takes about 10 - 15 minutes.
5. When the run has a green tick, open it and download **SnapChorus-VST3-mac** from *Artifacts* at the bottom.
6. Unzip it and put `Snap Chorus.vst3` in `/Library/Audio/Plug-Ins/VST3/` or `~/Library/Audio/Plug-Ins/VST3/`.
7. Restart Nuendo and re-scan plug-ins if asked: **Studio > VST Plug-in Manager**. The plugin is under *Fx*.

**If macOS says the plugin can't be opened** (it is not notarised): run
`xattr -cr "/Library/Audio/Plug-Ins/VST3/Snap Chorus.vst3"` in Terminal (use the right path), then rescan.

**If the build fails:** open the failed run, click the red step, and send me the last 30 lines of the log.

## Look and window size

Same look as Phase Width 4 and AUTO AIUTO: hammertone enamel panel with scratches, bakelite knobs with engraved scales,
lamp-lit plate button and LED meters, all drawn in code (`Source/VintageArt.h`, shared unchanged with Phase Width 4).
The window resizes by dragging the grip in the bottom-right corner and the whole panel scales with it.

## Running the audio tests yourself (optional, needs a C++ compiler)
`cd tests && g++ -O2 -std=c++17 -I../Source test_dsp.cpp -o test_dsp && ./test_dsp`

The tests check: depth 0 and bypass are bit-exact unity; the copy measures x0.96 in the slow half and x1.04 in the fast
half (left and right opposite); no click at the snap; SPEED sets the snap rate; heavy control changes stay finite and bounded.
