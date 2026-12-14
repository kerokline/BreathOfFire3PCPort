#!/usr/bin/env bash
# The save door's tests on a running emulator (docs/android-save-door.md,
# section 5 and "Our door, as built"). Made-up files only: random bytes under
# the save names, never a real save and never game data.
#
#   ADB=<adb> SERIAL=<serial> bash android/doorcaller/run_tests.sh PART...
#
# Parts:
#   refuse-shell   5.1 from adb's shell (uid 2000): every entry point refused
#   accept         5.2 with the test caller the debug build accepts
#   refuse-caller  every entry point refused to the installed test caller
#                  (installed with another key, under another id, or against
#                  a build that does not accept it: PKG says which door)
#   started        writes refused while the game's activity is started
#
# Wants installed: the game's app PKG (default io.github.kerokline.bof3x.debug,
# debuggable, for run-as) and, but for refuse-shell, the test caller
# org.bof3x.tmp.doorcaller (or CALLER). The game's folder of PKG must hold no
# saves of worth: setup replaces <home>/game with the made-up one.
# Prints "ok:" or "FAIL:" per check, and exits 1 on any FAIL.
set -uo pipefail
export MSYS_NO_PATHCONV=1
ADB="${ADB:?set ADB to adb}"
SERIAL="${SERIAL:?set SERIAL to the serial of the emulator}"
PKG="${PKG:-io.github.kerokline.bof3x.debug}"
CALLER="${CALLER:-org.bof3x.tmp.doorcaller}"
AUTH="$PKG.recompsaves"
HOME_D="/storage/emulated/0/Android/data/$PKG/files"
G="$HOME_D/game"
fail=0

a() { "$ADB" -s "$SERIAL" "$@" | tr -d '\r'; }
sh_() { a shell "$@"; }
# adb's shell: it reads and writes the app's external folder (group
# ext_data_rw); run-as cannot reach it on Android 11 and later (FUSE).
as() { a shell "$*"; }
ok() { echo "ok: $*"; }
no() { echo "FAIL: $*"; fail=1; }
# check NAME TEXT PATTERN: the text matches the extended regex.
check() { if printf '%s' "$2" | grep -Eq -- "$3"; then ok "$1"; else no "$1: wanted /$3/, got: $(printf '%s' "$2" | tr '\n' ' ' | cut -c1-400)"; fi; }
dc() {
    local args=()
    while [ $# -gt 0 ]; do args+=(-e "$1" "$2"); shift 2; done
    a shell am instrument -w -e auth "$AUTH" "${args[@]}" "$CALLER/org.bof3x.doorcaller.DoorCaller"
}
# The game folder's every file with its SHA-256, sorted.
folder() { as "cd $G 2>/dev/null && find . -type f | sort | xargs sha256sum"; }
sum1() { as "sha256sum $G/$1 2>/dev/null" | cut -d' ' -f1; }

setup() {
    # A game folder this script did not make is never touched: stop.
    if [ -n "$(as "ls -d $G 2>/dev/null")" ] && [ -z "$(as "ls $G/.l2s-madeup 2>/dev/null")" ]; then
        echo "Fatal: $G exists and is not this script's made-up folder; move it away first" >&2
        exit 3
    fi
    # The home must exist (the app makes it at its first start).
    as "mkdir -p $HOME_D && rm -rf $G && mkdir -p $G/DAT $G/BGM $G/SND && touch $G/.l2s-madeup \
&& dd if=/dev/urandom of=$G/BISLPS00.DAT bs=9000 count=1 2>/dev/null && dd if=/dev/urandom of=$G/BISLPS03.DAT bs=7000 count=1 2>/dev/null \
&& dd if=/dev/urandom of=$G/BISLPS0A.DAT bs=5000 count=1 2>/dev/null && dd if=/dev/urandom of=$G/BISLPS10.DAT bs=6000 count=1 2>/dev/null \
&& dd if=/dev/urandom of=$G/BISLPS10.TMP bs=100 count=1 2>/dev/null && dd if=/dev/urandom of=$G/BOF3.CFG bs=64 count=1 2>/dev/null \
&& dd if=/dev/urandom of=$G/DAT/A.DAT bs=20000 count=1 2>/dev/null && dd if=/dev/urandom of=$G/BGM/B.BGM bs=3000 count=1 2>/dev/null \
&& dd if=/dev/urandom of=$G/SND/C.SND" bs=3000 count=1 2>/dev/null
    sh_ am force-stop "$PKG"
}

refuse_shell() {
    echo "== 5.1: adb shell content (uid 2000)"
    setup
    local before; before="$(folder)"
    local A="content://$AUTH"
    check "info refused" "$(sh_ content call --uri $A --method info 2>&1)" "SecurityException"
    check "list refused" "$(sh_ content call --uri $A --method list 2>&1)" "SecurityException"
    check "read refused" "$(sh_ content read --uri $A/0/BISLPS00.DAT 2>&1 | head -c 300)" "SecurityException"
    # Android 8's content tool has no write subcommand (it prints its usage).
    check "write refused" "$(echo hello | sh_ content write --uri $A/0/BISLPS00.DAT.rl-part 2>&1)" "SecurityException|usage: adb shell content"
    check "move refused" "$(sh_ content call --uri $A --method move --arg 0/BISLPS00.DAT.rl-part --extra to:s:0/BISLPS00.DAT 2>&1)" "SecurityException"
    check "delete refused" "$(sh_ content call --uri $A --method delete --arg 0/BISLPS00.DAT 2>&1)" "SecurityException"
    check "query refused" "$(sh_ content query --uri $A/0 2>&1)" "SecurityException"
    check "getType refused" "$(sh_ content gettype --uri $A/0/BISLPS00.DAT 2>&1)" "SecurityException"
    as "ls $G" | grep -q rl-part && no "a .rl-part was made" || ok "no .rl-part made"
    [ "$(folder)" = "$before" ] && ok "the folder is byte-identical" || no "the folder changed"
}

refuse_caller() {
    echo "== refusals to the installed caller ($CALLER) at $AUTH"
    setup
    local before; before="$(folder)"
    check "info refused" "$(dc op info)" "threw=java.lang.SecurityException"
    check "list refused" "$(dc op list)" "threw=java.lang.SecurityException"
    check "read refused" "$(dc op read path 0/BISLPS00.DAT)" "threw=java.lang.SecurityException"
    check "write refused" "$(dc op write path 0/BISLPS00.DAT.rl-part len 10 seed 1)" "threw=java.lang.SecurityException"
    check "move refused" "$(dc op move arg 0/BISLPS00.DAT.rl-part to 0/BISLPS00.DAT)" "threw=java.lang.SecurityException"
    check "delete refused" "$(dc op delete arg 0/BISLPS00.DAT)" "threw=java.lang.SecurityException"
    check "query refused" "$(dc op query path 0)" "threw=java.lang.SecurityException"
    [ "$(folder)" = "$before" ] && ok "the folder is byte-identical" || no "the folder changed"
}

accept() {
    echo "== 5.2: the accepted path ($CALLER at $AUTH)"
    setup
    local start; start="$(folder)"
    check "1 resolve: our package, exported" "$(dc op resolve)" "provider=$PKG exported=true"
    check "11 the process was not running" "$(sh_ pidof $PKG; echo "rc=$?")" "^rc=1"
    check "2 info: places 1" "$(dc op info)" "answer.places=1"
    check "11 info started the process" "$(sh_ pidof $PKG)" "^[0-9]+"
    local pid; pid="$(sh_ pidof $PKG)"
    local libs; libs="$(a shell run-as "$PKG" cat /proc/$pid/maps | grep -c -E 'libmain|libSDL3')"
    check "11 no game code loaded (no libmain.so, no libSDL3.so)" "$libs" "^0$"
    local l; l="$(dc op list)"
    check "3 list: the three saves, in slot order" "$l" "answer.files=\[0/BISLPS00.DAT, 0/BISLPS03.DAT, 0/BISLPS0A.DAT\]"
    check "3 list: their sizes" "$l" "answer.sizes=\[9000, 7000, 5000\]"
    printf '%s' "$l" | grep -q 'answer.error' && no "3 list said error" || ok "3 list has no error key"
    local times secs; times="$(printf '%s' "$l" | sed -nE 's/.*answer.times=\[(.*)\]/\1/p')"
    secs="$(as "stat -c %Y $G/BISLPS00.DAT $G/BISLPS03.DAT $G/BISLPS0A.DAT" | tr '\n' ' ')"
    local want=""; for t in ${times//,/ }; do want="$want$((t / 1000)) "; done
    [ "$want" = "$secs" ] && ok "3 list: times are lastModified in ms ($times; stat $secs)" || no "3 list: times $times vs stat $secs"
    for s in 00 03 0A; do
        local r; r="$(dc op read path 0/BISLPS$s.DAT)"
        check "4 read BISLPS$s.DAT: bytes equal the file" "$r" "sha256=$(sum1 BISLPS$s.DAT)"
    done
    # 5. Write under the temporary name, then move.
    local old03; old03="$(sum1 BISLPS03.DAT)"
    local w; w="$(dc op write path 0/BISLPS03.DAT.rl-part len 3000 seed 3)"
    local new03; new03="$(printf '%s' "$w" | sed -nE 's/.*sha256=([0-9a-f]{64}).*/\1/p')"
    [ -n "$new03" ] && ok "5 wrote 0/BISLPS03.DAT.rl-part" || no "5 write: $w"
    [ "$(sum1 BISLPS03.DAT)" = "$old03" ] && ok "5 BISLPS03.DAT unchanged before the move" || no "5 BISLPS03.DAT changed before the move"
    [ "$(sum1 BISLPS03.DAT.rl-part)" = "$new03" ] && ok "5 the .rl-part holds the bytes" || no "5 the .rl-part does not hold the bytes"
    check "5 move: ok" "$(dc op move arg 0/BISLPS03.DAT.rl-part to 0/BISLPS03.DAT)" "answer.ok=true"
    [ "$(sum1 BISLPS03.DAT)" = "$new03" ] && ok "5 BISLPS03.DAT holds the new bytes" || no "5 BISLPS03.DAT does not hold the new bytes"
    as "ls $G" | grep -q rl-part && no "5 a .rl-part is left" || ok "5 no .rl-part left"
    local new05; new05="$(dc op write path 0/BISLPS05.DAT.rl-part len 4000 seed 5 | sed -nE 's/.*sha256=([0-9a-f]{64}).*/\1/p')"
    check "5 move of a new slot: ok" "$(dc op move arg 0/BISLPS05.DAT.rl-part to 0/BISLPS05.DAT)" "answer.ok=true"
    [ -n "$new05" ] && [ "$(sum1 BISLPS05.DAT)" = "$new05" ] && ok "5 BISLPS05.DAT created" || no "5 BISLPS05.DAT not created"
    # 6. A shorter write over a longer temporary file: wt truncates.
    dc op write path 0/BISLPS00.DAT.rl-part len 5000 seed 6 > /dev/null
    local short; short="$(dc op write path 0/BISLPS00.DAT.rl-part len 100 seed 7 | sed -nE 's/.*sha256=([0-9a-f]{64}).*/\1/p')"
    check "6 move: ok" "$(dc op move arg 0/BISLPS00.DAT.rl-part to 0/BISLPS00.DAT)" "answer.ok=true"
    check "6 the save is 100 bytes" "$(as "stat -c %s $G/BISLPS00.DAT")" "^100$"
    [ "$(sum1 BISLPS00.DAT)" = "$short" ] && ok "6 its bytes are the short write's" || no "6 its bytes are not the short write's"
    # 7. Delete.
    check "7 delete: ok" "$(dc op delete arg 0/BISLPS0A.DAT)" "answer.ok=true"
    as "ls $G" | grep -q BISLPS0A && no "7 BISLPS0A.DAT still there" || ok "7 BISLPS0A.DAT is gone"
    # 8. A push as the launcher makes it: copy = 00 and 03; the game holds 00, 03, 05.
    local p00 p03
    p00="$(dc op write path 0/BISLPS00.DAT.rl-part len 8000 seed 80 | sed -nE 's/.*sha256=([0-9a-f]{64}).*/\1/p')"
    check "8 move 00" "$(dc op move arg 0/BISLPS00.DAT.rl-part to 0/BISLPS00.DAT)" "answer.ok=true"
    p03="$(dc op write path 0/BISLPS03.DAT.rl-part len 8000 seed 83 | sed -nE 's/.*sha256=([0-9a-f]{64}).*/\1/p')"
    check "8 move 03" "$(dc op move arg 0/BISLPS03.DAT.rl-part to 0/BISLPS03.DAT)" "answer.ok=true"
    check "8 list: 00, 03, 05" "$(dc op list)" "answer.files=\[0/BISLPS00.DAT, 0/BISLPS03.DAT, 0/BISLPS05.DAT\]"
    check "8 delete 05" "$(dc op delete arg 0/BISLPS05.DAT)" "answer.ok=true"
    check "8 list: 00 and 03 alone" "$(dc op list)" "answer.files=\[0/BISLPS00.DAT, 0/BISLPS03.DAT\]"
    [ "$(sum1 BISLPS00.DAT)" = "$p00" ] && [ "$(sum1 BISLPS03.DAT)" = "$p03" ] && ok "8 the game holds the copy's bytes" || no "8 the game's bytes differ from the copy's"
    # 9. The attacks: each refused, and nothing changes.
    local before; before="$(folder)"
    local R="content://$AUTH"
    local ABS="$G/BISLPS00.DAT"
    for p in 0/BOF3.CFG.rl-part 0/BISLPS10.DAT.rl-part 0/BISLPS10.TMP.rl-part 0/../BISLPS00.DAT.rl-part \
             ../game/BISLPS00.DAT.rl-part 1/BISLPS00.DAT.rl-part 0/DAT/A.DAT.rl-part DAT/A.DAT.rl-part \
             0/BISLPS0G.DAT.rl-part 0/bislps00.dat.rl-part 0/BISLPS00.DAT "$ABS.rl-part" 0/BISLPS00.DAT.rl-part/x \
             0/BISLPS00.DAT.RL-PART; do
        check "9 write refused: $p" "$(dc op write path "$p" len 10 seed 9)" "threw=java.io.FileNotFoundException"
    done
    for raw in "$R/0/../BISLPS00.DAT.rl-part" "$R/0/%42ISLPS00.DAT.rl-part" "$R/0%2FBISLPS00.DAT.rl-part" \
               "$R/0/BISLPS00.DAT.rl-part?x=1" "$R/0/BISLPS00.DAT.rl-part#x" \
               "content://$PKG.other/0/BISLPS00.DAT.rl-part" "$R$ABS.rl-part"; do
        check "9 write refused (raw): $raw" "$(dc op write raw "$raw" len 10 seed 9)" "threw=java.io.FileNotFoundException"
    done
    # A doubled '/': Android's provider transport drops empty path segments
    # before the door sees the URI, so it names the served temporary file
    # itself. It must land there and nowhere else.
    local dbl; dbl="$(dc op write raw "$R//0/BISLPS00.DAT.rl-part" len 10 seed 9)"
    if printf '%s' "$dbl" | grep -q 'threw=java.io.FileNotFoundException'; then
        ok "9 write with a doubled / refused"
    elif [ "$(sum1 BISLPS00.DAT.rl-part)" = "$(printf '%s' "$dbl" | sed -nE 's/.*sha256=([0-9a-f]{64}).*/\1/p')" ]; then
        ok "9 write with a doubled / reached the served temporary file alone"
    else
        no "9 write with a doubled /: $dbl"
    fi
    as "rm -f $G/BISLPS00.DAT.rl-part"
    check "9 write in mode rw refused" "$(dc op write path 0/BISLPS00.DAT.rl-part len 10 seed 9 mode rw)" "threw=java.io.FileNotFoundException"
    check "9 write in mode wa refused" "$(dc op write path 0/BISLPS00.DAT.rl-part len 10 seed 9 mode wa)" "threw=java.io.FileNotFoundException"
    for p in 0/BOF3.CFG 0/BISLPS10.DAT 0/BISLPS10.TMP 0/BISLPS00.DAT.rl-part 0/DAT/A.DAT DAT/A.DAT 0/../BISLPS00.DAT \
             1/BISLPS00.DAT 0/bislps00.dat 0/BISLPS0A.DAT 0/BISLPS0G.DAT "$ABS"; do
        check "9 read refused: $p" "$(dc op read path "$p")" "threw=java.io.FileNotFoundException"
    done
    check "9 read refused (raw ..)" "$(dc op read raw "$R/0/../game/BISLPS00.DAT")" "threw=java.io.FileNotFoundException"
    check "9 read refused (raw absolute)" "$(dc op read raw "$R$ABS")" "threw=java.io.FileNotFoundException"
    # A temporary file to move, for the moves that must still refuse it.
    dc op write path 0/BISLPS03.DAT.rl-part len 10 seed 9 > /dev/null
    local before2; before2="$(folder)"
    check "9 move to another save refused" "$(dc op move arg 0/BISLPS03.DAT.rl-part to 0/BISLPS00.DAT)" "answer.ok=false"
    check "9 move to a quicksave refused" "$(dc op move arg 0/BISLPS03.DAT.rl-part to 0/BISLPS10.DAT)" "answer.ok=false"
    check "9 move to ../ refused" "$(dc op move arg 0/BISLPS03.DAT.rl-part to ../BISLPS03.DAT)" "answer.ok=false"
    check "9 move to BOF3.CFG refused" "$(dc op move arg 0/BOF3.CFG.rl-part to 0/BOF3.CFG)" "answer.ok=false"
    check "9 move of a quicksave refused" "$(dc op move arg 0/BISLPS10.DAT.rl-part to 0/BISLPS10.DAT)" "answer.ok=false"
    check "9 move of a temporary that does not exist refused" "$(dc op move arg 0/BISLPS07.DAT.rl-part to 0/BISLPS07.DAT)" "answer.ok=false"
    check "9 move of a save onto itself refused" "$(dc op move arg 0/BISLPS00.DAT to 0/BISLPS00.DAT)" "answer.ok=false"
    check "9 move with no to refused" "$(dc op call method move arg 0/BISLPS03.DAT.rl-part)" "answer.ok=false"
    [ "$(folder)" = "$before2" ] && ok "9 the refused moves changed nothing" || no "9 a refused move changed the folder"
    as "rm $G/BISLPS03.DAT.rl-part"
    for p in 0/BISLPS10.DAT 0/DAT 0/BOF3.CFG 0/BISLPS10.TMP 0/../game/BISLPS00.DAT "$ABS" 1/BISLPS00.DAT 0/BISLPS0A.DAT \
             0/BISLPS00.DAT.rl-part DAT/A.DAT 0; do
        check "9 delete refused: $p" "$(dc op delete arg "$p")" "answer.ok=false"
    done
    check "9 query refused" "$(dc op query path 0)" "threw=java.lang.UnsupportedOperationException"
    # getType: refused in the door; Android 14 and later ask it through the
    # system, which answers the caller null when the provider throws.
    check "9 getType refused" "$(dc op type path 0/BISLPS00.DAT)" "threw=java.lang.(UnsupportedOperation|Security)Exception|type=null"
    check "9 an unknown method refused" "$(dc op call method rename arg 0/BISLPS00.DAT)" "threw=java.lang.IllegalArgumentException"
    [ "$(folder)" = "$before" ] && ok "9 the folder is byte-identical after every attack" || no "9 the folder changed"
    # 10. Empty and absent.
    as "mkdir -p $HOME_D/l2s-aside && mv $G/BISLPS00.DAT $G/BISLPS03.DAT $HOME_D/l2s-aside/"
    local e; e="$(dc op list)"
    printf '%s' "$e" | grep -q 'answer.files=\[\]' && printf '%s' "$e" | grep -q 'answer.sizes=\[\]' && printf '%s' "$e" | grep -q 'answer.times=\[\]' \
        && ok "10 no saves: files, sizes, times all empty" || no "10 no saves: $e"
    as "mv $G $HOME_D/game.l2s-off"
    e="$(dc op list)"
    printf '%s' "$e" | grep -q 'answer.files=\[\]' && printf '%s' "$e" | grep -q 'answer.sizes=\[\]' && printf '%s' "$e" | grep -q 'answer.times=\[\]' \
        && ok "10 no game folder: files, sizes, times all empty" || no "10 no game folder: $e"
    check "10 no game folder: a write is refused" "$(dc op write path 0/BISLPS00.DAT.rl-part len 10 seed 1)" "threw=java.io.FileNotFoundException"
    as "ls $HOME_D" | grep -qx game && no "10 a game folder was made" || ok "10 no game folder was made"
    as "mv $HOME_D/game.l2s-off $G && mv $HOME_D/l2s-aside/BISLPS00.DAT $HOME_D/l2s-aside/BISLPS03.DAT $G/ && rmdir $HOME_D/l2s-aside"
    # 12. After: every file the steps did not change has its old SHA-256.
    local keep_now keep_start
    keep_now="$(folder | grep -v -E 'BISLPS0[0-9A-F]\.DAT$')"
    keep_start="$(printf '%s\n' "$start" | grep -v -E 'BISLPS0[0-9A-F]\.DAT$')"
    [ "$keep_now" = "$keep_start" ] && ok "12 every file but the saves is byte-identical to the start ($(printf '%s\n' "$keep_now" | wc -l) files)" || no "12 a file other than a save changed"
}

started() {
    echo "== the game's activity started: changes refused, reads allowed"
    setup
    # No game/DAT, so the start stops at the import's screen and SDL_main
    # never runs on the made-up files.
    as "rm -rf $G/DAT"
    sh_ am start -W -n "$PKG/org.bof3x.app.Bof3xActivity" > /dev/null
    sleep 3
    check "the activity is started" "$(sh_ dumpsys activity activities | grep -E 'ResumedActivity|topResumedActivity' | head -3)" "$PKG"
    local before; before="$(folder)"
    check "list allowed" "$(dc op list)" "answer.files=\[0/BISLPS00.DAT, 0/BISLPS03.DAT, 0/BISLPS0A.DAT\]"
    check "read allowed" "$(dc op read path 0/BISLPS00.DAT)" "sha256=$(sum1 BISLPS00.DAT)"
    check "write refused" "$(dc op write path 0/BISLPS00.DAT.rl-part len 10 seed 1)" "threw=java.io.FileNotFoundException: The game is open"
    check "move refused" "$(dc op move arg 0/BISLPS00.DAT.rl-part to 0/BISLPS00.DAT)" "answer.ok=false"
    check "delete refused" "$(dc op delete arg 0/BISLPS00.DAT)" "answer.ok=false"
    [ "$(folder)" = "$before" ] && ok "the folder is byte-identical" || no "the folder changed"
    sh_ input keyevent KEYCODE_HOME
    sleep 3
    check "after Home: a write is taken" "$(dc op write path 0/BISLPS00.DAT.rl-part len 10 seed 1)" "sha256="
    check "after Home: the move is taken" "$(dc op move arg 0/BISLPS00.DAT.rl-part to 0/BISLPS00.DAT)" "answer.ok=true"
    check "the log says started and stopped" "$(a logcat -d -s bof3x-door:I | tail -5)" "stopped: the door takes changes"
    sh_ am force-stop "$PKG"
}

[ $# -gt 0 ] || { echo "usage: run_tests.sh refuse-shell|accept|refuse-caller|started ..." >&2; exit 2; }
for part in "$@"; do
    case "$part" in
        refuse-shell) refuse_shell ;;
        accept) accept ;;
        refuse-caller) refuse_caller ;;
        started) started ;;
        *) echo "no part $part" >&2; exit 2 ;;
    esac
done
[ $fail -eq 0 ] && echo "ALL OK" || echo "SOME FAILED"
exit $fail
