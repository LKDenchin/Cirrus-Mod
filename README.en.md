<p align="center"><img src="ui/app/icons/cirrus-256.png" width="128" alt="Cirrus-Mod"></p>

<p align="center">
  <a href="https://github.com/LKDenchin/Cirrus-Mod/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/LKDenchin/Cirrus-Mod?style=flat-square&logo=github" /></a>
  <a href="https://www.qt.io/"><img alt="Qt" src="https://img.shields.io/badge/Qt-6.10%2B-41CD52?style=flat-square&logo=qt&logoColor=white" /></a>
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/license-MIT-blue?style=flat-square" /></a>
</p>

<h1 align="center">Cirrus-Mod</h1>

<p align="center">English | <a href="README.md">简体中文</a></p>

---

Cirrus-Mod is an unofficial desktop client for NetEase Cloud Music, written in C++ and Qt Quick and built for Linux first. It streams, caches and plays music with its own audio engine, shows word-by-word lyrics, and keeps your playlists, likes and listening history in sync with your NetEase account. The interface follows Material 3 Expressive and works fully from the keyboard.

On top of the official API, Cirrus-Mod adds a source fallback: when a song is unlicensed, region-locked, or only available as a preview clip, the client looks up the same track on other music platforms and plays the full recording from there.

![Home](packaging/screenshots/home-dark.png)

| Side player | Player page (Material) |
| --- | --- |
| ![Side player](packaging/screenshots/side-player.png) | ![Player page (Material)](packaging/screenshots/player-material.png) |

## Features

### Third-party sources

When the official API cannot deliver a full recording, the client falls back in four steps:

1. Request the song details from the official API to get its title, artists and duration.
2. Search the enabled platforms with that information.
3. Validate every candidate against the requested song, then request a playback address for the ones that pass.
4. Probe the file size and hand the address to the playback engine once it is consistent with the track length.

The fallback triggers in two situations: the official API returns no playback address, or the address it returns carries a preview range. Whenever the official API can supply a full track, it is used, so audio quality and play counts are unaffected.

Validation compares three things at once:

| Field | Rule |
| --- | --- |
| Title | Equal after stripping bracketed annotations, separators and case, or one contains the other |
| Artists | Any of the wanted artists matches after normalization |
| Duration | Within 15 seconds, or within 5% of the original track |

When several candidates pass, the one with the closest duration wins.

The platform list and the order they are tried in live under **Settings › Playback › Third-party sources**: tick to enable, move up or down to reorder. The order is kept for disabled platforms as well, so re-enabling one puts it back where it was.

Platforms integrated so far:

| Platform | Search | Playback address |
| --- | --- | --- |
| Kuwo | Yes | Yes |
| Kugou | Yes | Endpoint no longer functional |

Kuwo is reached through the encrypted `mobi.kuwo.cn` endpoint. Its query parameters are DES-ECB encrypted with a fixed key, and the bit order is the reverse of the usual convention, so the project carries its own implementation (`src/infrastructure/thirdparty/kw_des.cpp`) rather than depending on an external crypto library.

### Playback

- An audio engine of its own: streaming download, sample-accurate seeking, and a song cache with a configurable size cap.
- Quality selection and loudness normalization.
- Gapless transitions between songs, or smart crossfade that matches tempo and key.

### Library and discovery

- Recommended playlists, playlist categories, charts, artists, new albums, daily recommendations and personal FM.
- Search across songs, artists, albums, playlists, podcasts and audio.
- Created and collected playlists, liked music, collected albums and artists, recently played, and listening ranking.

### Cloud drive

Play and browse the songs in your cloud drive and check its usage; upload local music (drag it straight in, files the server already has are uploaded instantly), delete, correct and unlink.

### Player page and side player

- Two styles: a flowing background that follows the cover art, or a full-page Material layout that takes its colors from the cover.
- Word-by-word lyrics with translation and romanization, and a reorderable play queue.
- The floating player bar can dock to the right of the window, showing the cover, transport controls, and either lyrics or the upcoming songs; its buttons are configurable.

### Everything else

- **Podcasts**: play episodes and audio tracks, with listening history synced to NetEase Cloud Music.
- **Listen together**: share a playlist with a friend (on the NetEase app or on Cirrus-Mod) and keep track changes, pauses and seeks in sync.
- **Listening history**: syncs recently played, listening ranking and listening footprints, plus a local statistics dashboard.
- **Sharing**: copy links to playlists, albums, artists, podcasts, users or songs, with a customizable message.
- **Sign-in**: QR code, phone number (verification code or password) and email; the session is stored in the system keychain.
- **Desktop integration**:
  - Media keys and system media control (MPRIS), tray icon, single instance.
  - "Open in client" links on the web are handed to Cirrus-Mod.
  - Playback state and timed lyrics can be exposed to desktop lyrics, status bar and similar programs (see [below](#exposing-playback-state-to-other-programs)).
  - Colors follow the cover art or a theme color of your choice, in both light and dark.

## Installation

Download from [Releases](https://github.com/LKDenchin/Cirrus-Mod/releases):

| System | File | Install |
| --- | --- | --- |
| Ubuntu 22.04 / Debian 12 and newer | `cirrus_<version>_amd64.deb` | `sudo apt install ./cirrus_<version>_amd64.deb` |
| Other Linux (x86_64, glibc ≥ 2.35) | `Cirrus-<version>-x86_64.AppImage` | `chmod +x Cirrus-*.AppImage`, then run it |
| Windows 10 / 11 | `Cirrus-<version>-windows-x64-setup.exe` | Run the installer, or use the portable zip |
| macOS 15 and newer (Apple Silicon) | `Cirrus-<version>-macos-arm64.dmg` | Open the dmg and drag the app into Applications |

The deb and AppImage bundles ship their own Qt and FFmpeg, so they do not depend on the system versions.

On Arch Linux, build and install with the [PKGBUILD](packaging/aur/PKGBUILD) in this repository:

```bash
git clone https://github.com/LKDenchin/Cirrus-Mod.git
cd Cirrus-Mod/packaging/aur && makepkg -si
```

## Building from source

Requirements:

- CMake 3.24+, Ninja, and a C++20 compiler (GCC 12 or newer, or a recent Clang)
- Qt 6.10+: Core, Gui, Qml, Quick, Multimedia, Network, Sql, DBus, ShaderTools, plus the Wayland and Image Formats modules
- OpenSSL 3, zlib, zstd, FFmpeg (libavcodec, libavformat, libswresample), and [QtKeychain](https://github.com/frankosterfeld/qtkeychain) (Qt 6 build)

On Arch Linux:

```bash
sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-multimedia qt6-wayland \
    qt6-imageformats qt6-shadertools qtkeychain-qt6 ffmpeg openssl zlib zstd
```

Configure, build and run:

```bash
cmake --preset linux-release
cmake --build --preset linux-release --target appCirrusMusic
./build/linux-release/appCirrusMusic
```

If Qt came from the official installer, copy `CMakeUserPresets.json.example` to `CMakeUserPresets.json`, fill in the Qt path and use the `linux-release-local` preset instead. Development, tests and code layout are covered in [CONTRIBUTING.md](CONTRIBUTING.md); packaging is covered in [packaging/README.md](packaging/README.md).

## Where data is stored

The paths below are for Linux; on Windows and macOS they live under the system's user data directory.

| Content | Location |
| --- | --- |
| Settings | `~/.config/Cirrus/` |
| Play queue, local listening history | `~/.local/share/Cirrus/` |
| Cover and song cache | `~/.cache/Cirrus/` (clearable under Settings › Storage) |
| Logs | `~/.local/state/Cirrus/logs/` |
| Session | System keychain, entry `com.guang233.Cirrus` |

The source fallback settings are written to the `playback` section of `~/.config/Cirrus/Cirrus.conf`:

| Key | Meaning |
| --- | --- |
| `thirdPartySources` | Master switch for the source fallback |
| `thirdPartyPlatforms` | Enabled platforms, in the order they are tried |
| `thirdPartyOrder` | Display order of all platforms, including the disabled ones |

## Source fallback logs

Every step of the fallback chain is logged under the `cirrus.playback` category:

```bash
tail -f ~/.local/state/Cirrus/logs/$(ls -t ~/.local/state/Cirrus/logs/ | head -1) \
    | grep -E "fallback|source\."
```

| Event | Meaning |
| --- | --- |
| `stream.fallback_needed` | The official source was judged unusable; fallback begins |
| `source.found` | A platform matched, with the name in the `platform` field |
| `stream.fallback_resolved` | An address was obtained and its size verified |
| `stream.fallback_truncated` | The address's size does not fit the track length and was rejected |
| `stream.fallback_details_failed` | Fetching the song details failed |
| `stream.fallback_no_metadata` | The details lack what matching needs |
| `stream.fallback_unsafe` | The address the platform returned is not on an allowed host |
| `stream.fallback_probe_failed` | Probing the file size failed |
| `source.timeout` | The platform endpoint timed out |

## Exposing playback state to other programs

After turning on Settings › Window and system › Provide playback state to other programs on Linux, other programs running as the same user can read over a local Unix socket:

- The current song (title, artists, album), its position and playback state;
- Lyrics: original text, translation and romanization, each available per line and per word, along with the line and word being sung.

The interface is read-only and cannot control playback (use MPRIS for that), and it issues no additional network requests. It suits desktop lyrics, waybar/polybar modules, OBS overlays and the like. The protocol and a sample client that uses only the Python standard library are in [tools/now-playing](tools/now-playing/README.md):

```bash
python3 tools/now-playing/cirrus_now_playing.py          # one line per song title, one per lyric line
python3 tools/now-playing/cirrus_now_playing.py --once   # print a single snapshot (JSON)
```

## Reporting issues

Report issues on [Issues](https://github.com/LKDenchin/Cirrus-Mod/issues). For playback failures or content that will not load, generate a diagnostic bundle under **Settings › Diagnostics** and attach it: it contains logs and system information, and no account credentials.

## Notice

- Cirrus-Mod is an unofficial client and has no affiliation with, authorization from, or endorsement by NetEase Cloud Music or NetEase Inc. "NetEase Cloud Music" is a trademark of NetEase Inc.
- Copyright in music, lyrics, cover art and other content belongs to NetEase Cloud Music and the respective rights holders. This project does not provide, store or distribute that content; it only plays the songs your account is already entitled to play.
- The source fallback issues its requests locally from the client and uploads no account information. Enabling it means you acknowledge and agree to the terms of service of the platforms involved.
- This project is for study and personal use only; do not use it commercially.

## Acknowledgements

- [Guang233/CirrusMusic](https://github.com/Guang233/CirrusMusic): the base of this project.
- [end-4/dots-hyprland](https://github.com/end-4/dots-hyprland) (illogical-impulse): many interface controls borrow from its design.
- [NeteaseCloudMusicApiEnhanced/api-enhanced](https://github.com/NeteaseCloudMusicApiEnhanced/api-enhanced): the source of most API endpoints used here.
- [unlock-music/unblockneteasemusic](https://github.com/unlock-music/unblockneteasemusic): reference for the Kuwo encrypted endpoint.

## License

[MIT](LICENSE). Third-party software bundled with the installers (Qt, FFmpeg, QtKeychain, the MiSans typeface, Material Symbols and others) and their licenses are listed in [packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md).
