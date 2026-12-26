# Pizza2-Modkit

An unofficial mod-kit for the 2000 PC game *Pizza Connection 2* (*Fast Food Tycoon 2*). It makes the
game more comfortable on current computers and lets you add your own content.

The mod-kit contains no game files. You need your own copy of the game, and everything is built from
that copy on your computer. The original executable and archives are never modified, and the mod can be
removed again at any time.

> **Status:** early development.

## Required version

You need the **German version 1.004** of the game, as sold on GOG.com. The number is in the file
`pizza connection ii.ver` in the game folder; Windows shows 1.0.0.1 for `pizza2.exe`, which says nothing.
The mod-kit checks the program before it changes anything and tells you if another version does not fit.

## Usage

1. Unpack the release into its own folder.
2. Start `Pizza2-Modkit.exe` and select your game folder. Everything else appears once the right game was found.
3. Click **Spielen** ("Play"). This installs the mod if necessary, or brings changed options and levels into the game.

No original file gets lost: the mod-kit only adds files. If one of the same name exists, it is backed up first, and
**Mod entfernen** ("Remove mod") restores it.

**Mapeditor** opens `Pizza2-Mapeditor.exe` from the same folder, which edits the maps of your own levels.

The user interface is in German, like the game.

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

## Thanks

The smoother picture and the keys for the speed of the game were inspired by
[pc2fix](https://github.com/mallgrab/pc2fix) by mallgrab, a fix for the American version *Fast Food Tycoon 2*.

## Third-party software

[cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) by FunkyFr3sh is included under the
[MIT license](third_party/cnc-ddraw/LICENSE.txt).

This project is not affiliated with the developers or publishers of the game. All trademarks belong to
their owners.
