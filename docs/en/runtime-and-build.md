# Runtime files, controls and building

## Files on the Vita

| Path | Content |
|---|---|
| `ux0:data/gof/GalaxyOnFire.ipa` | Your IPA (you provide it). |
| `ux0:data/gof/app/` | Files extracted from the IPA on the first run (`.done` marks completion). |
| `ux0:data/gof/config.txt` | Settings: `lang=<code>`, `ctrl=touch\|physical`, `debug=0\|1`. Written by the settings screen. |
| `ux0:data/gof/lang/` | Language files (`.lang`). |
| `ux0:data/gof/cache/` | Fonts generated from the selected language. |
| `ux0:data/gof/logs/` | With **Debug** on: `log_AAAAMMDD_HHMMSS.txt` logs (the last 12 are kept) and debug images. |
| `ux0:data/gof/screenshots/` | Screenshots (`shot_AAAAMMDD_HHMMSS.bmp`). |
| Game saves | In the game's own folder inside `ux0:data/gof/app/`, as in the original. |

With Debug **off**, no log or debug file is written.

## Controls

**Touch mode** uses the game's on-screen controls. **Physical mode** hides them (only the turbo and missile indicators stay):

| Input | Action |
|---|---|
| Left analog stick | Steer (virtual d-pad) |
| X | Fire |
| Circle | Turbo |
| Square | Missile |
| Triangle | Switch weapon |
| R | Extra button |
| Start | Pause |
| D-pad | Move the menu cursor; X taps at the cursor. The touch screen also works. |
| Accelerometer | Delivered to the game, which uses it as the iOS version does |
| R + Triangle | Screenshot |
| L + R + Start | Quit |
| L + R + Select (Debug on) | +50,000 credits (testing aid) |
| L + Select | Toggle the accelerometer axis correction (default: corrected) |

## Building

The VPK is built by `.github/workflows/build.yml` (GitHub Actions) in the `vitasdk/vitasdk` container: it installs zlib and `vdpm` dependencies, builds the kubridge stubs, vitaGL and its dependencies (vitaShaRK, math-neon, SceShaccCgExt), fetches minimp3, and then builds with CMake. vitaGL is built from a pinned commit (`VITAGL_REF` in the workflow, currently `788c61d`) because its main branch was broken for a while (a commit that does not compile, then one that compiles but does not link). If that commit fails to build or the installed library has undefined internal symbols, the workflow steps back commit by commit (up to 40) and logs the one it used (`vitaGL commit usado`). The linker step is retried with different `GOF_PAD` values because `vita-elf-create` sometimes lacks free space after segment 0 (it depends on the code size).

- Run it from the **Actions** tab (*Run workflow*) or by pushing a tag. Tags starting with `build` only compile; tags starting with `v` (for example `v00.68`) also publish a Release with `Galaxy on Fire.vpk`.
- The version shown in the settings screen and in the log is `VITA_VERSION` in `CMakeLists.txt`; the installed app and the VPK are named "Galaxy on Fire".
- To release a new version: change `VITA_VERSION`, commit, wait for a green build, then push the tag `v<version>`.
