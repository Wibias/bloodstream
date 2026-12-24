# Bloodstream

Lightweight native **Blood** alternative to Streamlink on Windows x64 — zero Python runtime, audited Windows Schannel TLS (`winhttp.dll`), Windows CNG AES-128-CBC (`bcrypt.dll`), low-latency HLS & DASH support, built-in Twitch stitched-ad filtering, and Streamlink-compatible CLI flags (designed as a general-purpose tool and drop-in backend for **Rillmux**).

## Supported Plugins

- **Twitch** (`https://twitch.tv/<channel>`, bare `<channel>`, or VOD `https://twitch.tv/videos/<id>`) — GQL `PlaybackAccessToken` + Usher HLS, `--twitch-low-latency`, `--twitch-supported-codecs` (H.264 / HEVC / AV1), `--twitch-api-header`, built-in stitched-ad filtering, automatic token refresh/reconnect
- **YouTube Live** (`youtube.com/watch?v=...`, `youtu.be/...`, `youtube.com/live/...`, `youtube.com/@handle/live`) — EU consent cookie handling + `hlsManifestUrl` / InnerTube fallback
- **Kick** (`https://kick.com/<channel>`) — Kick v2 channel API `playback_url` HLS extraction
- **Generic HLS** (`https://.../playlist.m3u8`, `hls://...`, `hlsvariant://...`) — master & media M3U8, relative URIs, VOD `#EXT-X-ENDLIST`, fMP4 `#EXT-X-MAP`, `#EXT-X-BYTERANGE`, `#EXT-X-KEY` (AES-128-CBC via Windows CNG), separate `#EXT-X-MEDIA:TYPE=AUDIO` tracks
- **DASH** (`https://.../manifest.mpd`, `dash://...`) — MPD video/audio `<Representation>` parsing with optional `ffmpeg` remuxing

## Benchmark (Windows 11 x64, live Twitch `bobross` `720p`)

| Metric | Streamlink (Python) | Bloodstream (Blood `0.0.21`) | Difference |
|---|---:|---:|---|
| Binary / Runtime | `streamlink.exe` + Python runtime (2 processes) | **1 binary (~430 KB)**, 1 process | **~99.5% smaller** |
| Startup + Resolve (`--stream-url`, 3 runs) | **2,256 ms** median | **609 ms** median | **3.7× faster (−73%)** |
| Live Streaming RAM (Working Set, 5s) | **69.66 MB** | **12.16 MB** | **5.7× less RAM (−82.5%)** |
| Live Streaming Private Memory (Commit) | **51.74 MB** | **4.67 MB** | **11.1× less RAM (−91.0%)** |
| Active CPU (5s download, ~2.6 MB video) | — | **15.62 ms** (`0.020%` total CPU) | negligible |

## Packages

- `bs_win` — Native Windows HTTP (`winhttp.dll` with session pooling, proxy/header/cookie/timeout config, 32 KiB chunked streaming, 1-slot parallel lookahead prefetch), loopback HTTP server (`ws2_32.dll`), Win32 file/pipe I/O, and Windows CNG AES-128-CBC (`bcrypt.dll`)
- `bs_hls` — Pure Blood HLS (M3U8) parser (`#EXT-X-MAP`, `#EXT-X-BYTERANGE`, `#EXT-X-KEY`, `#EXT-X-ENDLIST`, `#EXT-X-MEDIA:TYPE=AUDIO`), relative URL resolver, quality fallback selector, and Twitch stitched-ad filter
- `bs_dash` — Pure Blood DASH (`.mpd` / `dash://`) manifest parser
- `bs_generic` — Generic `.m3u8` / `hls://` / `hlsvariant://` plugin
- `bs_twitch` — Twitch live & VOD GQL + Usher plugin
- `bs_kick` — Kick.com plugin
- `bs_youtube` — YouTube Live plugin
- `bs_cli` — Streamlink-compatible CLI binary (`bloodstream.exe`)

## Build & Test (Windows x64, Blood `0.0.21`)

```powershell
# Inside VS 2022 Developer Prompt with LLVM Clang 16+ & Blood 0.0.21 on PATH
$env:BLOOD_CC = "C:\Program Files\LLVM\bin\clang.exe"
blood check --all-errors
blood lint
blood test
blood build bs_cli.main --opt 3 --lto thin -o target\bloodstream.exe
```

## Usage

```powershell
# List qualities (plain text or structured JSON)
bloodstream --list-streams https://twitch.tv/bobross
bloodstream --json --list-streams https://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8

# Play in mpv with Twitch Enhanced Broadcasting codecs & low latency
bloodstream --twitch-low-latency --twitch-supported-codecs h264,h265,av1 --player mpv --player-args "--hwdec=auto" https://twitch.tv/bobross 1080p60,720p60,worst

# Watch AND record simultaneously (with optional duration limit)
bloodstream --record recording.ts --hls-duration 00:30:00 https://twitch.tv/bobross best

# Record directly to disk (protects existing files unless -f/--force is passed)
bloodstream -o vod.ts --hls-start-offset 00:05:00 https://twitch.tv/videos/123456789 best

# Rillmux Fast-Start mode (loopback HTTP server)
bloodstream --twitch-low-latency --player-external-http --player-external-http-interface 127.0.0.1 --player-external-http-port 54321 https://twitch.tv/bobross 1080p60,720p60,worst

# Direct HLS passthrough to mpv
bloodstream --player-passthrough hls https://cdn.example.com/live/master.m3u8 best
```

## Configuration

Bloodstream automatically reads `%APPDATA%\bloodstream\config` when `--config` is not explicitly provided:

```ini
twitch-low-latency
twitch-supported-codecs=h264,h265,av1
hls-live-edge=2
hls-segment-attempts=3
```

## License

MIT — see [LICENSE](LICENSE). Built with [Blood](https://github.com/anomalyco/blood) (MIT).
