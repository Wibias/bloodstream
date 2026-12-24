# Changelog

All notable changes to **Bloodstream** are documented in this file.

## [0.1.0] - 2026-12-24

### Added
- **Core Streaming Engine (`bs_win`, `bs_hls`):**
  - Audited Windows Schannel HTTPS (`winhttp.dll`) with persistent session pooling and 32 KiB chunked streaming (`12.16 MB` Working Set / `4.67 MB` Private Memory live on Twitch).
  - 1-slot parallel lookahead segment prefetcher (`--stream-segment-threads > 1`) and configurable per-segment retries (`--hls-segment-attempts`).
  - Full HLS M3U8 support: `#EXT-X-MAP` (fMP4/CMAF), `#EXT-X-BYTERANGE`, `#EXT-X-KEY` (AES-128-CBC via Windows CNG `bcrypt.dll`), `#EXT-X-ENDLIST` (VODs), `#EXT-X-MEDIA:TYPE=AUDIO`, relative URL resolution, comma-separated quality fallback lists, and Twitch stitched-ad filtering.
- **Plugins:**
  - **Twitch** (`bs_twitch`): Live streams + VODs (`twitch.tv/videos/<id>`), `--twitch-low-latency`, `--twitch-supported-codecs`, `--twitch-api-header`, automatic playback token refresh & reconnect.
  - **YouTube Live** (`bs_youtube`): EU consent cookie handling + `hlsManifestUrl` / InnerTube fallback.
  - **Kick** (`bs_kick`): Channel v2 API `playback_url` HLS resolution.
  - **Generic HLS** (`bs_generic`): `.m3u8`, `hls://`, `hlsvariant://`.
  - **DASH** (`bs_dash`): `.mpd` / `dash://` video + audio `<Representation>` parsing with optional `ffmpeg` remuxing (`--ffmpeg-ffmpeg`).
- **CLI & Rillmux Compatibility (`bs_cli`):**
  - Direct `mpv` stdin piping (`-p`/`-a`), `--stdout`/`-O`, Rillmux fast-start loopback HTTP (`--player-external-http*`, `--player-continuous-http`), `--player-passthrough hls`, file recording (`-o`/`--output`, `-r`/`--record`, `-f`/`--force`), `-Q`/`--quiet`, `-j`/`--json`, `--hls-start-offset`, `--hls-duration`, `--retry-streams`/`--retry-max`/`--retry-open`, `--version`, and `%APPDATA%\bloodstream\config`.
- **CI, Security & Releases:**
  - SHA-pinned GitHub Actions CI (`Blood Windows x64`, `Dependency Review`), Advanced CodeQL (`c-cpp` + `actions`), Dependabot, `blood-lint.json` (`lexicon: true`), and automated `v*` GitHub Releases (`.github/workflows/release.yml`).
