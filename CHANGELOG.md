# Changelog

All notable changes to **Bloodstream** are documented in this file.

## [0.3.0] - 2026-12-24

### Added
- **Native Live & VOD DASH Streaming (`bs_dash`, `bs_cli`):**
  - Added `<SegmentTemplate>` and `<SegmentTimeline>` parsing (`$RepresentationID$`, `$Bandwidth$`, `$Number$`, `$Time$`, `$$`, `<S t d r/>` repeats, and `minimumUpdatePeriod`) plus native `stream_dash_loop` playback without requiring external `ffmpeg`.
- **4-Slot Parallel Prefetch Ring Buffer (`bs_win`, `bs_cli`):**
  - Upgraded the segment prefetcher from 1-slot lookahead to a 4-slot parallel Win32 worker ring buffer (`--stream-segment-threads N`, clamped up to 4 concurrent prefetch slots).
- **YouTube VOD Support (`bs_youtube`, `bs_cli`):**
  - Added `extract_vod_variants` for YouTube VODs via `streamingData.formats` (muxed progressive MP4) and `streamingData.adaptiveFormats` (paired high-res video + audio via `audio_uri`), with InnerTube iOS player fallback.
- **WinHTTP HTTP/2 Negotiation (`bs_win`):**
  - Enabled `WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL = WINHTTP_PROTOCOL_FLAG_HTTP2` on pooled WinHTTP sessions for automatic ALPN HTTP/2 negotiation with transparent HTTP/1.1 fallback.
- **Release & Toolchain Automation (`.github/workflows`):**
  - Upgraded CI and Release workflows to Blood `0.0.22` and automated `v<version>` tagging and GitHub Release publication on `main`.

## [0.2.0] - 2026-12-24

### Added
- **Direct HTTP Progressive Streaming (`bs_cli`):**
  - Added `PluginKind.HttpStream` (`--plugin http` / `--plugin httpstream`) supporting `httpstream://` URLs and direct progressive media URLs (`.mp4`, `.ts`, `.flv`, `.mkv`, `.webm`, `.m4v`, `.mp3`, `.aac`).
  - Added zero-copy 32 KiB chunked progressive playback (`stream_progressive_url`) across player stdin, `--stdout`, `--player-external-http`, `-o`/`--output`, `-r`/`--record`, and `--player-passthrough`.
- **Twitch Clips (`bs_twitch`):**
  - Added `clips.twitch.tv/<slug>` and `twitch.tv/<channel>/clip/<slug>` support via Twitch GraphQL `VideoAccessToken_Clip`, resolving signed MP4 quality variants (`1080p60`, `720p`, `480p`, `360p`) through the progressive HTTP streaming path.
- **LL-HLS Partial Segments (`bs_hls`):**
  - Added `#EXT-X-PART` parsing (including `DURATION`, `URI`, and optional `BYTERANGE`), enabled when `--low-latency` / `--twitch-low-latency` is active.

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
