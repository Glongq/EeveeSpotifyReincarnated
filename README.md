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

Spotify 9.2.2 and 9.2.0 builds: see the [build guide](BUILD-pixie.md) and the announcements below.

Download the IPA from the linked post. Updates and release announcements: [@glongqforks](https://t.me/glongqforks). This repository contains source code; no IPA or DEB files are hosted here. GitHub's “Source code” archives are not installable apps.

**[Previous Pixie v1 jailbreak packages](https://github.com/Glongq/EeveeSpotifyReincarnated/releases/tag/pixie-v1)** target Spotify 9.1.88. They have not been rebuilt from the current v1.4 sources. To reproduce those packages, check out tag `pixie-v1` and use its build guide.

GitHub's automatic source archives contain source code, not an installable app.

## Verification and compatibility

Targets Spotify **9.2.2** (ARM64 UUID `bedf0071845d39bbb2d096f9a8095e66`) and **9.2.0** (`b49e75781d8635d38bb57daf68fed8a8`), with EeveeSpotify **7.5.0**. Builders validate the UUID and instruction bytes; a matching version label alone is insufficient. Liquid Glass requires iOS 26.

Local IPA builds, signatures, imports and component tests passed. Offline-device tests include the actual Swift Eevee authentication provider with all HTTP intercepted; they do not modify real registrations. Maintainer-supplied device logs confirm completed downloads with the refactored library. Offline playback has not been independently retested for this revision. This target does not rebuild jailbreak packages.

On Spotify 9.2.2, startup, downloads, removal and the offline-device list were checked on iPhone 15 Pro Max; audio export was not run on the device.

Historical baseline downloads and offline playback were verified by the maintainer through SideStore and LiveContainer on iPhone 15 Pro Max / iOS 27.0.1. These are historical results, not verification of every later build.

## How to build with Pixie

Full commands, routes and the code-shape details are in **[BUILD-pixie.md](BUILD-pixie.md)**. In short, there are three routes, and all four download patches are located by **code shape** — a unique instruction/string pattern — so no address, UUID or version profile is required:

- **Sideload / LiveContainer IPA, any Spotify version** — patch the executable in place:
  ```sh
  python3 NativeDownloads/tools/build_eevee_9192.py /path/to/input.ipa --generic --output outputs/<name>.ipa
  ```
- **Profiled IPA (9.2.0 / 9.2.2 / 9.2.6)** — adds audio export and trace; rebuilds the Eevee library from source:
  ```sh
  python3 NativeDownloads/tools/build.py /path/to/input.ipa --theos /path/to/theos
  ```
- **Jailbreak DEB (rootless)** — the companion applies the same patches in memory at launch:
  ```sh
  PIXIE_JAILBREAK=1 THEOS_PACKAGE_SCHEME=rootless gmake package FINALPACKAGE=1
  ```

> [!NOTE]
> **Pixie rides on top of EeveeSpotify, and this fork is pinned on purpose.** It will not be merged up to newer upstream EeveeSpotify. The build you get here is the EeveeSpotify / Spotify combination listed at the top.
>
> If you want a newer EeveeSpotify, update it yourself: merge the [upstream](https://github.com/SideloadLabs/EeveeSpotifyReincarnated) into your own fork and rebuild. Pixie attaches to Spotify by code shape, so it keeps working as long as the shapes still match that Spotify build — and if a newer Spotify moves the key-request window, add it to `NativeDownloads/tools/key_request_shapes.json` (see [BUILD-pixie.md](BUILD-pixie.md#supporting-a-new-spotify-version)). Beyond that, how a self-updated Eevee behaves is on you.

See also the [source provenance](NativeDownloads/provenance-pixie-v1.5.json) for source hashes, the [integration and file map](NativeDownloads/docs/INTEGRATION-MAP.md), [module ownership](NativeDownloads/README.md) and [data contracts](NativeDownloads/docs/CONTRACTS.md). Historical 9.1.92 / address-based builds are in [BUILD-pixie-v1.4.md](BUILD-pixie-v1.4.md) and Git history.

## Reporting issues and announcements

- **Announcements:** [@glongqforks](https://t.me/glongqforks).
- **Issues:** [Glongq/EeveeSpotifyReincarnated](https://github.com/Glongq/EeveeSpotifyReincarnated/issues). Include the installation method, Spotify build and iOS version; redact personal data from logs.

## Upstream project and credits

The original EeveeSpotifyReincarnated project is maintained by [jaydenjcpy](https://github.com/jaydenjcpy), [faroukbmiled](https://github.com/faroukbmiled), and [Mod4](https://github.com/M0d-4). Upstream history and contributions also include [estrogencat](https://github.com/estrogencat), [Skye](https://github.com/Meeep1), [whoeevee](https://github.com/whoeevee), and [Spikerko](https://github.com/Spikerko).

Pixie Manager v1.3 and v1.4 were ported from [Glongq/Vitrine-Pixie](https://github.com/Glongq/Vitrine-Pixie) to EeveeSpotify 7.0.0 / Spotify 9.1.92, and later to Spotify 9.2.0 and 9.2.2 (EeveeSpotify 7.5.0). The native patchers validate the exact Spotify binary and guarded instruction bytes.

This fork is independent of the upstream maintainers.

[Upstream README](https://github.com/SideloadLabs/EeveeSpotifyReincarnated#readme) · [Contributing](CONTRIBUTING.md) · [Translations](TRANSLATING.md) · [License](LICENSE)

## Vibecoded Pull Requests & AI generated Commit Comments

Please note that there are some vibecoded pull requests and ai generated commit comments in this repository.

## Disclaimer

This is an unofficial independent modification, not affiliated with, authorized by, or endorsed by Spotify. Use at your own risk. No Spotify application binaries are included in the source repository.
