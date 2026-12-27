#!/bin/bash
# File-level tests. Runs the mod-kit in Wine on throwaway copies of an original game folder.
# Usage: tests/run_tests.sh GAME_DIR
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
GAME=${1:-}
[ -f "$GAME/pizza2.exe" ] || { echo "usage: $0 GAME_DIR (an unmodified game folder)"; exit 2; }
GAME=$(cd "$GAME" && pwd)
WORK=$(mktemp -d)
cleanup() { # Wine keeps writing to its prefixes until its servers have ended
    for prefix in "$WORK"/prefix*; do
        for option in -k -w; do env -i PATH="$PATH" HOME="$WORK/home" WINEPREFIX="$prefix" timeout 10 wineserver $option; done
    done
    rm -rf "$WORK"
}
trap cleanup EXIT

run_wine() { env -i HOME="$WORK/home" PATH="$PATH" LANG=C.UTF-8 WINEARCH=win32 WINEPREFIX="$PREFIX" \
    WINEDEBUG=-all WINEDLLOVERRIDES=mscoree,mshtml= timeout 60 ${WITH_SCREEN:-} wine "$@"; }
mkdir -p "$WORK/home"
PREFIX=$WORK/prefix run_wine wineboot -i >/dev/null 2>&1

# Each group of tests gets its own prefix and kit, so groups can run in parallel.
setup() {
    PREFIX=$WORK/prefix-$1 KIT=$WORK/kit-$1 GROUP=$1
    cp -a "$WORK/prefix" "$PREFIX"
    mkdir -p "$KIT"
    cp -r "$ROOT/build/Pizza2-Modkit.exe" "$ROOT/build/Pizza2-Mapeditor.exe" "$ROOT/levels" "$ROOT/third_party/cnc-ddraw" "$KIT/"
}
report() { if [ "$1" = 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; sed 's/^/      /' "$KIT/modkit-log.txt"; fi; }
new_game() { # the large archives are only linked
    DIR=$WORK/game-$GROUP-$1
    mkdir -p "$DIR/Resources"
    find "$GAME" -maxdepth 1 -type f -exec cp --no-preserve=mode {} "$DIR/" \;
    cp -r --no-preserve=mode "$GAME/Isokarten" "$DIR/"
    ln -s "$GAME"/Resources/* "$DIR/Resources/"
}
modkit() { run_wine "$KIT/Pizza2-Modkit.exe" "--game=Z:${DIR//\//\\}" "$@"; }
fingerprint() { (cd "$DIR" && { find . -type f -print0 | sort -z | xargs -0 sha256sum; find . -type d | sort; } | sha256sum); }
golden() { (cd "$DIR" && sha256sum "$2" | cut -d' ' -f1 | grep -qx "$(awk -v k="$1" '$2==k{print $1}' "$ROOT/tests/golden.txt")"); }

test_output() {
    setup output; new_game a; local before after r
    before=$(fingerprint)
    for r in 1280x1024 1920x1080 3440x1440 5120x1440; do
        modkit --resolution=$r --install && golden "exe-$r" pizza2_modkit.exe
        report $? "executable for $r"
        [ $r = 1280x1024 ] || { golden "frame-$r" sprites/BGW01.spr; report $? "HUD frame for $r"
            golden "recipe-$r" pictures/BGP02.tga; report $? "recipe page for $r"
            golden "statistics-$r" pictures/BGP03.tga; report $? "statistics page for $r"
            (cd "$DIR/sprites" && cat op_wide.*.spr >"$WORK/pause.spr"); DIR=$WORK golden "pause-$r" pause.spr
            report $? "pause pictures for $r"
            (cd "$DIR/isodaten/sprites" && cat filiale_*_back.spr >"$WORK/rooms.spr"); DIR=$WORK golden "rooms-$r" rooms.spr
            report $? "restaurants for $r"
            (cd "$DIR/pictures" && cat BUILDSITE_*.tga Pw_loading.tga >"$WORK/other.tga"); DIR=$WORK golden "other-$r" other.tga
            report $? "loading picture and building sites for $r"; }
    done
    after=$(fingerprint); modkit --resolution=5120x1440 --install
    [ "$(fingerprint)" = "$after" ]; report $? "installing twice changes nothing"
    modkit --resolution=1920x1080 --without=widescreen --windowed --install
    [ -e "$DIR/daten/znb.ini" ] && golden exe-window pizza2_modkit.exe
    report $? "original width without widescreen"
    setting() { tr -d '\r' <"$DIR/ddraw.ini" | grep -qx "$1"; }
    setting fullscreen=false && setting width=1200 && setting height=900; report $? "the window is enlarged to fit the screen"
    sed -i 's/^width=.*/width=1000\r/; s/^height=.*/height=750\r/; s/^posX=.*/posX=70\r/' "$DIR/ddraw.ini" # as cnc-ddraw does
    modkit --resolution=1920x1080 --without=widescreen --windowed --install
    setting width=1000 && setting height=750 && setting posX=70; report $? "the window stays where the player left it"
    modkit --resolution=1920x1080 --windowed --install; setting width=1596 && setting posX=-32000
    report $? "a picture of another shape gets a new window"
    sounds() { cmp -s <(dd if="$DIR/pizza2_modkit.exe" bs=1 skip=$((0x8b6bb)) count=6 2>/dev/null) \
        <(dd if="$GAME/pizza2.exe" bs=1 skip=$((0x8b6bb)) count=6 2>/dev/null); }
    ! sounds && [ "$(tail -n 1 "$DIR/daten/znb.ini" | tr -d '\r')" = $'BESONDERHEIT\t100' ]
    report $? "levels sound like their base city"
    modkit --resolution=1920x1080 --without=smooth,speed_keys,training,guests,fixed_ratings --install
    [ ! -e "$DIR/modkit_speed.dll" ] && [ ! -e "$DIR/modkit_training.dll" ] && [ ! -e "$DIR/modkit_guests.dll" ] && cmp -s <(dd if="$DIR/pizza2_modkit.exe" bs=1 skip=$((0x218cf)) count=2 2>/dev/null) <(printf 'jS')
    report $? "without its options the game keeps its pace and staff page"
    modkit --resolution=1920x1080 --without=levels --install
    sounds && [ ! -e "$DIR/daten/znb.ini" ]; report $? "without levels the sounds stay as they are"
    modkit --resolution=1920x1080 --without=texts,levels,widescreen,crash_log,smooth,speed_keys,training,guests,fixed_ratings --install
    [ "$(diff -rq "$GAME" "$DIR" | grep -c "Only in $DIR")" = 4 ]; report $? "everything off leaves executable, manifest and cnc-ddraw"
    modkit --resolution=1920x1080 --install; setting fullscreen=true && setting width=0; report $? "the whole screen is used again"
    echo posX=5 >>"$DIR/ddraw.ini"
    [ -e "$DIR/modkit_crashlog.dll" ] && [ -e "$DIR/modkit_speed.dll" ] && [ -e "$DIR/modkit_training.dll" ] && [ -e "$DIR/modkit_guests.dll" ]
    report $? "crash logger and the libraries for the keys are installed"
    echo report >"$DIR/modkit-crash.txt"
    modkit --remove; report $? "remove succeeds"
    [ "$(fingerprint)" = "$before" ]; report $? "game folder is identical after removal"
}

test_user_files() {
    setup user; new_game a; local before edited
    echo mine >"$DIR/ddraw.dll"; mkdir "$DIR/daten"; echo mine >"$DIR/daten/st_info.txt"; before=$(fingerprint)
    modkit --resolution=1920x1080 --install
    [ -e "$DIR/ddraw.dll.pre-modkit" ] && [ -e "$DIR/daten/st_info.txt.pre-modkit" ]; report $? "existing files are backed up"
    modkit --remove; [ "$(fingerprint)" = "$before" ]; report $? "existing files are restored"
    new_game b; modkit --resolution=1920x1080 --install
    echo edited >>"$DIR/daten/fi_info.txt"; edited=$(sha256sum <"$DIR/daten/fi_info.txt")
    modkit --resolution=1920x1080 --install; modkit --remove
    [ "$(sha256sum <"$DIR/daten/fi_info.txt")" = "$edited" ]; report $? "files edited by the user survive"
    new_game c; before=$(fingerprint); echo mine >"$DIR/ddraw.dll"; before=$(fingerprint)
    modkit --resolution=1920x1080 --install # turn it into an installation of the first release
    mv "$DIR/modkit-installed.txt" "$DIR/modkit-installiert.txt"; mv "$DIR/ddraw.dll.pre-modkit" "$DIR/ddraw.dll.vor-modkit"
    modkit --resolution=1920x1080 --install; [ ! -e "$DIR/modkit-installiert.txt" ] && [ -e "$DIR/ddraw.dll.pre-modkit" ]
    report $? "old manifest and backups are migrated"
    modkit --remove; [ "$(fingerprint)" = "$before" ]; report $? "migrated installation is removed completely"
    new_game d; before=$(fingerprint); modkit --resolution=1920x1080 --install # reduce to the files of the script release
    rm "$DIR/modkit-installed.txt" "$DIR"/sprites/op_wide.*.spr
    rm -r "$DIR/isodaten" "$DIR"/pictures/{BGP0[23],Pw_loading,BUILDSITE_*}.tga; mv "$DIR/pizza2_modkit.exe" "$DIR/pizza2_mod.exe"
    modkit --resolution=3440x1440 --install; modkit --remove
    [ "$(fingerprint)" = "$before" ]; report $? "script release is adopted and removed completely"
}

test_bad_input() {
    setup input; new_game a; local before
    status() { modkit --status; [ $? = "$1" ] && grep -q "$2" "$KIT/modkit-log.txt"; }
    status 0 "noch nicht installiert" && modkit --resolution=1920x1080 --install && status 0 "ist installiert" &&
        modkit --remove && status 0 "noch nicht installiert"; report $? "installed mod is recognised"
    modkit --resolution=1920x1080 --install; chmod a-w "$DIR/modkit-installed.txt"; before=$(fingerprint)
    ! modkit --resolution=1280x1024 --install && ! modkit --remove && [ "$(fingerprint)" = "$before" ]
    report $? "nothing changes without the right to write"
    chmod u+w "$DIR/modkit-installed.txt"; modkit --remove
    printf XX | dd of="$DIR/pizza2.exe" bs=1 seek=$((0x3cdd3)) conv=notrunc 2>/dev/null; before=$(fingerprint)
    ! modkit --resolution=1920x1080 --install; report $? "unknown executable is rejected"
    [ "$(fingerprint)" = "$before" ]; report $? "rejecting changes nothing"
    status 1 "passt nicht" && mv "$DIR/pizza2.exe" "$DIR/other.exe" && status 1 "keine pizza2.exe" &&
        cp "$GAME/pizza2.exe" "$DIR/" && rm "$DIR/Resources/iso.pak" && status 1 "fehlen Dateien"
    report $? "unusable game folders are recognised"
    new_game b
    sed 's/"znb"/"zzz"/' "$KIT/levels/znb.txt" >"$KIT/levels/zab.txt"; echo broken >"$KIT/levels/ber.txt"
    sed 's/"znb"/"zol"/; s/BASE/BASIS/' "$KIT/levels/znb.txt" >"$KIT/levels/zol.txt"
    modkit --resolution=1920x1080 --install
    [ -e "$DIR/daten/znb.ini" ] && [ ! -e "$DIR/daten/zab.ini" ] && ! grep -aq broken "$DIR/daten/ber.ini"
    report $? "broken levels are skipped, good ones installed"
    [ -e "$DIR/daten/zol.ini" ]; report $? "old BASIS keyword still works"
}

test_maps() {
    setup maps; new_game a
    WITH_SCREEN="xvfb-run -a" run_wine "$KIT/Pizza2-Mapeditor.exe" "--check=Z:${DIR//\//\\}"; report $? "map editor reads and writes all cities"
    sed 's/"znb"/"z00"/' "$KIT/levels/znb.txt" >"$KIT/levels/z00.txt"
    cp "$DIR/Isokarten/Lon.iso" "$KIT/levels/z00.iso"; echo ground >"$KIT/levels/z00.tga"; echo preview >"$KIT/levels/z00.spr"; echo Jäger >"$KIT/levels/z00.nam"
    modkit --resolution=1920x1080 --install
    cmp -s "$DIR/Isokarten/z00.iso" "$DIR/Isokarten/Lon.iso" && cmp -s "$DIR/Isokarten/znb.iso" "$DIR/Isokarten/Ber.iso" &&
        [ "$(cat "$DIR/Backgrounds/z00.tga")" = ground ] && [ "$(cat "$DIR/sprites/maps/z00.spr")" = preview ] &&
        [ "$(iconv -f cp1252 -t utf8 "$DIR/daten/names_z00.txt" | tr -d '\r')" = Jäger ]
    report $? "levels with a map, ground and names of their own"
}

for group in test_output test_user_files test_bad_input test_maps; do $group >"$WORK/$group.log" 2>&1 & done
wait
cat "$WORK"/test_*.log | grep -E '^(ok|FAIL| )'
passed=$(cat "$WORK"/test_*.log | grep -c '^ok') failed=$(cat "$WORK"/test_*.log | grep -c '^FAIL')
echo "$passed passed, $failed failed"
[ "$failed" = 0 ] && [ "$passed" = 50 ]
