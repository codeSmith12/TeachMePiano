# Reads one LilyPond score: read_scores.sh <LilyPond bin folder> <folder of one score>, writes best.txt there.
# Scores can contain program code: look through downloaded ones first. This rewrites the .ly files, so use copies.
here=$(cd "$(dirname "$0")" && pwd); B=$(cd "$1" && pwd); cd "$2" || exit 1
find . -type f \( -name '*.ly' -o -name '*.ily' -o -name '*.lyi' \) -print0 | xargs -0 perl -0pi -e 's/\r//g; s/\\(?:context|new) Voice = "\w+"\s*\n(?=\s*(\\|%))/\n/g; s/[-^_]\s*\\(?:end)?deprecated\w+//g; s/\\(?:end)?deprecated(?:cresc|dim|decr)\w*//g; s/#\s*\((?:override|revert)-auto-beam-setting [^\n]*?\x27Staff\)//g'
find . -type f \( -name '*.ly' -o -name '*.ily' -o -name '*.lyi' \) -print0 | xargs -0 "$B/python.exe" -I "$(cygpath -w $B/convert-ly.py)" -e >/dev/null 2>conv.txt
find . -type f -name '*.ly' -print0 | xargs -0 perl -0pi -e 's/[-^_]\s*\\(?:end)?deprecated\w+//g; s/\\(?:end)?deprecated(?:cresc|dim|decr)\w*//g'
find . -name '*.ly' | grep -viE 'midi|letter|-let\.' > mains.txt; k=0
while read f; do k=$((k+1)); (cd "$(dirname "$f")"; timeout 250 "$B/lilypond.exe" -dno-point-and-click -dbackend=null -dinclude-settings="$(cygpath -m $here/read_score.ly)" -o out "$(basename "$f")" ) > out$k.txt 2> err$k.txt < /dev/null; done < mains.txt
best=$(for o in out[0-9]*.txt; do echo "$(grep -c ^NOTE $o) $o"; done | sort -rn | head -1); o=${best#* }; cp $o best.txt; cp err${o#out} besterr.txt
echo "$(basename "$PWD") notes $(grep -c ^NOTE best.txt) fingers $(grep -cE '^LOOSE|^NOTE.*\([0-9]' best.txt) errors $(grep -c 'error:' besterr.txt)"
