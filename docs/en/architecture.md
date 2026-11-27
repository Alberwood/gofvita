# Architecture and boot flow

The project is a **loader**: it runs the original ARMv6 executable of the iOS game (`Payload/GalaxyOnFire.app/GalaxyOnFire`, IPA 1.1.5) on the PS Vita CPU, and replaces everything the game expects from iOS (OpenGL ES, OpenAL, AudioQueue, UIKit/Foundation pieces, input, the C runtime) with its own code. The game's code is never translated: it runs as it is, loaded in memory at a different address.

## Boot flow (`src/main.c`)

1. Raise the clocks and show the splash screen (`splash.c`, `data/splash.raw`).
2. Open the log (`log.c`). The settings screen uses its own log so it does not overwrite the last game log.
3. Read the IPA (`ipa.c`, `ux0:data/gof/GalaxyOnFire.ipa`) and check the Mach-O header. A universal (fat) binary, as in IPA 1.1.6, is detected: the ARMv6 slice is extracted and used (see `docs/research/ios-1.1.6.md`).
4. First run only: extract the IPA into `ux0:data/gof/app`; a `.done` file marks completion.
5. `config_init()` (`config.c`): read `config.txt`, copy the bundled `.lang` files, pick the language. If the app was opened with the `-config` parameter (the LiveArea Settings button), show the settings screen (`config_ui.c`) and return.
6. Start vitaGL, then `loader_run()`.

## The loader (`src/loader.c`)

- Maps the Mach-O image at `0x90000000` (the original base is `0x1000`; the difference is `DELTA`). Low addresses are not available on the Vita.
- **Rebase:** adds `DELTA` to every 32-bit word listed in `data/rebase_addrs.bin`.
- **Imports:** every pointer slot that the original dynamic linker would fill is pointed at a replacement, using `data/import_slots.tsv` and `data/extern_relocs.tsv`. Functions with a replacement go to a trampoline (`shims.c`, `rt_shims.c`, `gl_shims.c`, `audio.c`, `input.c`); functions without one go to a tracing stub (`stubs.c`) that logs the call and returns 0.
- Runs the C++ static initializers, then drives the game's engine directly (`Engine::Initialize`, then one `ApplicationManager::OnUpdate` per frame) instead of going through `UIApplicationMain`.
- Applies a few binary patches and function hooks at fixed addresses of the 1.1.5 binary (for example the Arabic text hook, the removal of the OpenFeint text and of the "More Games" item of the main menu). **These addresses are specific to IPA 1.1.5**, which is why other versions are not supported.

## Replacement layers

| File | Replaces |
|---|---|
| `objc_rt.c` | The small part of Objective-C/Foundation the engine uses: `NSString`, `NSFileManager`, `NSFileHandle`, `NSData`, `NSBundle`, `NSArray`. Everything else returns `nil` and is logged. Redirects the game's `gb.lang` to the language chosen by the user. |
| `gl_shims.c` | OpenGL ES 1.1 (fixed point) on top of vitaGL, plus state tracking (texture ids follow the iOS sequence), the HUD filter for physical-control mode and screenshots. |
| `audio.c` | OpenAL sound effects, AudioFile (WAV, MP3 via minimp3) and AudioQueue music, mixed into one `sceAudioOut` stream at 48 kHz. |
| `input.c` | Touch, physical buttons and accelerometer, converted into the touch and accelerometer events the game expects. |
| `rt_shims.c`, `shims.c` | libm/libgcc/C++ runtime pieces with the Apple ARM calling convention, and other system calls. |
| `fontmod.c`, `arabic.c` | Language fonts and Arabic shaping (see [Languages and fonts](languages-and-fonts.md)). |
| `probe.c` | Early memory-mapping test used while developing the loader. |
