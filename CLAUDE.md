# Pizza2-Modkit

Win32 program in C that patches a user's own copy of Pizza Connection 2. Background on the game's file
formats, addresses and the reasons behind the patches: `docs/reverse-engineering.md`. Read it before
touching `src/patch.c` or adding a level feature, and extend it when you learn something new.

## Commands

- `make`, `make package`: need `gcc-mingw-w64-i686`
- `make test GAME_DIR=...`: needs Wine (`wine32:i386`), `xvfb-run` and an unmodified game folder; about 15 seconds
- `python3 tools/citymap.py verify GAME_DIR`: reads and writes all maps of the game, also has `info` and `draw`
- `make format`: clang-format; run before committing

## Releases

Run the tests, add a section `## vX.Y.Z` to `CHANGELOG.md`, push it, then push a tag of that name
or start the workflow by hand on GitHub ("Actions", "Release", "Run workflow"). Sessions in the cloud may not push tags.
`.github/workflows/release.yml` builds the package and publishes it; versions below 1.0 are marked as early ones.

## Rules

- Never commit game files or anything extracted from them. Everything is generated from the user's copy.
- Do not remove or work around copy protection.
- English for code, comments, file names, commit messages and documentation. User-visible text is German
  and lives only in `src/messages.h`. Level files keep the game's German keywords.
- `README.de.md` is the German version of `README.md` for the players. Change both together; the part for developers is
  only in English.
- The README stays general: highlights in a few words, no descriptions of individual options (those are tooltips).
- Pictures in `docs/images` show the artwork of the game only where the owner of the repository asked for it (the map
  editor in the README). Ask before adding another one.
- Never modify `pizza2.exe` or the PAK archives. Every file written to the game folder must go through
  the payload and manifest (`src/payload.c`, `src/install.c`), so removal restores the folder exactly.
- Every patch verifies the original bytes first and fails without writing anything.
- Keep upgrades from released versions working (old manifest, backup suffix, setting names).

## Testing

- `tests/golden.txt` holds hashes of generated executables and HUD frames. A mismatch means the patch
  output changed. Update a hash only after checking the new output in the running game.
- The file tests do not start the game. For patch changes also start it in Wine and look at screenshots.
- Wine needs a clean environment (`env -i ...`, see `run_wine` in the tests); it crashed otherwise.
- Without cnc-ddraw the game needs a screen that offers the exact mode, e.g. Xvfb at 1432x600 for 21:9.
  Otherwise it crashes on start. That is why cnc-ddraw is always installed: Windows may
  refuse even the original mode (800x600 with 16-bit colours).
- Test whether a page still works, not only how it looks: placing ingredients was broken in widescreen for a while and
  no screenshot showed it. Compare with the unmodified game. Ingredients need slow synthetic clicks (move, wait, hold).
- Start the game with its full path. It derives its folder from `argv[0]`.

## Verification status

Seen working on a user's 21:9 monitor: installation, campaign start, the scaled city view. Tested in Wine at 21:9:
restaurants of all three sizes, saving, loading (also saves of the original in the mod and the other way round),
and sound, recorded through a PulseAudio null sink. Still open: longer play sessions.

`src/speed/speed.c` (keys 1 to 4), `src/training/training.c` (keys K, T, F on the staff page) and `src/guests/guests.c` (key G in
a restaurant and, `recipe.c`, in the pizza designer) are libraries for the game, like
`src/crashlog`. They check all places they change at run time and change different ones, so each works without the other.

`src/theme.c` holds the colours of both programs and paints their buttons. `src/pizza.ico` is our own drawing; the owner wants no
artwork of the game in the look of the programs.

`src/status.c` decides what the window of the mod-kit offers: nothing but the folder without a usable game. The game is the German version 1.004 from GOG.

Known gaps: in widescreen the city zoomed out completely has a black strip. Monitors wider than 24:10 get bars, see `MAX_WIDTH`.

Menus, the loading picture and videos keep their original format with black sides on purpose.
For a crash report from a user see "Crash reports" in `docs/reverse-engineering.md`. Package after committing, so that the
report names the commit instead of `-dirty`.
The map editor (`src/editor`) is a second program in the same folder. It edits objects, footpaths, car lanes, zebra
crossings and the ground picture. `map.c` is the model and file format, `document.c` the
level with its undo history, `scene.c` the drawing, `scaled.c` the smaller copies of it that are kept so that moving the view is fast, `canvas.c` the interaction,
`network.c` and `path_tool.c` the path networks, `check.c` what the game cannot cope with,
`surface.c`, `ground.c` and `ground_tool.c` the ground. `levels/<id>.sfc` lists the surfaces of an own ground picture.
`preview.c` makes the small map, `levels/<id>.spr`. `composites.c` knows
which objects form one building. `overlap.c` finds objects that stand in each other. `settings.c` reads and
writes the values in `levels/<id>.txt`, `settings_dialog.c` is their window. `categories.c` sorts the objects for the list. `names.c` gives them German
names and searches. `people.c` reads and writes the names of the citizens,
`levels/<id>.nam`. `backup.c` keeps earlier versions in
`levels/backup/<id>/`, `autosave.c` protects unsaved changes there. `measures.c` finds out what is usual in the
original cities, `report.c` shows it in the window of the extended check. A level's map and ground are
`levels/<id>.iso` and `levels/<id>.tga` in the mod-kit folder. Maps are made from the user's game, so never commit them.
A campaign of our own is not planned.
