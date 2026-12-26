# Pizza2-Modkit

An unofficial mod-kit for the 2000 PC game *Pizza Connection 2* (*Fast Food Tycoon 2*). It makes the
game more comfortable on current computers and lets you add your own content.

The mod-kit contains no game files. You need your own copy of the game, and everything is built from
that copy on your computer. The original executable and archives are never modified, and the mod can be
removed again at any time.

> **Status:** early development. So far tested in Wine only.

## Usage

1. Unpack the release into its own folder.
2. Start `Pizza2-Modkit.exe` and select your game folder.
3. Click **Spielen** ("Play").

`Pizza2-Mapeditor.exe` in the same folder edits the maps of your own levels. Install them with the mod-kit afterwards.

The user interface is in German, like the supported version of the game.

## Building

The program is cross-compiled on Linux with MinGW-w64 (`gcc-mingw-w64-i686` on Debian and Ubuntu):

```sh
make            # build/Pizza2-Modkit.exe and build/Pizza2-Mapeditor.exe
make package    # build/Pizza2-Modkit.zip
```

The tests need Wine with 32-bit support, `xvfb-run` and an unmodified game folder. They only work on copies:

```sh
make test GAME_DIR="/path/to/Pizza Connection 2"
```

## Third-party software

[cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) by FunkyFr3sh is included under the
[MIT license](third_party/cnc-ddraw/LICENSE.txt).

This project is not affiliated with the developers or publishers of the game. All trademarks belong to
their owners.
