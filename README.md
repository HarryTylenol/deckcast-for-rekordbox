<img src="docs/icon.svg" width="96" alt="">

# DeckCast for rekordbox

[English](README.md) · [한국어](README.ko.md) · [日本語](README.ja.md)

DeckCast adds two stacked rekordbox decks to OBS Studio on macOS and Windows (x64 preview). Show track titles, artists, BPM, key, remaining time and scrolling waveforms over your camera feed. It runs inside OBS without screen capture or a separate server.

![Two rekordbox decks over a DJ setup in the OBS preview](docs/obs-preview.jpg)

[View the overlay on its own](docs/deckcast.png)

## Install

### Windows x64 preview

[Download Windows x64 preview](https://github.com/HarryTylenol/deckcast-for-rekordbox/releases/download/v0.1.4-preview.1/DeckCast-Windows-x64-preview.zip) · [Install and check the overlay](windows/INSTALL.md#english) · [Build the ZIP](windows/BUILD.md)

The preview targets OBS Studio 33.0.1 x64. It uses Windows UI Automation and requires local DAT and EXT analysis files with unique filenames. Live Windows integration is unverified. The v0.1.3 release is macOS only.

### macOS

**Apple silicon · macOS 14 or later.** Tested with OBS Studio 33.0.1 and rekordbox 7.3.0.

1. Download [DeckCast-0.1.3-macOS-arm64.zip](https://github.com/HarryTylenol/deckcast-for-rekordbox/releases/download/v0.1.3/DeckCast-0.1.3-macOS-arm64.zip) and unzip it in Finder. The plugin is ad hoc signed and has no Apple notarization. If macOS blocks it, you can build it locally using the instructions below.
2. Finish streaming or recording and quit OBS. In Finder press **⇧⌘G**, paste `~/Library/Application Support/obs-studio/plugins/` and press Return. Create the `plugins` folder if necessary.
3. Copy **DeckCast.plugin** into that folder. Move any previous DeckCast or DeckScope plugin out first. They share a source ID to keep existing scenes working.
4. Allow OBS in **System Settings → Privacy & Security → Accessibility**, then reopen OBS. This grants access to all of OBS, so install only trusted plugins.
5. In rekordbox select **PERFORMANCE → 2Deck Horizontal** and load analyzed local tracks. Keep both titles and clocks visible. In OBS choose **Sources → + → DeckCast for rekordbox · Decks 1 + 2**.

Properties and connection messages follow the OBS language. English is the default, with Korean and Japanese available.

## Configure the overlay

- The source measures 1920 × 360. Choose a waveform window of 4–16 seconds. Turn off **Translucent background** for a transparent overlay.
- For 60 fps, choose **Settings → Video → Common FPS Values → 60**. This affects the whole OBS profile.
- If a deck is missing, reopen source properties to refresh the connection status. Select a recent collection XML exported from rekordbox and click **Reload library** if needed.

## How it works and limitations

- DeckCast reads titles and playback times from the main rekordbox window via macOS Accessibility. It smooths small timing differences against the OBS frame clock and jumps to large position changes. The 0.1-second clock can cause brief errors after pauses, scratching or seeking.
- It reads PWV5 waveforms and PQTZ beat grids from `~/Library/Pioneer/rekordbox/share/PIONEER/USBANLZ`. If analysis cannot be matched, it computes a waveform from the local file referenced by the XML, without a beat grid.
- The default XML is `~/Library/Pioneer/rekordbox/rekordbox.xml`. Without it, DeckCast matches titles to unique filenames in the analysis data. Missing artist tags leave an empty line. Long titles are truncated.
- Minimized windows, four decks, full-screen browser mode and streaming tracks are untested. DeckCast does not write to your tracks or database or start a stream or recording.

## Build and test

Install OBS at `/Applications/OBS.app`, Xcode Command Line Tools and Python 3. Run `bash build.sh test` from the repository root. The first build downloads public headers for OBS Studio 33.0.1 and SIMDe 0.8.2. Install `build/DeckCast.plugin` starting at step 2 above.

Tests check movement at 30 and 60 fps, render at least 180 dual-deck frames in libobs at 60 fps and verify localized controls. With analyzed local tracks and a collection XML, run `DECKCAST_TEST_LIBRARY=1 bash build.sh test`. The ignored `build/preview.png` may then contain your track information.
