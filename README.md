# Bloodstream

Lightweight native **Blood** replacement for Streamlink on Windows x64 — zero Python runtime, audited Windows Schannel TLS (`winhttp.dll`), low-latency HLS support, built-in Twitch stitched-ad filtering, and Streamlink-compatible CLI flags (built as a general-purpose tool and drop-in backend for **Rillmux**).

## Supported Plugins

- **Twitch** (`https://twitch.tv/<channel>` or bare `<channel>`) — GQL `PlaybackAccessToken` + Usher HLS, `--twitch-low-latency`, built-in stitched-ad filtering
- **YouTube Live** (`youtube.com/watch?v=...`, `youtu.be/...`, `youtube.com/live/...`, `youtube.com/@handle/live`) — native `hlsManifestUrl` extraction
- **Kick** (`https://kick.com/<channel>`) — Kick v2 channel API `playback_url` HLS extraction *(note: may return HTTP 403 when Cloudflare anti-bot protection is active)*
- **Generic HLS** (`https://.../playlist.m3u8`, `hls://...`, `hlsvariant://...`) — master & media M3U8 playlists with relative URI resolution

## Benchmark (Windows 11 x64, live Twitch `bobross` `720p`)

| Metric | Streamlink (Python) | Bloodstream (Blood `0.0.21`) | Difference |
|---|---:|---:|---|
| Binary / Runtime | `streamlink.exe` + Python runtime (2 processes) | **1 binary (~270 KB)**, 1 process | **~99.7% smaller** |
| Startup + Resolve (`--stream-url`, 3 runs) | **2,256 ms** median | **609 ms** median | **3.7× faster (−73%)** |
| Live Streaming RAM (Working Set) | **69.66 MB** | **16.02 MB** | **4.3× less RAM (−77%)** |
| Live Streaming Private Memory | **51.74 MB** | **8.36 MB** | **6.2× less RAM (−84%)** |

## Packages

- `bs_win` — Native Windows HTTP (`winhttp.dll` with persistent session pooling) and binary player stdin piping (`CreatePipe` + `CreateProcessW`)
- `bs_hls` — Pure Blood HLS (M3U8) master/media playlist parser, relative URL resolver, quality selector, and Twitch stitched-ad filter
- `bs_generic` — Generic `.m3u8` / `hls://` / `hlsvariant://` plugin
- `bs_twitch` — Twitch GQL + Usher plugin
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
blood build bs_cli.main -o target\bloodstream.exe
```

## Usage

```powershell
# Twitch (list qualities, resolve URL, or play in mpv)
bloodstream --list-streams https://twitch.tv/bobross
bloodstream --twitch-low-latency --player mpv --player-args "--hwdec=auto" https://twitch.tv/bobross best

# YouTube Live
bloodstream --list-streams https://www.youtube.com/@LofiGirl/live
bloodstream --stdout https://www.youtube.com/watch?v=jfKfPfyJRdk best | mpv -

# Kick
bloodstream --list-streams https://kick.com/xqc

# Generic HLS (.m3u8 / hls://)
bloodstream --list-streams https://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8
bloodstream --stdout hls://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8 best | mpv -

# Rillmux Fast-Start mode (loopback HTTP server)
bloodstream --twitch-low-latency --player-external-http --player-external-http-interface 127.0.0.1 --player-external-http-port 54321 https://twitch.tv/bobross 1080p60,720p60,worst
```

## License

MIT — see [LICENSE](LICENSE). Built with [Blood](https://github.com/anomalyco/blood) (MIT).

