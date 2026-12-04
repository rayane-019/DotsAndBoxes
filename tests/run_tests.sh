#!/bin/sh
# Sprint 2 tests for the minimax bot. Run from the project folder:
#   make test              (or: sh tests/run_tests.sh [games])
# Works with the BusyBox sh and awk on Alpine, and on Ubuntu.

GAMES=${1:-200}          # full games through the real program, and per bot match
PASS=0
FAIL=0

ok()   { PASS=$((PASS + 1)); echo "PASS  $1"; }
bad()  { FAIL=$((FAIL + 1)); echo "FAIL  $1"; }

# 1. The build gives no warnings.
make clean > /dev/null
W=$(make 2>&1 | grep -c "warning")
[ "$W" -eq 0 ] && ok "build with -Wall -Wextra: 0 warnings" || bad "build: $W warnings"
make tests/bot_match > /dev/null 2>&1 || { bad "could not build tests/bot_match"; exit 1; }

# 2. The menu refuses bad choices and asks again.
N=$(printf '4\nabc\n\n12\n' | ./dotsboxes | grep -c "Please type a number")
[ "$N" -eq 4 ] && ok "menu refuses 4, abc, empty line and 12" || bad "menu: $N of 4 refused"

# 3. Two-player mode rejects bad moves with the right message.
OUT=$(printf '1\n9 9 9 9\n0 0 1 1\n0 0 0 1\n0 0 0 1\nhello\n' | ./dotsboxes)
echo "$OUT" | grep -q "rows must be 0-4"            && \
echo "$OUT" | grep -q "must be next to each other"  && \
echo "$OUT" | grep -q "already drawn"               && \
echo "$OUT" | grep -q "Please enter 4 numbers"      && \
    ok "two players: out of range, not neighbours, already drawn, not 4 numbers" || \
    bad "two players: an error message is missing"

# 4. Full games against the bot through the real program. The human (A)
# tries the 49 lines in a different random order each game; a taken line is
# refused and the next one is tried, so every game reaches the end.
# The awk checker reads every move and checks the extra-turn rule, that the
# scores add up to 20, and that the winner matches the scores.
ALL_LINES=$(
    r=0; while [ $r -le 4 ]; do c=0; while [ $c -le 4 ]; do
        echo "$r $c $r $((c + 1))"; c=$((c + 1)); done; r=$((r + 1)); done
    r=0; while [ $r -le 3 ]; do c=0; while [ $c -le 5 ]; do
        echo "$r $c $((r + 1)) $c"; c=$((c + 1)); done; r=$((r + 1)); done
)
RESULTS=$(
    g=1
    while [ $g -le "$GAMES" ]; do
        { echo 2
          echo "$ALL_LINES" | awk -v s="$g$$" 'BEGIN { srand(s) }
              { print rand() "\t" $0 }' | sort -n | cut -f2
          echo n
        } | ./dotsboxes
        g=$((g + 1))
    done | awk '
        /Bot \(B\) plays/       { mover = "B" }
        /Player A.s turn/        { mover = "A" }
        /Player A score:/        { sub(/.*Player A score: /, ""); sa = $0 + 0; next }
        /^Player B score:/       {
            sb = $4 + 0; got = sa + sb - total; total = sa + sb; moves++
            if (mover == "B") botmoves++
            if (last != "" && ((lastgot > 0 && mover != last) ||
                               (lastgot == 0 && mover == last))) turnerr++
            if (got > 0 && mover == "B") extra++
            last = mover; lastgot = got
        }
        /invalid move\./          { botinvalid++ }
        /Game over! Final score/ {
            games++; a = $7 + 0; b = $10 + 0
            if (a + b != 20) scoreerr++
            if (a > b) want = "A"; else if (b > a) want = "B"; else want = "draw"
        }
        /wins!|a draw!/ {
            got_w = ($0 ~ /draw/) ? "draw" : substr($0, 8, 1)
            if (got_w != want) winerr++
            if (want == "B") bw++; else if (want == "A") hw++; else dr++
            total = 0; last = ""; lastgot = 0
        }
        END { printf "%d %d %d %d %d %d %d %d %d %d %d\n", games, moves, botmoves,
              extra, botinvalid, turnerr, scoreerr, winerr, bw, hw, dr }'
)
set -- $RESULTS
echo "      $1 games, $2 moves ($3 by the bot), $4 extra turns taken by the bot"
echo "      bot won $9, human won ${10}, draws ${11}"
[ "$1" -eq "$GAMES" ] && ok "$GAMES full games against the bot finished" || bad "only $1 of $GAMES games finished"
[ "$5" -eq 0 ] && ok "0 invalid bot moves"     || bad "$5 invalid bot moves"
[ "$6" -eq 0 ] && ok "0 extra-turn rule errors" || bad "$6 extra-turn rule errors"
[ "$7" -eq 0 ] && ok "scores always add up to 20" || bad "$7 games where scores do not add up to 20"
[ "$8" -eq 0 ] && ok "winner always matches the scores" || bad "$8 wrong winners"

# 5. Bot against other players, without the display (tests/bot_match.c).
for opp in random greedy earlier; do
    LINE=$(./tests/bot_match "$GAMES" $opp)
    echo "      $LINE"
    case "$LINE" in
        *" 0 invalid") ok "minimax vs $opp: no invalid moves" ;;
        *)             bad "minimax vs $opp: invalid moves" ;;
    esac
done

# 6. Valgrind on one full game against the bot (skipped if not installed).
if command -v valgrind > /dev/null; then
    { echo 2; echo "$ALL_LINES"; echo n; } | \
        valgrind --leak-check=full ./dotsboxes > /dev/null 2> valgrind.log
    grep -q "ERROR SUMMARY: 0 errors" valgrind.log && \
        ok "valgrind, one full bot game: 0 errors" || bad "valgrind found errors (see valgrind.log)"
    rm -f valgrind.log
else
    echo "SKIP  valgrind is not installed"
fi

echo "$PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
