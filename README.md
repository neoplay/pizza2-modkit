# 🍕 Pizza Connection 2 – Mod-Kit & Map Editor

**English** · [Deutsch](README.de.md)

[![Game version: German 1.004 (GOG)](https://img.shields.io/badge/game-German%201.004%20%28GOG%29-c0392b)](https://www.gog.com/en/game/pizza_connection_2)
![Platform: Windows](https://img.shields.io/badge/platform-Windows-2d7dd2)
[![License: MIT](https://img.shields.io/badge/license-MIT-3a9d5d)](LICENSE)

**Play the pizza classic from 2000 on today's computers, and build your own cities for it.**

This unofficial mod-kit brings *Pizza Connection 2* (*Fast Food Tycoon 2* in the USA) to wide monitors, makes it run
more smoothly and adds a map editor. One click installs everything, another one removes it.

<p align="center">
  <img src="docs/images/modkit.png" width="560" alt="The window of the mod-kit with its options and the buttons to play and to open the map editor">
</p>

## Highlights

| | |
|---|---|
| 🖥️ **Made for today's monitors** | See more of the city on 16:9 and 21:9, on the whole screen or in a window |
| 🎞️ **Smoother and faster** | A fluid view of the city, and keys that speed up the game |
| 👩‍🍳 **Fewer clicks** | Train the whole staff of a restaurant at once, see how your guests rate it, and get advice for your recipes |
| 🏙️ **Your own levels** | Play your own cities next to the original ones |
| 🗺️ **Map editor** | Place buildings, draw streets and walkways, paint the ground, and have the map checked |
| 🛟 **Safe to try** | No original file gets lost, and the mod can be removed at any time |

> **Status:** early development. Longer play sessions have not been tested much yet.

## What you need

- Windows
- Your own copy of the game: the **German version 1.004**, as sold on [GOG.com](https://www.gog.com/en/game/pizza_connection_2)

The mod-kit contains no files of the game. It builds everything on your computer from your copy.

<details>
<summary>Which version do I have?</summary>

<br>

The number is in the file `pizza connection ii.ver` in the game folder. Windows shows 1.0.0.1 for `pizza2.exe`, which
says nothing. The mod-kit checks the program before it changes anything and tells you if your version does not fit.

</details>

## Getting started

1. Download the file `Pizza2-Modkit-….zip` from the [releases](https://github.com/neoplay/pizza2-modkit/releases) and unpack it into
   its own folder.
2. Start `Pizza2-Modkit.exe`. If it does not find the game by itself, select the game folder.
   Windows may [warn you](#questions) first.
3. Choose your options and click **Spielen** ("Play").

That's it. The mod is installed on the first start, and later changes are brought into the game the same way. Rest the
mouse on an option to read what it does. The user interface is in German, like the game.

## Building your own city

<p align="center">
  <img src="docs/images/mapeditor.jpg" width="800" alt="The map editor with a view of Berlin, the Brandenburg Gate selected, and the list of buildings on the right">
</p>

Click **Mapeditor** in the mod-kit, take one of the original cities as a template and change it, or start from scratch.
The editor reminds you of what a working level needs, from streets to suppliers, and keeps backups of your work. The
next click on **Spielen** brings the level into the game.

## Questions

<details>
<summary>Windows or my virus scanner warns me about the mod-kit</summary>

<br>

The programs are not signed, because a certificate costs money every year. Windows therefore does not know them and may
show "Windows protected your PC". Click **More info** and then **Run anyway**.

Some virus scanners may also be suspicious, because the mod-kit creates a changed copy of the game's program. That is
exactly its job.

Only download it from the [releases](https://github.com/neoplay/pizza2-modkit/releases) of this project. GitHub builds
them from the source code you see here. If you are still unsure, do not run it, or build it yourself.

</details>

<details>
<summary>Does it change my game?</summary>

<br>

It only adds files. If one of the same name exists, it is backed up first. **Mod entfernen** ("Remove mod") deletes what
was added and restores the backups. Your saved games stay.

</details>

<details>
<summary>The mod-kit says that it may not write to the game folder</summary>

<br>

Windows protects folders such as `C:\Program Files (x86)`. The mod-kit offers to start again as administrator.

</details>

<details>
<summary>The game crashed. What can I do?</summary>

<br>

If the crash report is turned on, look for `modkit-crash.txt` in the game folder and attach it when you report the
problem.

</details>

## For developers

What we found out about the program and its file formats is written down in
[docs/reverse-engineering.md](docs/reverse-engineering.md).

<details>
<summary>Building and testing</summary>

<br>

The programs are written in C and cross-compiled on Linux with MinGW-w64 (`gcc-mingw-w64-i686` on Debian and Ubuntu):

```sh
make            # build/Pizza2-Modkit.exe and build/Pizza2-Mapeditor.exe
make package    # build/Pizza2-Modkit.zip
```

The tests need Wine with 32-bit support, `xvfb-run` and an unmodified game folder. They only work on copies:

```sh
make test GAME_DIR="/path/to/Pizza Connection 2"
```

</details>

## Thanks

- [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) by FunkyFr3sh brings the old graphics to current versions of
  Windows. It is included under its own [MIT license](third_party/cnc-ddraw/LICENSE.txt).
- [pc2fix](https://github.com/mallgrab/pc2fix) by mallgrab, a fix for the American version, inspired the smoother picture
  and the keys for the speed of the game.
- [PizzaConn2-MOD](https://github.com/Spielhecksler/pc2-train-mod) by Spielhecksler, a mod for the American version, had the
  idea to train the whole staff at once.

## License

The mod-kit and the map editor are available under the [MIT license](LICENSE). It does not cover the game itself.

This is a fan project. It is not affiliated with the developers or publishers of the game. All trademarks belong to their
owners.
