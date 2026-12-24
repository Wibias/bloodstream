# Bloodstream

Lightweight native **Blood** alternative to Streamlink on Windows x64 — zero Python runtime, audited Windows Schannel TLS (`winhttp.dll`), Windows CNG AES-128-CBC (`bcrypt.dll`), low-latency HLS & DASH support, built-in Twitch stitched-ad filtering, and Streamlink-compatible CLI flags (designed as a general-purpose tool and drop-in backend for **Rillmux**).

## Supported Plugins

- **Twitch** (`https://twitch.tv/<channel>`, bare `<channel>`, VOD `https://twitch.tv/videos/<id>`, or Clip `https://clips.twitch.tv/<slug>` / `https://twitch.tv/<channel>/clip/<slug>`) — GQL `PlaybackAccessToken` + Usher HLS, GQL `VideoAccessToken_Clip` signed MP4 clips, `--twitch-low-latency`, `--twitch-supported-codecs` (H.264 / HEVC / AV1), `--twitch-api-header`, built-in stitched-ad filtering, automatic token refresh/reconnect
- **YouTube Live & VOD** (`youtube.com/watch?v=...`, `youtu.be/...`, `youtube.com/live/...`, `youtube.com/@handle/live`) — EU consent cookie handling, live `hlsManifestUrl` + InnerTube fallback, and VOD `streamingData.formats` / `adaptiveFormats` extraction
- **Kick** (`https://kick.com/<channel>`) — Kick v2 channel API `playback_url` HLS extraction
- **Generic HLS** (`https://.../playlist.m3u8`, `hls://...`, `hlsvariant://...`) — master & media M3U8, relative URIs, VOD `#EXT-X-ENDLIST`, fMP4 `#EXT-X-MAP`, `#EXT-X-BYTERANGE`, `#EXT-X-KEY` (AES-128-CBC via Windows CNG), LL-HLS `#EXT-X-PART`, separate `#EXT-X-MEDIA:TYPE=AUDIO` tracks
- **DASH** (`https://.../manifest.mpd`, `dash://...`) — native `<SegmentTemplate>` / `<SegmentTimeline>` live & VOD streaming plus `<BaseURL>` representations with optional `ffmpeg` remuxing
- **Direct HTTP Progressive** (`httpstream://...` or direct `.mp4` / `.ts` / `.flv` / `.mkv` / `.webm` URLs) — zero-copy 32 KiB chunked streaming across player, stdout, loopback HTTP, and file recording

## Benchmark (Windows 11 x64, live Twitch `bobross` `720p`)

| Metric | Streamlink (Python) | Bloodstream (Blood `0.0.22`) | Difference |
|---|---:|---:|---|
| Binary / Runtime | `streamlinkw.exe` + Python runtime (~80–120 MB, 2 processes) | **1 standalone `.exe` (~573 KB)**, 1 process | **>99% smaller** |
| Startup + Resolve (`--stream-url`, 3 runs) | **2,256 ms** median | **609 ms** median (`732 ms` cold `--list-streams -j`) | **3.7× faster (−73%)** |
| Live Streaming RAM (Working Set) | **69.66 MB** | **12.16–14.73 MB** | **~5× less RAM** |
| Live Streaming Private Memory (Commit) | **51.74 MB** | **4.67–5.82 MB** | **~10× less RAM** |
| Active CPU (5s download, ~2.6 MB video) | — | **15.62 ms** (`0.020%` total CPU) | negligible |

## Packages

- `bs_win` — Native Windows HTTP (`winhttp.dll` with HTTP/2 ALPN, session pooling, proxy/header/cookie/timeout config, 32 KiB chunked streaming, 4-slot parallel prefetch ring buffer), loopback HTTP server (`ws2_32.dll`), Win32 file/pipe I/O, and Windows CNG AES-128-CBC (`bcrypt.dll`)
- `bs_hls` — Pure Blood HLS (M3U8) parser (`#EXT-X-MAP`, `#EXT-X-BYTERANGE`, `#EXT-X-KEY`, `#EXT-X-ENDLIST`, `#EXT-X-PART`, `#EXT-X-MEDIA:TYPE=AUDIO`), relative URL resolver, quality fallback selector, and Twitch stitched-ad filter
- `bs_dash` — Pure Blood DASH (`.mpd` / `dash://`) manifest parser (`<BaseURL>`, `<SegmentTemplate>`, `<SegmentTimeline>`)
- `bs_generic` — Generic `.m3u8` / `hls://` / `hlsvariant://` plugin
- `bs_twitch` — Twitch live, VOD, and Clip GQL + Usher plugin
- `bs_kick` — Kick.com plugin
- `bs_youtube` — YouTube Live & VOD plugin
- `bs_cli` — Streamlink-compatible CLI binary (`bloodstream.exe`) + direct HTTP progressive streaming

## Build & Test (Windows x64, Blood `0.0.22`)

```powershell
# Inside VS 2022 Developer Prompt with LLVM Clang 16+ & Blood 0.0.22 on PATH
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
