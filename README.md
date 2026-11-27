<h1 align="center">Galaxy on Fire 3D · PS Vita IPA Loader</h1>

<p align="center">
  <a href="#features">Features</a> •
  <a href="#installation">Installation</a> •
  <a href="#game-version">Game version</a> •
  <a href="#settings">Settings</a> •
  <a href="#controls">Controls</a> •
  <a href="#files-and-folders">Files</a> •
  <a href="#building">Building</a> •
  <a href="#credits">Credits</a>
</p>

> 🇧🇷 Versão em português: [LEIAME.md](LEIAME.md)

This project is a loader that runs the **iOS binary of Galaxy on Fire 3D**
(IPA, versions **1.1.5** and **1.1.6**) directly on the PS Vita. It provides compatibility
layers for Objective-C, OpenGL ES 1.1, audio and input, so the original
ARMv6 executable runs without being rewritten.

**This VPK does not contain the game.** You must provide your own, legally
obtained IPA file.

Disclaimer
----------------

Galaxy on Fire and ABYSS are trademarks of FISHLABS Entertainment GmbH. This
project is not affiliated with, endorsed by or sponsored by Fishlabs, and it
does not distribute any game file. The authors do not promote or condone
piracy.

Features
----------------

- Runs the unmodified iOS executable (IPA 1.1.5 or 1.1.6) on the Vita.
- Touchscreen, physical buttons and analog stick support.
- Portuguese translation (based on the Zeebo version), plus all original languages.
- Configuration screen on the LiveArea (language and control mode).
- "Physical" control mode: the on-screen flight controls are hidden, and only
  the turbo and missile indicators (plus the weapon panel) stay on screen.
- Screenshots (R + △) and an optional debug mode that writes logs for bug reports.

Installation
----------------

### 1. Install the dependencies

| Dependency | What it is for | Where to get it |
|---|---|---|
| **HENkaku / Enso** with unsafe homebrew enabled | Runs homebrew on the Vita / PS TV | https://enso.henkaku.xyz/ |
| **taiHEN** | Plugin framework (comes with HENkaku) | https://github.com/yifanlu/taiHEN |
| **kubridge** (`kubridge.skprx`) | Maps the game memory at the addresses the binary requires | https://github.com/bythos14/kubridge/releases |
| **libshacccg.suprx** | Shader compiler used by vitaGL; must be in `ur0:data/` | https://github.com/Rinnegatamante/ShaRKBR33D/releases |
| **VitaShell** | Installs the VPK and copies files | https://github.com/TheOfficialFloW/VitaShell/releases |

Nothing else is required: no other plugin, no overclocking tool (the game sets
the clocks itself) and no patched files. Install kubridge by copying
`kubridge.skprx` to `ur0:tai/` and adding it to your `config.txt` under `*KERNEL`:

```
*KERNEL
ur0:tai/kubridge.skprx
```

Reboot the console afterwards. If `libshacccg.suprx` is not in `ur0:data/`,
run ShaRKBR33D once to install it.

You also need some free space in `ux0:` (at least 150 MB) for the IPA and the
files extracted from it.

### 2. Install the game

1. Install the VPK (`Galaxy on Fire.vpk`) with VitaShell.
2. Copy your IPA to the Vita **with exactly this name**:

   ```
   ux0:data/gof/GalaxyOnFire.ipa
   ```

3. Open "Galaxy on Fire" from the LiveArea.

On the first run the game extracts its data from the IPA into `ux0:data/gof/app`
(a `.done` file marks completion). This takes a few extra seconds; later
launches are fast. If the extraction is interrupted, delete the `app` folder
and open the game again.

Game version
----------------

- **1.1.5**: the version the loader was first developed with (Thumb code).
- **1.1.6**: fully supported (all 13 missions played through, menus, Hangar,
  map, languages and controls tested). The IPA contains a universal binary; the
  loader uses its ARMv6 part. The 1.1.6 "earn/buy credits" screens (which depend
  on online services) are neutralised, so the game behaves like 1.1.5 there: with
  not enough credits you only get an "insufficient credits" message.
- The loader detects the version by itself. When you change IPA, delete
  `ux0:data/gof/app/.done` (or the whole `app` folder) so the new IPA is extracted.
- The IPA must be the original, decrypted (no FairPlay) iPhone/iPod build, with
  the internal name `Payload/GalaxyOnFire.app/`.

Settings
----------------

The LiveArea "Settings" button (shown in the console's language: Portuguese, English, German, Spanish, French, Italian, Polish, Russian, Chinese (Simplified or Traditional) or Arabic; other languages show English) opens the game configuration screen:

- **Language:** English, German, Spanish, French, Italian, Portuguese (Brazil), Portuguese (Portugal), Polish, Russian, Chinese (Simplified and Traditional) and Arabic. Polish, Russian, Chinese (Simplified and Traditional) and Arabic are new translations written from the English text (the fan-made translations found in a modified Symbian version of the game had many errors); European Portuguese comes from the official Symbian file. The letters the iOS font lacks (Cyrillic, Polish, Chinese, Arabic) are drawn in the style of the menu font; they are added to a font texture (`fontx.aei`) generated at runtime in `ux0:data/gof/cache`. Arabic letters are joined and written right to left by the loader (text stays left-aligned). The configuration screen is translated to the selected language. The Vita has no Arabic system language, so the LiveArea button has no Arabic version.
- **Controls:** Touch or Physical.
  - *Touch*: on-screen buttons, as on iOS.
  - *Physical*: in flight, hides the stick, fire, weapon switch and extra
    buttons. Turbo and missile stay on screen as availability indicators
    (the physical buttons work in both modes).
- **Debug:** Off or On. When On, each run writes a log (and diagnostic images)
  to `ux0:data/gof/logs/`. With Debug On, **L + R + SELECT** also adds 50,000 credits (a testing aid). Leave it Off for normal play.

Use up/down to pick an option, left/right or ✕ to change it, START to save and
exit, ○ to exit without saving. Choices are stored in `ux0:data/gof/config.txt`.

The bundled language files (pt, pt-pt, pl, ru, zh-cn, zh-tw, ar) are refreshed from the VPK when they differ; the previous copy is kept as `<name>.lang.bak`. Use a different file name for your own edits.

Extra languages: place a `<name>.lang` file in `ux0:data/gof/lang` (same format
as the original `gb.lang`: UTF-8 texts, each preceded by 2 length bytes, 675
texts).

Controls
----------------

Menus / Hangar / Pause:

| Input | Action |
|---|---|
| D-pad | Move the cursor |
| ✕ | Tap where the cursor is |
| Front touchscreen | Always works |

In flight:

| Input | Action |
|---|---|
| Left stick | Steer (virtual stick) |
| Accelerometer | Steer, if "Enable Touch" is off in the game options |
| ✕ | Fire |
| □ | Missile |
| ○ | Turbo |
| △ | Switch weapon |
| R | Extra button |
| START | Pause |
| D-pad | Back to cursor mode (menus) |

Shortcuts: **R + △** takes a screenshot (`ux0:data/gof/screenshots/shot_YYYYMMDD_HHMMSS.bmp`);
**L + R + START** quits the game.

The game's "Inverted Controls" option only affects touch mode, as on iOS.

Files and folders
----------------

Everything lives in `ux0:data/gof/`:

| Path | Contents |
|---|---|
| `GalaxyOnFire.ipa` | Your IPA (you provide it) |
| `app/` | Data extracted from the IPA (automatic) |
| `save/` | Game saves and options |
| `lang/` | Language files (`.lang`) |
| `cache/` | Menu font generated for the chosen language (automatic) |
| `config.txt` | Chosen language and controls |
| `screenshots/` | Screenshots (R + △), named with date and time |
| `logs/` | With Debug On: run logs and diagnostic files |

To start over, delete `app` (re-extracts the IPA) and/or `save` (erases
progress; back it up first).

Performance
----------------

The game sets the Vita to 444 MHz (CPU) / 222 MHz (GPU and bus) on launch,
which speeds up loading considerably. Battery life is shorter than in other games.

Logs and bug reports
----------------

Turn **Debug** on in the settings screen (LiveArea "Settings" button) before
reproducing a problem. Each run then writes a new log with the date and time in its name:

```
ux0:data/gof/logs/log_YYYYMMDD_HHMMSS.txt         (game)
ux0:data/gof/logs/log_config_YYYYMMDD_HHMMSS.txt  (settings)
```

The 12 most recent of each kind are kept. When reporting a problem, send the
log of the run where it happened and describe what you were doing
(e.g. "mission 12, at the start").

Building
----------------

The VPK is built with GitHub Actions: fork the repository, open the **Actions**
tab, run the **build-vpk** workflow and download the VPK from the artifacts.
The workflow uses the `vitasdk/vitasdk` image and builds zlib, the kubridge
stubs, SceShaccCgExt, vitaShaRK, math-neon and
[vitaGL](https://github.com/Rinnegatamante/vitaGL) before compiling the loader.

Credits
----------------

- Galaxy on Fire 3D: Fishlabs Entertainment GmbH.
- [vitaSDK](https://vitasdk.org/), [vitaGL](https://github.com/Rinnegatamante/vitaGL),
  [taiHEN](https://github.com/yifanlu/taiHEN),
  [kubridge](https://github.com/bythos14/kubridge),
  [minimp3](https://github.com/lieff/minimp3) (music decoding).
- Loader design inspired by the work of
  [TheFloW](https://github.com/TheOfficialFloW/gtasa_vita) and the
  [Galaxy on Fire 2 Vita port](https://github.com/v-atamanenko/gof2-vita).
- Portuguese translation based on the Zeebo version of the game.

## License

The source code is released under the [MIT License](LICENSE). The game, its texts, fonts and artwork belong to their rights holders and are not covered by it; third-party components keep their own licenses. See [NOTICE.md](NOTICE.md). This project is not affiliated with FISHLABS Entertainment GmbH.

## Documentation

See [`docs/`](docs/README.md) for architecture, data files, languages/fonts and build details.
