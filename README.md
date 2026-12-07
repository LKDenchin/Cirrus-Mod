<p align="center"><img src="ui/app/icons/cirrus-256.png" width="128" alt="Cirrus-Mod"></p>

<p align="center">
  <a href="https://github.com/LKDenchin/Cirrus-Mod/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/LKDenchin/Cirrus-Mod?style=flat-square&logo=github" /></a>
  <a href="https://www.qt.io/"><img alt="Qt" src="https://img.shields.io/badge/Qt-6.10%2B-41CD52?style=flat-square&logo=qt&logoColor=white" /></a>
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/license-MIT-blue?style=flat-square" /></a>
</p>

<h1 align="center">Cirrus-Mod</h1>

<p align="center"><a href="README.en.md">English</a> | 简体中文</p>

---

Cirrus-Mod 是网易云音乐的第三方桌面客户端，用 C++ 和 Qt Quick 编写，优先面向 Linux。它自带音频引擎，负责流式下载、缓存和播放，支持逐字歌词，歌单、收藏和听歌记录与网易云账号同步。界面遵循 Material 3 Expressive，全部操作可用键盘完成。

在官方接口之上，Cirrus-Mod 增加了一套音源回退机制：当歌曲无版权、地区受限，或只返回试听片段时，客户端会到其他音乐平台查找同一首歌，用那里的完整音源播放。

![首页](packaging/screenshots/home-dark.png)

| 侧边播放器 | 播放页（Material 风格） |
| --- | --- |
| ![侧边播放器](packaging/screenshots/side-player.png) | ![播放页（Material 风格）](packaging/screenshots/player-material.png) |

## 功能

### 第三方音源

官方接口拿不到完整音源时，客户端按以下流程回退：

1. 向官方接口请求歌曲详情，取得歌名、歌手和时长。
2. 用这些信息在已启用的平台上搜索。
3. 对每个候选做匹配校验，通过后取其播放地址。
4. 探测文件大小，确认与歌曲时长相符后交给播放引擎。

回退在两种情况下触发：官方接口没有返回播放地址，或者返回的地址带有试听区间标记。官方能给出完整音源时始终使用官方，不影响音质和播放统计。

匹配校验同时比较三项：

| 项目 | 规则 |
| --- | --- |
| 歌名 | 去除括号标注、分隔符和大小写差异后相等，或一方包含另一方 |
| 歌手 | 归一化后有任一歌手命中 |
| 时长 | 相差不超过 15 秒，或不超过原曲的 5% |

多个候选同时通过时，取时长最接近的一个。

平台清单和尝试顺序在 **设置 › 播放 › 第三方音源** 里管理：勾选启用，上下移动调整顺序。顺序对已停用的平台同样保留，重新启用后回到原位。

已接入的平台：

| 平台 | 搜索 | 播放地址 |
| --- | --- | --- |
| 酷我 | 支持 | 支持 |
| 酷狗 | 支持 | 接口已失效 |

酷我走 `mobi.kuwo.cn` 的加密接口。请求参数用 DES ECB 加密，密钥固定，位序与常规实现相反，因此项目内单独实现了一份（`src/infrastructure/thirdparty/kw_des.cpp`），不依赖外部密码库。

### 播放

- 自研音频引擎，边下边播、精确跳转，歌曲缓存可设上限。
- 音质选择、音量均衡。
- 歌曲之间无缝衔接，或用智能混音按节拍和调性过渡。

### 曲库与发现

- 推荐歌单、歌单分类、排行榜、歌手、新碟、每日推荐、私人 FM。
- 搜索歌曲、歌手、专辑、歌单、播客和声音。
- 创建和收藏的歌单、我喜欢的音乐、收藏的专辑和歌手、最近播放、听歌排行。

### 云盘

播放和查找云盘里的歌，查看已用空间；上传本地音乐（可直接拖入，服务器已有的文件秒传），删除、纠错、取消关联。

### 播放页与侧边播放器

- 两种风格：随封面变化的流光背景，或整页取封面颜色的 Material 风格。
- 逐字歌词、翻译和注音，可拖动排序的播放队列。
- 悬浮播放条可停靠到窗口右侧，显示封面、播放控制，以及歌词或接下来的歌曲；按钮可自定义。

### 其他

- **播客**：播放节目和声音，收听记录同步到网易云。
- **一起听**：与好友（网易云音乐 App 或 Cirrus-Mod）同步听同一份歌单，换歌、暂停、拖动进度互相同步。
- **听歌记录**：同步最近播放、听歌排行和听歌足迹，另有本地统计看板。
- **分享**：复制歌单、专辑、歌手、播客、用户或歌曲的链接，文案可自定义。
- **登录**：扫码、手机号（验证码或密码）、邮箱；登录状态保存在系统钥匙串。
- **桌面集成**：
  - 媒体键与系统媒体控制（MPRIS）、托盘、单实例。
  - 网页上的"在客户端打开"交给 Cirrus-Mod 处理。
  - 可将播放状态和带时间的歌词提供给桌面歌词、状态栏等程序（见[下文](#给其他程序读取播放状态)）。
  - 配色跟随封面或自选主题色，支持亮色与暗色。

## 安装

从 [Releases](https://github.com/LKDenchin/Cirrus-Mod/releases) 下载：

| 系统 | 文件 | 安装 |
| --- | --- | --- |
| Ubuntu 22.04 / Debian 12 及更新 | `cirrus_<版本>_amd64.deb` | `sudo apt install ./cirrus_<版本>_amd64.deb` |
| 其他 Linux（x86_64，glibc ≥ 2.35） | `Cirrus-<版本>-x86_64.AppImage` | `chmod +x Cirrus-*.AppImage`，然后直接运行 |
| Windows 10 / 11 | `Cirrus-<版本>-windows-x64-setup.exe` | 运行安装程序；或用免安装的 zip 包，解压即用 |
| macOS 15 及更新（Apple Silicon） | `Cirrus-<版本>-macos-arm64.dmg` | 打开 dmg，把应用拖进"应用程序" |

deb 和 AppImage 自带 Qt 和 FFmpeg，不依赖系统里的版本。

Arch Linux 可用仓库里的 [PKGBUILD](packaging/aur/PKGBUILD) 打包安装：

```bash
git clone https://github.com/LKDenchin/Cirrus-Mod.git
cd Cirrus-Mod/packaging/aur && makepkg -si
```

## 从源码构建

需要：

- CMake 3.24+、Ninja、支持 C++20 的编译器（GCC 12 及更新，或较新的 Clang）
- Qt 6.10+：Core、Gui、Qml、Quick、Multimedia、Network、Sql、DBus、ShaderTools，以及 Wayland 和 Image Formats 模块
- OpenSSL 3、zlib、zstd、FFmpeg（libavcodec、libavformat、libswresample）、[QtKeychain](https://github.com/frankosterfeld/qtkeychain)（Qt 6 版）

Arch Linux 上：

```bash
sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-multimedia qt6-wayland \
    qt6-imageformats qt6-shadertools qtkeychain-qt6 ffmpeg openssl zlib zstd
```

构建并运行：

```bash
cmake --preset linux-release
cmake --build --preset linux-release --target appCirrusMusic
./build/linux-release/appCirrusMusic
```

用 Qt 官方安装器装的 Qt：复制 `CMakeUserPresets.json.example` 为 `CMakeUserPresets.json`，填上 Qt 的路径，改用 `linux-release-local` 预设。开发、测试和代码结构见 [CONTRIBUTING.md](CONTRIBUTING.md)，打包见 [packaging/README.md](packaging/README.md)。

## 数据存放位置

以下是 Linux 上的位置；Windows 和 macOS 上在系统的用户数据目录里。

| 内容 | 位置 |
| --- | --- |
| 设置 | `~/.config/Cirrus/` |
| 播放队列、本地听歌记录 | `~/.local/share/Cirrus/` |
| 封面和歌曲缓存 | `~/.cache/Cirrus/`（可在 设置 › 存储 里清除） |
| 日志 | `~/.local/state/Cirrus/logs/` |
| 登录状态 | 系统钥匙串，名为 `com.guang233.Cirrus` |

音源回退相关的设置项写在 `~/.config/Cirrus/Cirrus.conf` 的 `playback` 段：

| 键 | 含义 |
| --- | --- |
| `thirdPartySources` | 音源回退总开关 |
| `thirdPartyPlatforms` | 已启用的平台，按尝试顺序排列 |
| `thirdPartyOrder` | 全部平台的显示顺序，含已停用的 |

## 音源回退的日志

回退链路的每一步都写入日志，分类为 `cirrus.playback`：

```bash
tail -f ~/.local/state/Cirrus/logs/$(ls -t ~/.local/state/Cirrus/logs/ | head -1) \
    | grep -E "fallback|source\."
```

| 事件 | 含义 |
| --- | --- |
| `stream.fallback_needed` | 判定官方音源不可用，开始回退 |
| `source.found` | 某平台匹配成功，带 `platform` 字段 |
| `stream.fallback_resolved` | 取得播放地址并确认文件大小 |
| `stream.fallback_truncated` | 地址的体积与歌曲时长不符，已拒绝 |
| `stream.fallback_details_failed` | 取得歌曲详情失败 |
| `stream.fallback_no_metadata` | 详情缺少匹配所需的信息 |
| `stream.fallback_unsafe` | 平台返回的地址不在允许的主机列表内 |
| `stream.fallback_probe_failed` | 探测文件大小失败 |
| `source.timeout` | 平台接口超时 |

## 给其他程序读取播放状态

在 Linux 上打开 设置 › 窗口与系统 › 向其他程序提供播放状态 后，同一用户的其他程序可以通过本机的 Unix 套接字读取：

- 正在播放的歌（歌名、歌手、专辑）、进度和播放状态；
- 歌词：原文、翻译、罗马音，各有逐行和逐字，还有当前唱到的行和字。

这个接口只读，不能控制播放（控制请用 MPRIS），也不会因此多发任何网络请求。适合用来做桌面歌词、waybar/polybar 的状态栏模块、OBS 叠加层等。协议说明和一个只用 Python 标准库的示例客户端见 [tools/now-playing](tools/now-playing/README.md)：

```bash
python3 tools/now-playing/cirrus_now_playing.py          # 每首歌一行标题，每句歌词一行
python3 tools/now-playing/cirrus_now_playing.py --once   # 打印一份快照（JSON）
```

## 反馈问题

在 [Issues](https://github.com/LKDenchin/Cirrus-Mod/issues) 报告问题。遇到播放失败、加载不出来之类的情况，请在 **设置 › 诊断** 里生成一个诊断包附上：里面有日志和系统信息，不含账号凭据。

## 声明

- Cirrus-Mod 是第三方客户端，与网易云音乐及网易公司没有任何关系，也未获得其授权或认可。"网易云音乐"是网易公司的商标。
- 音乐、歌词、封面等内容的版权归网易云音乐及各自的权利人所有。本项目不提供、不存储也不分发这些内容，只播放你的账号本来就能播放的歌曲。
- 音源回退功能仅在客户端本地发起请求，不会上传任何账号信息。启用该功能即表示你已知悉并同意各平台的服务条款。
- 本项目仅供学习和个人使用，请勿用于商业用途。

## 致谢

- [Guang233/CirrusMusic](https://github.com/Guang233/CirrusMusic)：本项目的基础。
- [end-4/dots-hyprland](https://github.com/end-4/dots-hyprland)（illogical-impulse）：界面里的许多控件借鉴了它的设计。
- [NeteaseCloudMusicApiEnhanced/api-enhanced](https://github.com/NeteaseCloudMusicApiEnhanced/api-enhanced)：本项目的大部分接口来源于此。
- [unlock-music/unblockneteasemusic](https://github.com/unlock-music/unblockneteasemusic)：酷我加密接口的实现参考。

## 许可证

[MIT](LICENSE)。安装包附带的第三方软件（Qt、FFmpeg、QtKeychain、MiSans 字体、Material Symbols 等）及其许可证见 [packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md)。
