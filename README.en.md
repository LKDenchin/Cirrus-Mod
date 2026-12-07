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

On top of the official API, Cirrus-Mod adds a source fallback: when a song is unlicensed, region-locked, or only available as a preview clip, the client looks up the same track on other music platforms and plays it from a third-party source.

![Home](packaging/screenshots/home-dark.png)

| Side player | Player page (Material) |
| ----- | ---------------- |
| Side player | Player page (Material) |

## Features

### Third-party sources

Manage whether the feature is enabled under **Settings › Playback › Third-party sources**, and reorder the sources there.

Platforms integrated so far:

| Platform | Search | Playback address |
| ---- | -- | ----- |
| kuwo | Yes | Yes |
| kugo | Yes | Endpoint no longer functional |

### Playback

- Streaming playback while downloading, accurate seeking, and a song cache with a configurable size cap.
- Quality selection and loudness normalization.
- Gapless transitions between songs, or smart crossfade that matches tempo and key.

### Library and discovery

- Recommended playlists, playlist categories, charts, artists, new albums, daily recommendations and personal FM.
- Search across songs, artists, albums, playlists, podcasts and audio.
- Created and collected playlists, liked music, collected albums and artists, recently played, and listening ranking.

### Cloud drive

Play and browse the songs in your cloud drive, check its usage, and upload local music.

### Player page and side player

- Two styles: a flowing background that follows the cover art, or a full-page Material layout that takes its colors from the cover.
- Word-by-word lyrics with translation and romanization, and a reorderable play queue.
- The floating player bar can dock to the right of the window, showing the cover, transport controls, and either lyrics or the upcoming songs; its buttons are configurable.

### Everything else

- **Podcasts**: play episodes and audio tracks, with listening history synced to NetEase Cloud Music.
- **Listen together**: listen to the same playlist with a friend (on the NetEase Cloud Music app or on Cirrus-Mod).
- **Listening history**: syncs recently played, listening ranking and listening footprints.
- **Sharing**: copy links to playlists, albums, artists, podcasts, users or songs.
- **Sign-in**: QR code, phone number (verification code or password) and email.
- **Desktop integration**:
  - Media keys, system media control and a tray icon.
  - "Open in client" links on the web are supported.
  - Playback state and timed lyrics can be exposed to desktop lyrics, status bar and similar programs (see [below](#reading-playback-state)).
  - Colors follow the cover art or a theme color of your choice, in both light and dark.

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

## Where data is stored

Note: the paths below are for Linux.

| Content | Location |
| ----------- | ---------------------------------- |
| Settings | `~/.config/Cirrus/` |
| Play queue, local listening history | `~/.local/share/Cirrus/` |
| Cover and song cache | `~/.cache/Cirrus/` (clearable under Settings › Storage) |
| Logs | `~/.local/state/Cirrus/logs/` |
| Session | System keychain, entry `com.guang233.Cirrus` |

The source fallback settings are written to the `playback` section of `~/.config/Cirrus/Cirrus.conf`:

| Key | Meaning |
| --------------------- | --------------- |
| `thirdPartySources`   | Master switch for the source fallback |
| `thirdPartyPlatforms` | Enabled platforms, in the order they are tried |
| `thirdPartyOrder`     | Display order of all platforms, including the disabled ones |

## Third-party source logs

The log category is `cirrus.playback`:

```bash
tail -f ~/.local/state/Cirrus/logs/$(ls -t ~/.local/state/Cirrus/logs/ | head -1) \
    | grep -E "fallback|source\."
```

| Event | Meaning |
| -------------------------------- | ----------------------- |
| `stream.fallback_needed`         | The official source was judged unusable; fallback begins |
| `source.found`                   | A platform matched, with the name in the `platform` field |
| `stream.fallback_resolved`       | An address was obtained and its size verified |
| `stream.fallback_truncated`      | The address's size does not fit the track length and was rejected |
| `stream.fallback_details_failed` | Fetching the song details failed |
| `stream.fallback_no_metadata`    | The details lack what matching needs |
| `stream.fallback_unsafe`         | The address the platform returned is not on an allowed host |
| `stream.fallback_probe_failed`   | Probing the file size failed |
| `source.timeout`                 | The platform endpoint timed out |

## Reading playback state

After turning on Settings › Window and system › Provide playback state to other programs on Linux, other programs running as the same user can read over a local Unix socket:

- The current song (title, artists, album), its position and playback state;
- Lyrics: original text, translation and romanization, per line and per word.

```bash
python3 tools/now-playing/cirrus_now_playing.py          # one line per song title, one per lyric line
python3 tools/now-playing/cirrus_now_playing.py --once   # print a single snapshot (JSON)
```

## Reporting issues

Report issues on [Issues](https://github.com/LKDenchin/Cirrus-Mod/issues). For playback failures or content that will not load, generate a diagnostic bundle under **Settings › Diagnostics** and attach it: the bundle contains logs and system information. Please do not ask questions that lead nowhere while the problem is still unclear.

## Notice

- Cirrus-Mod is an unofficial client and has no affiliation with, authorization from, or endorsement by NetEase Cloud Music or NetEase Inc. "NetEase Cloud Music" is a trademark of NetEase Inc.
- Copyright in music, lyrics, cover art and other content belongs to NetEase Cloud Music and the respective rights holders. This project does not provide, store or distribute that content.
- The source fallback issues its requests locally from the client and uploads no account information. Enabling it means you acknowledge and agree to the terms of service of the platforms involved.
- This project is for study and personal use only; do not use it commercially.

## Acknowledgements

- [Guang233/CirrusMusic](https://github.com/Guang233/CirrusMusic): the base of this project.
- [end-4/dots-hyprland](https://github.com/end-4/dots-hyprland) (illogical-impulse): many interface controls borrow from its design.
- [NeteaseCloudMusicApiEnhanced/api-enhanced](https://github.com/NeteaseCloudMusicApiEnhanced/api-enhanced): the source of most API endpoints used here.
- [unlock-music/unblockneteasemusic](https://github.com/unlock-music/unblockneteasemusic): reference for the Kuwo encrypted endpoint.

## License

[MIT](LICENSE)
