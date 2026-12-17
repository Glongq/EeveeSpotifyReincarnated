# EeveeSpotify + Pixie Download Manager — UNOFFICIAL FORK

> [!IMPORTANT]
> **This is Glongq's independently maintained fork**, not an official EeveeSpotify or Spotify release.
> Original project: **[SideloadLabs/EeveeSpotifyReincarnated](https://github.com/SideloadLabs/EeveeSpotifyReincarnated)**.

**Current version: Pixie Manager v1.5** · Spotify **9.2.6** (9.2.0 and 9.2.2 are supported too; other versions get downloads without export) · EeveeSpotify **7.5.1**

**Fork maintainer:** [Glongq](https://github.com/Glongq)

**License:** [GPLv3](LICENSE). Upstream history and contributor attribution are retained.

## What's New

- Pixie 1.5: downloads work on Spotify versions without a target profile; the build finds what it patches by code shape
- The download limit guard and request mode are set at build time; the "Configured request mode" row is gone
- Export says at once when it is not available for the installed Spotify version
- Export downloaded tracks to files: M4A (default) or Ogg
- Share audio files straight from the Spotify share menu
- Downloaded tracks manager: browse by artist and release, select, export or delete
- Faster artist downloads
- Spotify 9.2.2 support (9.2.0 still works)
- A failed removal shows counts and one short reason instead of a note per track

## Pixie

<p align="left">
  <img src="Images/pixie-manager.gif" width="200" alt="Pixie Manager downloading artist releases">
</p>

English-only settings in **EeveeSpotify → Pixie Download Manager**.

- Native downloads for tracks, albums and playlists, including the current track's album.
- Artist release selection with artwork, category selection, queue/progress and Stop, Continue and Cancel controls.
- Offline-device management with confirmed registration changes and source readback.
- Optional diagnostics, one support-log export and manual log reset. Diagnostics are off by default.
- Spotify's own offline storage and playback remain in use. No MP3/WAV export; WAV capture code has been removed.

## Downloads

**[Spotify 9.1.92 + EeveeSpotify + Pixie Manager v1.4 (older build) — Telegram post](https://t.me/glongqforks/23)**

Download the IPA from the linked post. Updates: [@glongqforks](https://t.me/glongqforks). This repository holds source code only; GitHub's “Source code” archives are not installable apps.

**Build it yourself:** [BUILD-pixie.md](BUILD-pixie.md)

## Verification and compatibility

- **Profiled versions** (downloads + audio export): Spotify **9.2.6** (ARM64 UUID `e6a02ac3684837989354259cb0f381e9`), **9.2.2** (`bedf0071845d39bbb2d096f9a8095e66`) and **9.2.0** (`b49e75781d8635d38bb57daf68fed8a8`), with EeveeSpotify **7.5.1**. The builder checks the UUID and instruction bytes, not just the version label.
- **Any other Spotify version**: downloads only, found by code shape; export is off.
- Liquid Glass requires iOS 26.
- Local builds and component tests pass. Downloads and offline playback were checked by the maintainer on iPhone 15 Pro Max (iOS 27) through SideStore and LiveContainer; that does not cover every later build.

## Reporting issues and announcements

- **Announcements:** [@glongqforks](https://t.me/glongqforks).
- **Issues:** [Glongq/EeveeSpotifyReincarnated](https://github.com/Glongq/EeveeSpotifyReincarnated/issues). Include the installation method, Spotify build and iOS version; redact personal data from logs.

## Upstream project and credits

The original EeveeSpotifyReincarnated project is maintained by [jaydenjcpy](https://github.com/jaydenjcpy), [faroukbmiled](https://github.com/faroukbmiled), and [Mod4](https://github.com/M0d-4). Upstream history and contributions also include [estrogencat](https://github.com/estrogencat), [Skye](https://github.com/Meeep1), [whoeevee](https://github.com/whoeevee), and [Spikerko](https://github.com/Spikerko).

This fork is independent of the upstream maintainers.

[Upstream README](https://github.com/SideloadLabs/EeveeSpotifyReincarnated#readme) · [Contributing](CONTRIBUTING.md) · [Translations](TRANSLATING.md) · [License](LICENSE)

## Vibecoded Pull Requests & AI generated Commit Comments

Please note that there are some vibecoded pull requests and ai generated commit comments in this repository.

## Disclaimer

This is an unofficial independent modification, not affiliated with, authorized by, or endorsed by Spotify. Use at your own risk. No Spotify application binaries are included in the source repository.
