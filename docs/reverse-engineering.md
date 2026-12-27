# Reverse engineering notes

Addresses are virtual addresses in the German `pizza2.exe` (image base `0x400000`, 1,581,056 bytes,
linked 2000-10-05, not packed). Section file offsets equal their RVAs, so file offset = address - base.

## PAK archives (`Resources\*.pak`)

| Offset | Content |
|---|---|
| `0x00` | `ResourceFile-ID-7654\n\r` |
| `0x20` | creation date as text |
| `0x60` | directory size, format version (100), obfuscation flag (3 x u32) |
| `0x6c` | directory, followed by the uncompressed data |

Directory byte `i` is decoded as `(b - i) ^ 0xaa`. It holds a u32 count, 20-byte entries and the names
(zero-terminated, code page 1252). An entry is: file time (u64), size, data offset relative to `0x6c`,
name offset relative to the name table. `tools/pak.py` lists and extracts archives.

`main.pak` has texts, city definitions and sprites, `iso.pak` the city graphics, `sound.pak` and
`movie.pak` the media. The executable has no reference to `UPDATE.PAK`: its corrected help texts are never
loaded. They have the same names as the files in `daten\`.

## Resource loading

`sub_402010` opens a resource. If the field `+0x1ab8` of the resource manager is set, it tries loose files
first, otherwise the archives. The game clears it for both managers at `0x43cdd3` and `0x43cf18`; setting
it to 1 enables loose files. Folders are chosen by file type, e.g. `daten\`, `sprites\`, `pictures\`,
`Backgrounds\`. This does not cover `sound.pak`, see below.

## Cities and levels

A city is `daten\<id>.ini`, plain text in code page 1252. Free play lists `daten\*.ini` from disk, then from
the archive, and drops duplicate ids. The position in the list selects sounds, so the original cities must
stay first and in order. The list is sorted by file name, so ids of levels have to come after `yor`; the map editor uses
`z00` to `zzz`. The file cannot be called anything but `<id>.ini`: the level is listed, but the game hangs when it starts.

The city is loaded by its `SHORT` value, not by file name, and needs these files with that id:
`daten\names_<id>.txt`, `sprites\maps\<id>.spr`, `sprites\op_back.<id>.spr` (options page),
`Backgrounds\<id>.tga` and `Isokarten\<id>.iso`. The original campaign also needs
`pictures\pe_missionsbriefing_<id>.tga`. Most missing files crash the game. The map format is described under
"Map files".

City music (`Mus_City_<id>_<n>.wav`), speech (`speech\<id>\`) and the sound of the landmark are looked up by id as well. The
sound engine opens `sound.pak` itself (`0x48b61f`) and ignored loose files in `sound\music\` and `Music\`, also with the
switch at `0x48b62c` cleared, so levels cannot have sounds of their own. `sub_48b6a0` copies the id of the city to offset
0x174 of the sound engine when a game starts or is loaded, and everything else reads it there. For levels the mod-kit puts
the id of the base city there (`use_sounds_of_base_city` in `src/patch.c`). It writes the number of that city plus 100 into
`BESONDERHEIT`, which only matters in the campaign (value 7, `0x411a1e`); saved games contain it. The menu plays the sound of
the landmark by the position in the list (`sub_48de30`), which is patched too. Confirmed with recordings: music, both
landmark sounds, also after loading, and that speech of the base city can be played.

`names_<id>.txt` has the sections `[SURNAME-FEMALE]` and `[SURNAME-MALE]` (first names) and `[NAME]` (family names), read by
`sub_4471d0`. Lines beginning with `/` or `\\` are skipped. Names are cut off after 15 letters; none in the ten cities has more
than 7. All three lists need at least one name. The game combines them at random (`sub_447500`).

`sub_4184a0` reads the file into a structure of 0xc18 bytes, which is part of the city object at offset 4. `sub_421f50` starts
a game. In the campaign (`0x581348` = 0) `sub_4190f0` copies population, difficulty, duration, headquarters levels and goals
from there, while free play uses the setup screen. The number of opponents also counts in the campaign only.

These count in both: `MIETEN`, `KAUFPREIS` and `KOMFORT` (factors, 50 is neutral; `sub_412e40`, `sub_413400`, `0x42c9ed`),
`KLIMA` (`sub_419710`, blends the seasons), `VOLK` (share of each group, `sub_411a90`), `BESUCHER` (`sub_41a160`) and
`GESCHMACK`. `EINKOMMEN` decides which price is fine, see "What guests think of a restaurant". `GEDULT` and `QUALITAET` are
shown in the city information; no calculation with them was found.
The same goes for the tolerance values (`RATTE` to `GRAFFITI`), which are not shown either.

The climate only decides how warm restaurants are (`sub_405cc0`): the temperature of the city plus 15, 12 or 8 degrees for
each heater in a small, medium or large one, between 10 and 30. A guest who comes in leaves again with "Es ist hier zu kalt!"
unless it is warmer than 14 (kids), 16 (teens), 20 (students), 13 (workers), 20 (yuppies), 20 (rich), 24 (seniors) or 17
(tourists) degrees (`sub_40e6d0`, its only caller is `0x4464cd`). Nothing was found that happens when it is too warm. This
is from the code, not tested in the game.

### Campaign

`daten\mission.txt` lists the ids in order. The mission number is at `0x581368`. The end of the campaign is
hard-coded for ten missions (checks at `0x426571`, `0x4d0490`, `0x42250e`, `0x4ce6bb`), and mission speech is
selected by number (`sub_48d020`).

### Goal numbers (`ZIELE`)

Derived from the order of the goal titles in `language.ldf`; spot-checked against the original campaign.

| No. | Goal | No. | Goal |
|---|---|---|---|
| 0 | headquarters level | 22 | training |
| 1 | rat in a rival restaurant | 23 | 50 % share of sales |
| 2 | buy a restaurant | 24 | workers and rich |
| 3 | market share: rich | 25 | ruin 1 opponent |
| 4 | medium restaurant | 26 | protection money |
| 5 | no department stores | 27 | 6 large restaurants |
| 6 | 10 tourists | 28 | protect headquarters |
| 7 | ruin a restaurant | 29 | blow up headquarters |
| 8 | gourmet star | 30 | $100,000 |
| 9 | gourmet stars | 31 | $500,000 |
| 10 | ruin a reputation | 32 | $1,000,000 |
| 11 | 50 % market share | 33 | $2,000,000 |
| 12 | bestselling recipe | 34 | 70 % share of sales |
| 13 | 3 police stations | 35 | 80 % share of sales |
| 14 | protect restaurants | 36 | 80 % market share |
| 15 | fixed style | 37 | market share: kids |
| 16 | pizza sales | 38 | market share: teens |
| 17 | $250,000 | 39 | market share: students |
| 18 | blow up a restaurant | 40 | market share: workers |
| 19 | ruin 2 opponents | 41 | market share: yuppies |
| 20 | blow up headquarters | 42 | market share: seniors |
| 21 | 5 good restaurants | 43 | market share: tourists |

## Time

`timeGetTime` drives everything, there are no fixed frames. A thread (`sub_403840`) runs timers from a list at offset 0x2d1c of
the game (`0x580f08`); `sub_4036b0(function, ms, argument)` adds one.

- The city is drawn by the timer `0x4252e0` every 83 ms (`0x4218cf`), which is 12 pictures per second. Dragging moves the
  view by the distance of the mouse since the last picture, so drawing more often does not make it faster.
- The timer `0x421330` runs every 200 ms and handles a fifth of the citizens (`sub_446fd0`).
- The clock at offset 0x94 of the game has a thread (`sub_41a370`) that waits 3125 ms (offset 0x14) for five minutes.
- The thread `sub_431c20` handles one of six computer players every 100 ms (`0x431ca2`, `0x431caf`, `0x431cb4`).
- Movement (`sub_548950`) and animation (`sub_4638b0`) get the time from seven calls, see `src/speed/speed.c`.

The function `sub_474430` passes a key to the text field with the focus (offset 0x230 of the user interface at `0x581e04`),
then to the shortcuts, and at its end (`0x474477`) to the window. `modkit_speed.dll` looks for its keys there.

Tested at 1, 2, 4 and 8 times the speed with the clock of the game. [pc2fix](https://github.com/mallgrab/pc2fix), for the
American version of the game, had the idea and showed where to look.

## What guests think of a restaurant

**The choice.** Each citizen has a threshold from 30 to 50 (offset 0x2c, drawn at `0x448338`) and an opinion of each company from
-100 to 100 (0x5c). A hungry one collects the restaurants whose circle, or whose poster's circle, he is in, drops those rated
below his threshold (`sub_44bd40`) and goes to the company he likes best. Afterwards `0x44d0ca` changes the opinion by the rating:

| Rating | 96 | 85 | 75 | 65 | 55 | 45 | 35 | 25 | 15 | less |
|---|---|---|---|---|---|---|---|---|---|---|
| Opinion | 100, others -10 | +10 | +8 | +5 | +3 | 0 | -3 | -5 | -10 | -20 |

**The rating** (`sub_407f30`) goes from 0 to 100 for each group: the average of staff, furniture and menu, plus the surroundings.
With advertising for the restaurant that is a fourth part, but not when guests choose. Each part is multiplied by
(100 - 3 * Fachkraft) / 100. **That is a mistake of the game**: +3 is stored as 3 (offset 0x44 of the player), so a good
"Fachkraft" makes everything 9 % worse, although the text on the page for the character promises the opposite. The same formula
is right for prices of the "Einkäufer". Seen in the game: 42 becomes 37 with +3 and 45 with -3.
`correct_ratings` in `src/patch.c` corrects this and the mistake with the national taste below.

The rating of an advertisement by a group (`sub_453b70`) has the same mistake with "Verkäufer" (0x4c and 0x64 of the player) at
`0x453d76`: 72 becomes 65 with +3. Its area grows by 3 % for each point (`0x42eae4`), as promised. The other values of the character
work as the text on their page says.

**After the visit** (`0x44d5d5`) the opinion changes by another rating: the average of staff, furniture, menu and how much this guest
likes the pizza, plus the surroundings. Who waits too long counts as 20 (-10), and stink bombs and the like as 0 (-20).

**Staff** (`sub_406400`, result at 0x17bc of the branch, wishes from `0x564820`). For each of the four averages it gives 25 points,
plus a fifth of what is above the wish or minus a quarter of what is below it. The rest is taken off: a point for each year away
from the best age, 3 for each missing person, and 3 for each guard (times level) above what the group puts up with. "People" is
the average number on duty in the hours the restaurant is open. A manager adds or takes a few points.

| | Kids | Teens | Students | Workers | Yuppies | Rich | Seniors | Tourists |
|---|---|---|---|---|---|---|---|---|
| Qualification | 65 | 75 | 85 | 70 | 95 | 100 | 90 | 80 |
| Speed | 80 | 85 | 95 | 90 | 100 | 70 | 65 | 75 |
| Motivation | 85 | 75 | 80 | 65 | 95 | 100 | 90 | 70 |
| Health | 70 | 75 | 65 | 85 | 90 | 95 | 80 | 100 |
| Age | 20 | 23 | 26 | 32 | 29 | 38 | 41 | 35 |
| Guards | 3 | 1 | 0 | 2 | 8 | 10 | 6 | 4 |
| People | 6 | 7 | 8 | 5 | 11 | 12 | 9 | 10 |

**Furniture** (`sub_406760`) is (3 * min(style, arrangement + care) + music) / 4, minus 10 for each recent attack (0x187c).

- Style (0x17dc): (9 * fit + floor + walls) / 5, with the numbers of the styles: 0 plain, 1 rustic, 2 modern, 3 noble, 4 bare. The fit is the average of `EINFACH`, `MODERN`, `RUSTIKAL` and `EDEL` in the file of the city by
  the share of each style, so 55 are enough for the full value.
- **A mistake of the game**: floor (0x19fc), its colour (0x1a00) and walls (0x1a04) are 4, 0 and 4 in a new restaurant. When the
  player buys a floor, `sub_40c170` only draws it. So it is gone after loading, and the points for the bare floor stay lost. Walls
  (`sub_40c230`) are stored, and so are the floors of the opponents (`0x436be2`). `remember_floors` in `src/patch.c` corrects this.
- Care: (quality - wish) / 8, and half of what the condition is below the wish. Quality only counts chairs, tables, extras and
  decoration.
- Music (0x181c): the average of the taste in the file (`SCHLAGER` to `RADIO`, 0 without music) and the extras: aquarium, piano,
  television, computer, arcade machine, billiards, pinball. Yuppies, rich and seniors want one at most (100, 70 for two, 30 for
  three, 0 for more), the others two or more (100, 70 for one, 30 for none).
- Arrangement (0x17fc, `0x406930`) is the average of two halves, minus the points at 0x1878 (`sub_407820`). They
  begin with 0 and grow with long rows of chairs or tables, few tables and chairs, cold rooms, attacks and a bare floor (factor 0.77,
  so 23 points if there is nothing else). In the first half
  each of matching chairs and tables, a single style, an even distribution and the share of decoration loses 3 points for each
  percent below the wish. The second one is how full the room is (6 points for each percent away from the wish), space around
  the chairs (all or nothing) and the chairs per table (50 for one too many, nothing for more).

| | Kids | Teens | Students | Workers | Yuppies | Rich | Seniors | Tourists |
|---|---|---|---|---|---|---|---|---|
| Quality (`0x564a60`) | 0 | 60 | 0 | 40 | 90 | 100 | 80 | 20 |
| Condition | 30 | 60 | 70 | 40 | 90 | 100 | 80 | 50 |
| Matching % | 0 | 10 | 20 | 30 | 90 | 80 | 40 | 50 |
| Single style % | 0 | 40 | 30 | 20 | 80 | 90 | 50 | 60 |
| Even % | 30 | 50 | 70 | 40 | 90 | 100 | 80 | 60 |
| Decoration % | 25 | 20 | 35 | 15 | 45 | 50 | 40 | 30 |
| Full % (`0x564b40`) | 15 | 30 | 50 | 35 | 20 | 25 | 40 | 45 |
| Space, 0 to 8 | 7 | 5 | 5 | 6 | 8 | 8 | 7 | 6 |
| Chairs per table | 6 | 8 | 7 | 5 | 3 | 1 | 2 | 4 |

**Menu** (`sub_406060`, 0x177c) is the lower one of the price (0x179c) and the average of recipes and variety.

- Price: 100, minus 10 for each dollar the average is above the right price. That is income * factor + base + (11 - difficulty) / 2
  (`0x429240`) with income = `EINKOMMEN` / 50.
- **A mistake of the game**: each restaurant keeps the values until 0x1714 is cleared (`sub_41ad90` does it for all of a company). That
  happens when the price or the list of recipes changes and after loading, but not when a recipe is rated again. The dials of the
  menu page and the guests, who read the same values, did not notice a changed recipe. `renew_menu_ratings` in `src/patch.c` corrects this.
- Variety: 100, minus (missing recipes)^4. Three missing leave 19, four nothing.
- Recipes: the average for the group, see below.

| | Kids | Teens | Students | Workers | Yuppies | Rich | Seniors | Tourists |
|---|---|---|---|---|---|---|---|---|
| Income factor | 3 | 4 | 4 | 3 | 7 | 10 | 3 | 0 |
| Base | 4 | 5 | 8 | 8 | 10 | 8 | 7 | 12 |
| Recipes wanted | 4 | 7 | 9 | 5 | 10 | 3 | 6 | 8 |

**Recipes** (`sub_457e00`). A recipe gets ((look + taste) / 2 + pairs), 0 to 100, plus the price, plus the national taste, plus 10 for
each ingredient that is one of the six favourites of the group (city + 0xfe4, shown in the city information).

- Look (0x264, `sub_457570`) comes from four values, 0 to 100 but the size.
  - Spread (0x244, `sub_457150`, `sub_4566f0`): a picture (game + 0xa0) divides the pizza into 24 fields. Each piece covers an
    ellipse, and its pixels count for the fields they are in (0x1e0). 100, minus 10 for each field with less than half or more than
    twice the average, and 20 more if it is empty. The fields at the top and the bottom are only narrow strips along the rim.
  - Symmetry (0x248, `sub_457210`): for each ingredient and size with fewer than 20 pieces, a piece needs one of the same kind
    opposite the middle (266, 274), at the same distance or further out, give or take 15 pixels. The pairs found give 5, 10, 15 and
    then 20 each, and each missing one costs 10. So it takes seven pairs for 100. Kinds with 20 pieces or more do not count.
  - Size (0x24c, `sub_457400`): how well the size suits the ingredient (ingredient + 0xc8 + size, from -3 to 1), average by weight.
  - Turn (0x258, `sub_456f40`): 100 if the pieces of the pairs are turned by more than 90 degrees against each other on average, else
    0. Only for ingredients and sizes where a turn is visible (`sub_456d10`).
- Taste (0x284, `sub_4576c0`): the share of each kind of ingredient times `GEMUESE` to `GEWUERZ` of the city file. Then each group
  has its own wishes, see the table. Fewer than 20 pieces cost 5 each. A recipe is not unlike
  another one (0x240, `sub_456fa0`) if 80 % of the ingredients are the same with 80 to 120 % of the weight. That includes the recipes of
  the opponents, who begin with the same three. It is only looked at when a recipe is rated.
- Pairs (0x2a4, `sub_457890`): the table at `0x56ca50` has 113 pairs that go together (tomato and mozzarella) and 67 that do not
  (onions and fruit). They count for the kinds of ingredients that the group cares about. More than 20
  points are too much of a good thing: 25 count as 15.
- The sum of these three (0x2c4, `sub_4579c0`) is what the dials of the pizza designer show. An effect of the player adds 10 % for
  each good one (player + 0xa8, + 0xe8) and takes 5 % for each bad one (+ 0x1cc). The game rates a recipe when it is saved,
  when the player looks at another one and when they leave the page (`sub_4541c0` counts the ingredients, `sub_456920` rates), not while the player puts ingredients on it.
  `src/guests/guests.c` lets the dials follow at once, without changing the rating.
- **A mistake of the game**: an ingredient taken back is only marked (+ 0x11 of the piece) and stays at the end of the list. Its weight
  does not count, but it still counts for spread, symmetry, size and the number of pieces. `ignore_ingredients_taken_back` in
  `src/patch.c` corrects this.
- Price (0x2e4, `sub_457a60`): 50 % of what it is above the right price is taken off. Below it there is a bonus.
  Here the right price is higher in larger restaurants (branch + 0x38), by 2 or 4 times the income.
- National taste (`sub_4181e0`): 40 for kinds of ingredients the city likes, -40 for others, averaged over all but tomatoes.
  **Another mistake of the game**: it reads `GESCHMACK` one place too far. The values are for vegetables, cheese, meat, fish, fruit and
  spices, as the icons in the city information show (the comment in the files has another order). But for vegetables the game takes
  the value of cheese, for cheese that of meat and so on, and for spices whatever comes next, which is not 0.

| | Kids | Teens | Students | Workers | Yuppies | Rich | Seniors | Tourists |
|---|---|---|---|---|---|---|---|---|
| Spread | .33 | .7 | | .6 | | | | .33 |
| Symmetry | .7 | .33 | .5 | .2 | .4 | .4 | .33 | .4 |
| Turn | | | | .2 | | .3 | .4 | .33 |
| Right size, each point | | | 50 | | 60 | 30 | 30 | |
| Unusual (0x250), each point | | | 5 | -10 | 5 | 10 | -10 | 10 |
| Fine (0x254), each point | | | 5 | | 10 | 10 | 5 | |
| Unlike all other recipes | | | | | 30 | 5 | 30 | 30 |
| More than 200 g | 10 | 40 | | | | -20 | | |
| More than 300 g, in addition | | | | 40 | -20 | | -20 | 40 |
| Bonus for a low price, at most | 40 | 10 | 20 | 30 | 5 | 0 | 40 | 20 |

**Surroundings** (`sub_407b80`) add these for each guard, punk, star (0x14b4 of the branch, up to 5) and celebrity inside (person types
0x17, 0x16, 0xf and 0x21), and for vermin of three kinds times (count / 5 + 1, at most 4):

| | Kids | Teens | Students | Workers | Yuppies | Rich | Seniors | Tourists |
|---|---|---|---|---|---|---|---|---|
| Guard | 0 | -3 | -5 | 0 | 4 | 5 | 3 | 2 |
| Punk | -7 | 0 | -5 | -3 | -17 | -20 | -15 | -11 |
| Star | 1 | 1 | 2 | 2 | 4 | 5 | 3 | 3 |
| Celebrity | 4 | 16 | 12 | 8 | 28 | 32 | 24 | 20 |
| Vermin 0x1a | -1 | -2 | -2 | -3 | -6 | -7 | -5 | -4 |
| Vermin 0x1b | -1 | -3 | -2 | -4 | -7 | -8 | -6 | -5 |
| Vermin 0x1c | -1 | -1 | -1 | -1 | -2 | -3 | -2 | -2 |

`src/guests/guests.c` shows these ratings in the game, `recipe.c` next to it finds what would improve a recipe the most. The view is at offset 0x290 of the game (4 is an own restaurant, 0x9c). The
handler of the main window (`0x43e150`, registered at `0x43f0c0`) gets the key.

The mayor compares the rating by the rich, without the surroundings, with 75, 78, 81, 84 and 87 for the stars, higher or lower
by (60 - his opinion of the company) / 8.

Checked in the running game, by having it compute the ratings itself: 1500 random recipes with every single value, down to the
pixels in the 24 fields (only the price differs by 1 now and then, by rounding), the menu, music,
style, staff, guards, punks, celebrities, one kind of vermin, stars and attacks. Not checked: the manager, what the mayor does, the
opinion after a visit, and furniture of mixed styles. [openpizza2](https://github.com/zgredex/openpizza2) was the guide.

## Computer opponents

The thread `sub_431c20` gives one of six companies a turn every 100 ms, whatever the time in the game is. The manager (game +
0x90) has 0x168 bytes for each company: 0x40 number, 0x48 hour of the next attack, 0x54 hour it wakes up, 0x70 company, from 0x74
on ten plans (target, tries, plan), 0x114 whether the computer plays it, 0x128 threshold for police, 0x130 anger, 0x134 money.

A turn takes a plan (`sub_43ba60`) and carries it out (`sub_43c260`). If there is none, it goes down this tree and picks by weight
(`sub_43be70`). The names are those in the program (`sub_43c120`), which has a text for each plan.

| Plan | Weight | Plans below it |
|---|---|---|
| 3 komplette KI | | 4 Filiale (80), 15 Syndikat (20), 18 Umfeld anpassen (10) |
| 4 Filiale | 80 | 5 neue Filiale kaufen (20), 6 Filiale optimieren (20 per branch), 14 Filiale abstoßen (5 per branch) |
| 6 Filiale optimieren | | 8 Einrichtung (100 if needed), 11 Filialen überprüfen (40), 9 Manager (20), 10 Rezepte (200 if needed), 12 Lager (20, or 200 if one is missing), 13 Wachen (20) |
| 15 Syndikat | 20 | 17 Gangster verwalten (50), 16 Ärgern (50) |
| 18 Umfeld anpassen | 10 | 19 Werbung, 20 Sicherheit, 21 Bürgermeister, 22 headquarters, 23 Erpressungen (30 each) |

- Anger goes from 0 to 100. It rises by 5 when vermin is put into a branch or a similar attack hits, by 25 for a kidnapped
  employee and falls by 3 for each own attack, by 20 for a bomb. `sub_4381b0` attacks every (100 - anger) / 2 + 1 hours.
- The headquarters decide which attacks there are, one of the levels up to the own one is picked at random: 1 lure staff away,
  2 punks, 3 and 4 vermin, 4 also gangsters and protection money, 5 kill the best cook or waiter, 6 bombs. Victims are picked by
  the number of their branches + 2, never those who pay protection money.
- No new branch while two of the existing ones do badly (one is enough for companies with two or three), and never more than 20.

`0x58134c` is the difficulty, 0 (Tellerwäscher) to 10 (Pate) in free play. In the campaign the reader of the settings (`0x418f78`) turns the percentage of the
city into value * 11 / 100, so 100 % is 11. It changes nothing else than this:

| Address | Effect |
|---|---|
| `0x42d560` | money of the player in free play: 1,000,000, 500,000, 200,000, 100,000, 75,000, 50,000, 40,000, 30,000, 25,000, 22,000, 20,000. Opponents always get 50,000 (`0x42224c`), the campaign uses `STARTGELD`. Both times the percentage of the setup screen |
| `0x43abd0` | opponents sleep for the first 10 - difficulty hours |
| `0x429240` | price that citizens find right: (11 - difficulty) / 2 dollars more, for all companies |
| `0x4389d7`, `0x438ac1` | punks are not sent to a branch with two guards if random(0..10) < difficulty (one guard for graffiti) |
| `0x438d36` | guards of each branch: difficulty * profit / 20,000 + 1, at most anger / 40 + 1 |
| `0x4398ce` | protection money is refused by those who own more than (20 - difficulty) / 10 times as much as the blackmailer |
| `0x431aaa` | threshold for police: random(6..9 * difficulty). A station is bought if threshold * (stations + 1) < anger |
| `0x422642` | position of the player when the first recipes are made |

`BESONDERHEIT` 4, 6 and 9 (Paris, Moscow, New York) set threshold and anger in the campaign to 30/20, 60/40 and 90/90, and keep the
anger there. Seen in the running game: names, money, sleeping time and threshold at difficulty 0 and 10. The rest is from the code;
[openpizza2](https://github.com/zgredex/openpizza2) helped to find the places.

## Training the staff

A person has 0x828 bytes. The staff of a branch is the list at offset 0x1500 of the branch, the branches are the list at 0x148 of
the company. `sub_401570(list, key, 0)` finds an entry, by position or by id (from 100000 on). For the staff it returns a pointer
to the pointer.

| Offset | Meaning | Offset | Meaning |
|---|---|---|---|
| 0x04 | qualification | 0x14 | qualification still to come |
| 0x08 | speed | 0x18 | speed still to come |
| 0x0c | motivation | 0x1c | motivation still to come |
| 0x10 | health | 0x20 | health still to come |
| 0x38 | age, lowers the values shown | 0x824 | job: cook, manager, service, errand boy |

- `sub_411410(training)` starts a training: 0 qualification, 1 raise of the salary, 2 cure, 3 speed. It sets 20 points to come,
  which `sub_4111e0` hands out one by one while the person works. Nothing stops at 100.
- `sub_4113a0(training)` is the price: the square of the value divided by 10, 500 for a cure.
- The player's effects (game + 0x224, then + 0xa8) change it. They count down: 0xdc free trainings, 0xe0 free cures, 0x1c0 and
  0x1c4 the same for 50 % more.
- `sub_4c81d0` shows a person. It hides the buttons while a training runs (not during a cure), the one for the
  qualification of errand boys, and all of them below headquarters level 2 (city + 0xc20 + 4 * number of the company).
- `sub_4059c0(category, amount, deduct, -1)` pays from the money of the company (double at 0x108), if there is enough.

The page of a restaurant for its staff has the handler `0x497bd0(page, id, event, value)`, stored at offset 0x48 of the page
(game + 0x264). `sub_422e00(id, title, text, ...)` asks a question, and "O.K." sends the id to the page as event 0x23.
`src/training/training.c` puts its own handler in front of it. [PizzaConn2-MOD](https://github.com/Spielhecksler/pc2-train-mod),
for the American version, had the idea and documents the same structures.

## Dragging the view

`0x42557b` applies right-button drags: the deltas at `0x580ef8`/`0x580efc` are added to the view position, or
subtracted if `0x581230` is set. That flag belongs to the in-game option "Scrollrichtung umkehren" and is not
saved.

## Hidden keys

The handler at `0x43e150` gets all keys as characters (event 14). Typing Ctrl+S, T, O, L, P one after another in a game sets
`0x581dd8`, which turns on a mode for developers. The credits name Carsten Stolpmann as a programmer. Seen in the unmodified
game unless noted:

- Always: Ctrl+P saves `pizza_shot<n>.tga`, Ctrl+F looks for a person by name, Ctrl+B jumps to the city hall, stadium or
  prison, Ctrl+Q opens the page for saving (or saves again, from the code).
- Only in that mode: Ctrl+K opens "KI Status" with the money of each company and its AI, M starts the next mission, F9 sets the
  clock to 100 ms instead of 3125. From the code, not seen: G answers a mission, Enter (`0x430b60`) checks the goals, F7
  switches the sound, Pause.

## Crash reports

`src/crashlog` is a library the patched executable loads from its new entry point. It appends a report to
`modkit-crash.txt` in the game folder. Addresses without a module name are in `pizza2.exe` (image base `0x400000`),
injected code starts at `0x55c500`. The game has no frame pointers, so the list of callers also contains old values.

`sub_482e80(format, ...)` was the game's error log. It is empty in the release version, but still called in 99 places;
the library fills it in and adds the last messages to the report. The game state is at `[0x580f08]`: `+0x290` page (4
restaurant, 5 recipes), `+0x298 + page * 4` sub page, `+0x344` furniture in hand, `+0x2fc` current map, `+0x94` clock.

## Isometric maps

City and restaurant interiors share one renderer (`this` is the map object). `+0x0c`/`+0x10` cell size, `+0x1c`/`+0x20`
columns and rows, `+0x24`/`+0x28` view position, `+0x2c`..`+0x38` scroll limits, `+0x10168`..`+0x10174` margins,
`+0x4c` array of 12-byte cells whose third field points to the tile (null outside the map).

- `sub_544100` finds the cells in the corners of the view with `sub_543d20`. It used to dereference the null tile
  when the view was larger than the map: a small restaurant is about 750 pixels wide, the 21:9 view 1228.
- `sub_429350` checks whether furniture fits under the mouse and dereferenced the same null tile when the mouse was
  outside the map, which is easy in the wide view. Patched at `0x4293a7`. The other users of `sub_543d20` look up
  people and objects, which are always on the map.
- `sub_543820` computes the scroll limits. The patch at `0x543a21` centres maps narrower than the view.
- Fully zoomed out, a picture of 1600 pixels or more still crashes in `sub_543d20`; the cause is not understood.
  At 21:9 this zoom level shows black on the right and a city name bar that is too short.

The floor plan of a restaurant is drawn on top of one sprite with everything around it: `isodaten\sprites\filiale_<size>_<style>_back.spr`, named in the `.STY` file. Its offset (+11 and +13 in the header) places it, and its width limits
scrolling (`0x5439ab`). The paving repeats after (88, 44) and (88, -44) pixels, which `src/room.c` uses to continue it.
To see medium and large restaurants, set the second number of `FILIALEN` in `daten\lon.ini` to 1 or 2 and start the
London mission.

## Saved games and changed levels

A saved game (`Save\Games\save_<n>.piz`) brings its city along: objects, path networks and the values of `<id>.ini`. Tested with a game
in Berlin: without trees, without buildings, with half of the path nodes, with another name and income, and even without
`Ber.iso`, it loaded and played as before. Only what is found by the id of the city comes from the files as they are now, above all the
ground picture. So an old game shows the new ground under the old objects.

If the level is gone, the game crashes while loading, because the ground picture is missing (`0x54ad88`, reading 0).

## Map files

`Isokarten\<id>.iso`, loaded by `sub_542080`; `tools/citymap.py` reads, writes and draws them. The ground (streets, water,
shadows) is a finished picture of 4096x2048 pixels, `Backgrounds\<id>.tga`. The map file holds what stands on it and where
people and cars move. All values are little endian, 32 bits unless noted, and -1 means none.

- Header, 32 bytes: version 16, 0 = names follow object numbers, cell size (64x32 in cities, 16x8 in restaurants), size of
  the visible area, columns, rows.
- Start view x, y (ignored: Rome opened at the same place with another one); four scroll limits (recalculated); 1, 1, 0, 0; 1;
  1 = has a background; its name (30 bytes, ignored, the picture is found by id); the highest node number (u16) and 4 bytes 0.
- Number of footpath nodes and car nodes, then the nodes, 34 bytes each: u8, number (i16), u8, u8, cell, x, y, eight links
  (i16, index into the same list), u8. Footpaths link in both directions, car lanes only in driving direction. x and y are
  the middle of the cell on the ground.
- Cells row by row. `1, n` skips n empty cells. Other cells: 0, own index, i16 -1, *crossing* (0 or -1), 0, 0, 0, -1, four
  bytes 0, then two object numbers (ground layer, used by unfurnished restaurants only; object), each followed by a
  50-byte name if it is not -1.
- A final 0.

The cell in column c and row r is at `x = (rows - r + c) * width / 2`, `y = (r + c) * height / 2`. The ground picture starts at
the first two scroll limits plus (256, 128). Sprites are centred on the cell. Those wider than a cell end three cell heights
below y, the ground under a cell is one cell height below y.

Nothing else is hidden in the maps of the ten cities: all fields given as constants above have the same value everywhere,
except for the last byte of car nodes. It is 0 in nine cities and differs without a pattern in 381 nodes of Paris, which
starts and runs the same with zeros.

*Crossing* cells have no object, apart from one cell each in London, Paris, Rome and Tokyo. They lie on the zebra
crossings, which was checked against the pictures of London, Rome and Berlin.

A changed map was tested in the game as a custom level: removed and exchanged buildings and new objects appear, people and
cars keep moving. Restaurants for rent
can be moved. Not tested: maps of another size.

The game still contains parts of the developers' map editor (for example `sub_5470d0` links two nodes and complains about
wrong slopes). From its code and the ten cities, all confirmed with changed maps unless noted:

- Offset 110 of the header is the highest node number (u16). Numbers are unique in both networks.
- Footpaths run in eight directions along cells, car lanes only along rows and columns. No city has nodes without successor,
  and each network is connected. Dead ends and separate parts do not crash the game.
- `sub_411aa0` places half as many cars as there are citizens, 100 at most, on random car nodes with exactly one successor, if
  the cell (`sub_54c440`) and the next one in driving direction are free. It repeats until it succeeds, so with too few nodes
  the game hangs while loading. The cities have a node in nearly every cell of a lane; the editor adds them when it saves.
- `sub_54a630` looks for a footpath in a straight line from every building, in the direction it faces first and then in the
  others, up to 800 pixels far, and inserts a node there. Without any footpath in reach it never ends. The object numbers
  that count as buildings are in the table at `0x566698` (type, first, last).
- Fifteen kinds of buildings must exist, or the game crashes or hangs. `sub_414530` picks a building of a kind and returns
  NULL if there is none, which the following uses do not check:
  - At the start `sub_411aa0` creates people whose place is a home, a hotel, the city hall or the prison.
  - Every 48 to 192 hours people leave by the station (`sub_42c5c0`). Events send people to the stadium (`sub_44c3d0`).
  - Every 24 to 96 hours `sub_417b60` rebuilds something. `sub_4178f0` returns a kind that is below its minimum (pubs 5,
    department stores 6, offices 4, factories 4, schools 3, universities 4, banks 4, hotels 4, cinemas 3, homes 20, opera 1),
    and an existing building of that kind is the model. If there is none, one branch crashes and the other searches forever.

  All of this was tested with stripped maps, the later events with a copy of the program that triggers them every hour. A
  city with only these fifteen kinds survives them. Of buildings made of several objects only the one in the table at
  `0x564fb4` (object, x, y, direction) counts, for example `H_STADTVERA` and `H_KNASTA`.
- Not needed, but used: empty restaurants and storehouses can be rented (others have to be built), errand boys buy at the
  nearest department store until a storehouse has a supplier, and each group of citizens has its own places to go
  (`sub_449f80`): among others sights, churches, parks (`H_PAVILLON`) and playgrounds (`KLETTERHAUS`). They stay at home if
  a kind is missing. All cities have five suppliers.
- `sub_547ec0` finds ways. It has room for 6000 nodes (from the code, not tested). Its "tempstack exceeded" at 400 nodes is
  harmless; a way of 717 nodes works.

### Ground pictures

`backgrounds\<id>.tga` is painted as a whole: no two cells are alike, and the game has no ground tiles. Everything follows the
grid, though. A lane is one cell wide, kerbs run along the edges of cells, centre lines between two cells, and zebra
crossings fill whole cells. The game accepts any palette. The map editor recognises the surface of each cell
(`src/editor/surface.c`) and puts new ground together from cells with the same surroundings (`src/editor/ground.c`).
Tested in the game: painted streets, a picture that mixes two cities, and a city whose ground was painted completely anew.

The small map `sprites\maps\<id>.spr` in `main.pak`, shown when choosing a city and in the corner of the screen, is the whole
ground picture with all objects, squeezed to 128 x 128 pixels and about 10 % darker. Its pixels are not run-length encoded.
`src/editor/preview.c` creates it.

### Objects

`isodaten\isodaten.idx` in `iso.pak` lists 2467 objects: u8, name (50 bytes), three flags for the sprites of other zoom
levels, number of animations, then for each four bytes, name (15 bytes) and file (50 bytes). The object number is the
position in this list. Names tell the purpose: `H_` buildings with a function (`H_LEERPIZZ` empty restaurant, `H_LAGERLE` empty
storehouse, `H_LIEFERANT` supplier, `H_STADTVER` city hall, which is the landmark of the city), `W_` homes, `B_` trees. The digit
at the end is the direction.

The first 1612 objects are for restaurants, the others for cities; no map uses both. `BAU_HQ`, `BAU_LAGER`, `BAU_PIZZ`,
`BAU_POLIZEI`, `H_BAUSTELLE`, `H_HQ`, `H_LAGER_`, `H_PIZZ` and `H_RUINE` appear in no city, the game puts them there while playing.

Large buildings consist of up to five objects (`H_BAHNHOF`, `H_KNAST`, `H_STADION`, `H_STADTVER` and most `S_` sights). All
cities put them together with the same offsets for each direction; `src/editor/composites.c` lists them. Only the prison in
Rio lacks a part.

How much ground an object covers is not in the map or this list. Pictures are drawn as if every object stood on 3 x 3 cells
around its own, and none covers more. The exact footprint follows from the lower edge of the picture (`find_footprint` in
`src/editor/assets.c`). In all ten cities at most 0.1 % of the paths and lanes run through a building's footprint, compared
to 8 to 21 % when they are moved by a few cells. The footprints of two buildings never overlap in any city;
small things such as fences and lamps often stand partly in others.

## Widescreen

The picture stays 600 pixels high and gets wider: `width = 600 * screen width / screen height`, rounded down
to a multiple of 8 and limited to 800..1440. cnc-ddraw scales it to the monitor
or to a window. The view never moves when the mouse touches an edge, so the mouse does not have to stay in the window.
The right button released outside is not noticed, the game would drag on (state 1 at offset 0x2d98 of the game).
`notice_release_outside` turns the next mouse move into the missing message.

- Display mode: `0x56d604` (width), `0x56d608` (height), always 16-bit colours. `sub_467b30` sets it and creates the
  surfaces. Its errors are ignored: if Windows refuses the mode, the game crashes at `0x469c04` because there is no primary
  surface. cnc-ddraw accepts it, which is why the mod-kit always installs it.
- City viewport: `0x577180`/`0x577184` (current) and `0x577188`/`0x57718c` (default), 596x551.
- `sub_4737f0(x, y, sprite, callback)` creates sprite windows, `sub_4738d0` picture windows at 0,0. Both are
  redirected to code in the padding after `.text` (`0x55c500`) that shifts the window.
- `BG001.spr` is the HUD frame. Its gadgets have fixed positions; those of the right-hand group are listed in
  `src/hud_table.h`.
- The minimap window is created at `0x42190e`.
- The picture on the options page (`OP_BACK.<id>.spr`) is a gadget at x=0, created at `0x53b7e8`. In
  widescreen the name pattern at `0x576334` becomes `OP_WIDE.%s.spr`; the wide pictures come from `src/pause.c`.
- Pictures drawn by `sub_4670f0` need a palette: it silently skips those with more than 16 bits. That applies to the
  loading picture (`Pe_loading.tga`, drawn at x=0 over the last video frame) and the building sites of restaurants
  (`BAUHINTERGRUND_*.tga`). Picture windows accept 24 bits.
- `sub_43f190` turns a copy of the screen grey. The number of pixels, 800 * 600, is at `0x43f1fe`.
- `RQ_MISSION.spr` is the info box for tutorial and mission messages. Its right edge is cut to fit the HUD
  frame, so it moves with the right-hand panels.

### Windows and pages

A window has an outer rectangle at `+0x08` (picture, dirty area) and an inner one at `+0x18` (origin and, originally,
clipping of its gadgets). `sub_47eb60` sets both. Picture windows take their size from the picture, so a page is widened by
giving it a wider picture and moving only the inner rectangle. `0x47f125` and `0x47f159` are patched to clip to the outer
rectangle. The picture name is at `+0xf8`. The game loads 24-bit TGA files too.

The recipe page (`BG002.tga`) and the statistics page (`BG003.tga`) work this way, see `src/pages.c`. Their clock, date, money and logo are gadgets at y >= 551;
the functions that add gadgets move them to the left edge. The individual statistics are sprite windows on top of `BG003.tga`.

Placing ingredients uses screen coordinates in the main window's message handler (`sub_43dec0`): the borders at `0x43eb78`,
`0x43ec4b` and `0x43ec79`, the dough mask (`mask.tga`, 800x600) in `sub_46d330` and the drop position passed on at
`0x43e9c7`. All are converted to page coordinates. The 800 in `sub_46d330` is the width of the mask and must stay.

### 8-bit sprites (`.spr`)

33-byte header, run-length data, palette. Header: data size (u32 at 0), width and height (u16 at 7 and 9,
repeated at 19 and 21), data size again (u32 at 25), run key (byte 29). In the data, the key byte is followed
by the number of transparent pixels; every other byte is one pixel. Runs do not cross rows.

### Animations (`.ani`)

u32 number of sequences and of frames, frames again, u16 version (1 or 2), `ca42`. A 28-byte sprite header follows; the run key is
byte 44 of the file. After 152 bytes for each sequence and a u32 with the size of the rest come arrays with one value for each
frame: width, height, x, y (u16) and data size (u32, u16 in version 1). Then the frames, encoded like sprites, and the palette.

## Unused content

Not named by the program or any data file: `intro_hand_s.bik`, `mus_trouble.wav`, `sfx_action_smells_*.wav`,
`startscreen00.tga`. Objects that no city uses: empty restaurants and storehouses of the sizes B and C, `BAUMGITTER`,
`W_KLASS_E` (unfinished) and the signs `S_ENDE30`, `S_BUSH_L` and `S_FUSSGANG_L`.
