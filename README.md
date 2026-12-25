# 20XX - No Health Damage

by **eqagunn** - v1.0.0 (2026-12-25)

## Description

Prevents incoming hits from reducing player health in 20XX. Enemies still take damage and healing works normally. It does not refill missing health. Scripted deaths and health costs handled elsewhere may still apply. You can also skip the opening title prompt and movie.

## Installation

1. Close the game and open the folder containing `20XX.exe`.
2. If you already have a working x86 ASI loader, keep it. Otherwise, download [Ultimate ASI Loader x86](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) separately and place it beside the executable as `dinput8.dll`. Avoid overwriting an existing DLL.
3. Copy `20XXNoHealthDamage.asi` and `20XXNoHealthDamage.ini` from the Windows release into the same folder.
4. Launch the game. The patch is enabled by default.

## Configuration

Edit `20XXNoHealthDamage.ini` and restart the game. If the INI is missing, the plugin creates it with the following defaults when the folder is writable.

```ini
[Patches]
NoHealthDamage=true
SkipIntro=false

[Misc]
LogFile=false
```

- **NoHealthDamage** — Set to `false` to restore normal damage.
- **SkipIntro** — Set to `true` to skip the title prompt and intro movie. The loading screen stays visible through the original fade into the main menu. Later cutscenes are unchanged.
- **LogFile** — Set to `true` to write the settings and patch results to `20XXNoHealthDamage.log` beside the ASI. Each logged launch replaces the previous log.

## Compatibility

For offline play on Windows x86. The plugin scans the running game for each enabled patch. A missing or ambiguous match disables the affected patch. `SkipIntro` also checks the renderer layout and requires the checked 20XX build (PE timestamp `0x625B4EC5`, image size `0x047FB000`). The executable on disk stays unchanged.

The checked executable imports `dinput8.dll`, `xinput1_3.dll` and `d3d9.dll`. These are potential loader names. Use only one.

## Uninstallation

Close the game and remove `20XXNoHealthDamage.asi`, `20XXNoHealthDamage.ini` and the optional log. Keep the loader if other plugins use it.

## Building from source

On Linux, install the 32-bit MinGW-w64 GCC and binutils packages. Run `sh build.sh` from the repository root. If your compiler uses the POSIX suffix, run `CC=i686-w64-mingw32-gcc-posix sh build.sh`.

The script compiles the plugin and version resource, then copies the INI, license and release documentation into `build`. It copies `readme-release.htm` as `readme.htm`.

## Credits

[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG is available separately.

## License

MIT License. See the included [LICENSE](LICENSE) file.
