<p align="center"><img src="ui/app/icons/cirrus-256.png" width="128" alt="Cirrus-Mod"></p>

<p align="center">  
  <a href="https://github.com/LKDenchin/Cirrus-Mod/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/LKDenchin/Cirrus-Mod?style=flat-square\&logo=github" /></a>  
  <a href="https://www.qt.io/"><img alt="Qt" src="https://img.shields.io/badge/Qt-6.10%2B-41CD52?style=flat-square\&logo=qt\&logoColor=white" /></a>  
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/license-MIT-blue?style=flat-square" /></a>  
</p>

<h1 align="center">Cirrus-Mod</h1>

<p align="center"><a href="README.en.md">English</a> | 简体中文</p>

---

Cirrus-Mod 是网易云音乐的第三方桌面客户端，用 C++ 和 Qt Quick 编写，优先面向 Linux。它自带音频引擎，负责流式下载、缓存和播放，支持逐字歌词，歌单、收藏和听歌记录与网易云账号同步。界面遵循 Material 3 Expressive，全部操作可用键盘完成。

在官方接口之上，Cirrus-Mod 增加了一套音源回退机制：当歌曲无版权、地区受限，或只返回试听片段时，客户端会到其他音乐平台查找同一首歌，用第三方音源播放。

![首页](packaging/screenshots/home-dark.png)

| 侧边播放器 | 播放页（Material 风格） |
| ----- | ---------------- |
| 侧边播放器 | 播放页（Material 风格） |

## 功能

### 第三方音源

在 **设置 › 播放 › 第三方音源** 里管理是否启用本功能，允许调整音源顺序。

已接入的平台：

| 平台   | 搜索 | 播放地址  |
| ---- | -- | ----- |
| kuwo | 支持 | 支持    |
| kugo | 支持 | 接口已失效 |

### 播放

- 支持边下边播、精确跳转，歌曲缓存可设上限。
- 音质选择、音量均衡。
- 歌曲之间无缝衔接，或用智能混音按节拍和调性过渡。

### 曲库与发现

- 推荐歌单、歌单分类、排行榜、歌手、新碟、每日推荐、私人 FM。
- 搜索歌曲、歌手、专辑、歌单、播客和声音。
- 创建和收藏的歌单、我喜欢的音乐、收藏的专辑和歌手、最近播放、听歌排行。

### 云盘

播放和查找云盘里的歌，查看已用空间，上传本地音乐。

### 播放页与侧边播放器

- 两种风格：随封面变化的流光背景，或整页取封面颜色的 Material 风格。
- 逐字歌词、翻译和注音，可拖动排序的播放队列。
- 悬浮播放条可停靠到窗口右侧，显示封面、播放控制，以及歌词或接下来的歌曲；按钮可自定义。

### 其他

- **播客**：播放节目和声音，收听记录同步到网易云。
- **一起听**：与好友（网易云音乐 App 或 Cirrus-Mod）听同一份歌单。
- **听歌记录**：同步最近播放、听歌排行和听歌足迹。
- **分享**：复制歌单、专辑、歌手、播客、用户或歌曲的链接。
- **登录**：扫码、手机号（验证码或密码）、邮箱。
- **桌面集成**：
  - 媒体键与系统媒体控制、系统托盘。
  - 支持链接网页上的"在客户端打开"。
  - 可将播放状态和带时间的歌词提供给桌面歌词、状态栏等程序（见[下文](#给其他程序读取播放状态)）。
  - 配色跟随封面或自选主题色，支持亮色与暗色。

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

## 数据存放位置

注：以下是 Linux 上的位置。

| 内容          | 位置                                 |
| ----------- | ---------------------------------- |
| 设置          | `~/.config/Cirrus/`                |
| 播放队列、本地听歌记录 | `~/.local/share/Cirrus/`           |
| 封面和歌曲缓存     | `~/.cache/Cirrus/`（可在 设置 › 存储 里清除） |
| 日志          | `~/.local/state/Cirrus/logs/`      |
| 登录状态        | 系统钥匙串，名为 `com.guang233.Cirrus`     |

音源回退相关的设置项在 `~/.config/Cirrus/Cirrus.conf` 的 `playback` 段：

| 键                     | 含义              |
| --------------------- | --------------- |
| `thirdPartySources`   | 音源回退总开关         |
| `thirdPartyPlatforms` | 已启用的平台，按尝试顺序排列  |
| `thirdPartyOrder`     | 全部平台的显示顺序，含已停用的 |

## 第三方音源日志

日志分类为 `cirrus.playback`：

```bash
tail -f ~/.local/state/Cirrus/logs/$(ls -t ~/.local/state/Cirrus/logs/ | head -1) \
    | grep -E "fallback|source\."
```

| 事件                               | 含义                      |
| -------------------------------- | ----------------------- |
| `stream.fallback_needed`         | 判定官方音源不可用，开始回退          |
| `source.found`                   | 某平台匹配成功，带 `platform` 字段 |
| `stream.fallback_resolved`       | 取得播放地址并确认文件大小           |
| `stream.fallback_truncated`      | 地址的体积与歌曲时长不符，已拒绝        |
| `stream.fallback_details_failed` | 取得歌曲详情失败                |
| `stream.fallback_no_metadata`    | 详情缺少匹配所需的信息             |
| `stream.fallback_unsafe`         | 平台返回的地址不在允许的主机列表内       |
| `stream.fallback_probe_failed`   | 探测文件大小失败                |
| `source.timeout`                 | 平台接口超时                  |

## 读取播放状态

在 Linux 上打开 设置 › 窗口与系统 › 向其他程序提供播放状态 后，同一用户的其他程序可以通过本机的 Unix 套接字读取：

- 正在播放的歌（歌名、歌手、专辑）、进度和播放状态；
- 歌词：原文、翻译、罗马音，逐行逐字。

```bash
python3 tools/now-playing/cirrus_now_playing.py          # 每首歌一行标题，每句歌词一行
python3 tools/now-playing/cirrus_now_playing.py --once   # 打印一份快照（JSON）
```

## 反馈问题

在 [Issues](https://github.com/LKDenchin/Cirrus-Mod/issues) 报告问题。遇到播放失败、加载不出来之类的情况，请在 **设置 › 诊断** 里生成一个诊断包附上：诊断包应当包含日志和系统信息。请不要在问题未明确时进行无用提问。

## 声明

- Cirrus-Mod 是第三方客户端，与网易云音乐及网易公司没有任何关系，也未获得其授权或认可。"网易云音乐"是网易公司的商标。
- 音乐、歌词、封面等内容的版权归网易云音乐及各自的权利人所有。本项目不提供、不存储也不分发这些内容。
- 音源回退功能仅在客户端本地发起请求，不会上传任何账号信息。启用该功能即表示你已知悉并同意各平台的服务条款。
- 本项目仅供学习和个人使用，请勿用于商业用途。

## 致谢

- [Guang233/CirrusMusic](https://github.com/Guang233/CirrusMusic)：本项目的基础。
- [end-4/dots-hyprland](https://github.com/end-4/dots-hyprland)（illogical-impulse）：界面里的许多控件借鉴了它的设计。
- [NeteaseCloudMusicApiEnhanced/api-enhanced](https://github.com/NeteaseCloudMusicApiEnhanced/api-enhanced)：本项目的大部分接口来源于此。
- [unlock-music/unblockneteasemusic](https://github.com/unlock-music/unblockneteasemusic)：酷我加密接口的实现参考。

## 许可证

[MIT](LICENSE)
