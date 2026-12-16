# Building Pixie

How to build EeveeSpotify with the Pixie native patches, and why the build finds
what it patches without being told any addresses. This supersedes the
address-based `BUILD-pixie-v1.4.md` (Spotify 9.1.92 only), which is kept for
history.

Pixie changes a handful of sites in Spotify's own executable so downloads work
without a target profile: it raises the native offline track limit, forces the
offline key request, and turns the two offline defaults on. Every site is found
by its **code shape** — a short, unique pattern of instructions or strings — so
the same build works across Spotify versions with no UUID, address or version
match. Export and trace are the exception and still need a profile (see below).

## Prerequisites

Shared by every route:

- Apple Silicon macOS.
- Python 3 (the patch finders and builders are plain Python, no extra packages).
- A decrypted Spotify IPA for the version you are targeting, with EeveeSpotify
  already inside it (`Payload/Spotify.app/Frameworks/EeveeSpotify.dylib`). The
  Python builders patch that IPA; they do **not** turn a stock App Store build
  into a patched one.

Extra, only when you also rebuild the EeveeSpotify UI library or the companion
from source (routes A and C, not the generic repack):

- Full Xcode with an iOS 26+ SDK (Eevee's glass controls).
- GNU make (`gmake`) and Theos with Orion and EeveeSwiftProtobuf.

See **Local environment caveats** at the end for the Metal toolchain and Orion
workarounds this Mac needs.

## Which route do I want?

| Want | Route |
| --- | --- |
| A tested build for a profiled version (9.2.0 / 9.2.2 / 9.2.6), with export + trace | **A — profiled IPA** |
| A sideload / LiveContainer IPA for *any* version, downloads only, no profile | **B — generic IPA** |
| A rootless jailbreak package (`.deb`) | **C — jailbreak DEB** |

Routes B and C install the same four code-shape patches and nothing else. Route
A adds the two profile-only patches (audio export and native trace), which is why
it needs a `targets/spotify-<ver>.json` profile with exact addresses.

## Route A — profiled IPA (tested version)

For a Spotify version that has a profile in `NativeDownloads/targets/`
(`spotify-9.2.0.json` is the default; `9.2.2` and `9.2.6` also exist).

```sh
# from the repo root
python3 NativeDownloads/tools/validate_eevee_9192.py
python3 NativeDownloads/tools/test.py
python3 NativeDownloads/tools/build.py /path/to/input.ipa --theos /path/to/theos
```

Pick a non-default profile with `PIXIE_TARGET`:

```sh
PIXIE_TARGET=targets/spotify-9.2.6.json \
  python3 NativeDownloads/tools/build.py /path/to/input-9.2.6.ipa --theos /path/to/theos
```

`build.py` rebuilds the EeveeSpotify UI library through Theos, ad-hoc signs it,
builds the Pixie companion, patches the Spotify executable and writes a fresh
`outputs/build-<timestamp>/…ipa` with its logs. It verifies the input's version
and executable UUID against the profile and **fails** if the key-request or
restriction patch does not apply — a profiled build must install everything.

## Route B — generic IPA (any version, no profile)

Patches the Spotify executable on disk by code shape only. This is how Spotify
9.2.8 was built when no profile existed for it.

```sh
python3 NativeDownloads/tools/build_eevee_9192.py /path/to/input.ipa --generic \
  --output outputs/<name>.ipa
```

`--generic` means:

- No profile, version or UUID check.
- Only the four code-shape patches are applied: **Offline access default**,
  **Offline Backup default**, **key request mode**, **restriction guard**. Audio
  export, native trace and the lyrics offline cache are skipped (they need a
  profile).
- The companion is still added, and `EeveeSpotify.dylib` is re-signed in place.
- A patch whose shape is **not found is skipped, not fatal** — the build prints a
  `::warning::` line saying which site and version, and keeps going. Only the
  key-request and restriction-guard misses are warned; the two offline defaults
  are expected to match on current builds.

Pass a freshly built UI library with `--eevee-dylib /path/to/EeveeSpotify.dylib`
to replace the one in the input IPA; omit it to reuse the input's own library.

## Route C — jailbreak DEB

A jailbreak package cannot rewrite Spotify's executable on disk. Instead the Pixie
companion (`SpotifyAudioProbe.dylib`) ships next to `EeveeSpotify.dylib`, which
loads it, and at launch it applies the **same four generic patches in memory**
through the Substrate-compatible `MSHookMemory`. Each site is found by the C port
of the Python finders in `NativeDownloads/jailbreak/CodeShapePatches.h`, so no
profile, UUID or address is needed.

Needs Theos, GNU make and the usual Eevee build setup. Pick the scheme for your
jailbreak:

```sh
# rootless (Dopamine / ElleKit, arm64)
THEOS=/path/to/theos PIXIE_JAILBREAK=1 THEOS_PACKAGE_SCHEME=rootless \
  gmake package FINALPACKAGE=1

# roothide (arm64e; needs the libroothide SDK)
THEOS=/path/to/theos PIXIE_JAILBREAK=1 THEOS_PACKAGE_SCHEME=roothide \
  gmake package FINALPACKAGE=1
```

With `PIXIE_JAILBREAK=1`, the Makefile's `before-all` step runs
`NativeDownloads/tools/build_jailbreak.py --scheme <scheme>`, which:

- generates `KeyRequestShapes.h` from `tools/key_request_shapes.json` (the
  key-request windows the in-memory finder uses);
- builds the companion from the Pixie sources plus
  `jailbreak/JailbreakSupport.m` (`-DSAP_JAILBREAK=1`, install name
  `@loader_path/SpotifyAudioProbe.dylib`);
- writes a `build.json` report (scheme, companion hash, source commit).

The Makefile then links `EeveeSpotify.dylib` against the companion
(`-needed_library`) and, at `internal-stage`, copies the companion into
`Library/MobileSubstrate/DynamicLibraries/SpotifyAudioProbe.dylib` and the
licences into `usr/share/doc/com.eevee.spotify/Pixie/`. The finished `.deb`
lands in `packages/` (run each scheme separately and keep its output before
building the next). Install it with your package manager (Sileo / Zebra) or
`dpkg -i`.

Each in-memory patch is one transaction: the original bytes are verified before
any write, writes are read back, and a patch that does not verify is rolled back.
A missing shape skips only that patch. The in-memory path has not yet been run on
a jailbroken device; `test_jailbreak_shapes.py` only confirms the C finders match
the Python patchers byte for byte.

## How each patch is located (the code shapes)

This is the part that makes a new Spotify version "just work". None of these use
an address; each scans `__TEXT` for its pattern and requires **exactly one**
match, otherwise it reports why and changes nothing.

- **Restriction guard** (`patch_native_restrictions.py`) — the offline
  restriction setter is the one function whose prologue is
  `mov x6, x30 ; <call> ; mov x30, x6 ; stp x29, x30, [sp, #0x110]`. A small
  trampoline in verified zero-filled `__TEXT` padding clamps the two music limits
  before the original setter runs, so Spotify can never drop the track quota
  below Pixie's 10 000.
- **Key request mode** (`patch_key_request_mode.py`) — the offline key request
  call site is found by the surrounding code **window** listed in
  `NativeDownloads/tools/key_request_shapes.json`. One window must occur; the
  call site sits at its declared `call_site_delta` and must still be the original
  `mov w2, #1`, which becomes `mov w2, #0`.
- **Offline access default** (`patch_offline_access_default.py`) — an
  `A / B / C` block (ldrb/strb … orr #0x100 … strb … mov #2) that fills in an
  offline-access value the user never set. Rewritten so both paths store value 1,
  automatic 0.
- **Offline Backup default** (`patch_offline_backup_default.py`) — the flag's
  own scope+name strings `core-offline\0offline_playable_cache`, the outlined
  fragment that loads them, a `bl H` call site where `H = movz w5,#0 ; b T`, and
  an existing `movz w5,#1` twin. Every `bl H` is pointed at the twin.

## Supporting a new Spotify version

For a new version you usually do **nothing** — the shapes are version-independent
and the generic build (B) or the DEB (C) find them. The checklist:

1. Build with route B or C and read the output. If every patch applied, you are
   done; no profile needed.
2. The one file that can need editing is
   `NativeDownloads/tools/key_request_shapes.json`. If the key-request patch is
   skipped because the window no longer matches, derive the new window around the
   `mov w2, #1` key-request call and add an entry
   (`window_original`, `call_site_delta`, `first_seen`). The DEB picks it up
   automatically on the next build.
3. Confirm the C finders still agree with the Python patchers on the new binary:

   ```sh
   python3 NativeDownloads/tools/test_jailbreak_shapes.py /path/to/Spotify-<ver>
   ```

   They are byte-identical on 9.1.90 / 9.2.0 / 9.2.2 / 9.2.8.
4. Only build export + trace (route A) if you need them. That requires a new
   `targets/spotify-<ver>.json` with every export site re-derived and verified —
   editing the JSON does **not** discover offsets. See `BUILD-pixie-v1.4.md` and
   `generate_export_headers.py` for that flow.

## Verifying

- `unzip -tq <ipa>` — ZIP integrity (the builder already runs an integrity
  check and asserts that only the expected members changed).
- `python3 Scripts/oracle-audit-ipa.py <ipa>` — IPA audit.
- `bash Scripts/run-tests.sh` — the test suite.
- `python3 NativeDownloads/tools/test_jailbreak_shapes.py <Spotify>` — C vs
  Python finders.

A passing build and audit **do not** prove the result works on a device; only an
on-device run does. Say so when reporting.

## What not to do

- Do not hand-edit generated headers (`src/Generated/…`, the export headers, the
  key-request window C header). Regenerate them from their source and the target
  JSON.
- Do not edit a `targets/*.json` and assume new offsets are discovered — they are
  not; sites must be re-derived and verified.
- Do not reuse build numbers; keep the build number last in the IPA name.
- Do not bundle a certificate or account credentials; installation uses your own
  signing tool.

## Local environment caveats (this Mac)

The canonical commands assume a complete Theos + Xcode setup. On this Mac the
Metal toolchain and a real Orion framework are missing, so a from-source build
needs:

- `SKIP_KARAOKE_SHADER=1` (no Metal toolchain to compile the karaoke shader).
- `ORION_FRAMEWORK_SRC=<real Orion.framework>` — Theos ships only an Orion stub;
  take the real one from `Payload/Spotify.app/Frameworks/Orion.framework` of any
  previous IPA.
- `THEOS=/Users/glongq/Documents/Codex/theos`, `gmake` at `/opt/homebrew/bin/gmake`.

When `cyan` / `ipapatch` are not installed, the generic input IPA is assembled by
hand (container from a prior build + vanilla decrypted Spotify + weak LC +
bundle/protobuf from a fresh deb) before route B. See the project notes for the
exact assembly steps used for 9.2.8.
