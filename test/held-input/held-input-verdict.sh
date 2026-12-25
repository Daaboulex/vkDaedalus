#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -lt 4 ]; then
    echo "usage: held-input-verdict <the game's log> <the probe's name> <a line of the probe's own to leave out, or an empty word> <a kind of input>..." >&2
    echo "reads <log>.mouse-before and <log>.mouse-after, the first line of the overlay's map before and after a pointer move of 30 30" >&2
    exit 2
fi
log=$1 probe=$2 own_warp=$3
during="" silent=""
shift 3
opened=$(awk '/overlay opened/ { print NR; exit }' "$log")
closed=$(awk '/overlay closed/ { print NR; exit }' "$log")
if [ -z "$opened" ] || [ -z "$closed" ]; then
    echo "the overlay key never opened and closed the overlay over the probe"
    exit 1
fi
drained=$(awk -v a="$opened" 'NR > a && /present cycle/ && ++n == 2 { print NR; exit }' "$log")
if [ -z "$drained" ] || [ "$drained" -ge "$closed" ]; then
    echo "the overlay closed before the game presented twice with it open, so the case cannot tell input read before it opened from input read while it was open"
    exit 1
fi
for kind in "$@"; do
    seen=$(awk -v a="$drained" -v b="$closed" -v k="$probe: $kind" -v w="$own_warp" \
        'NR > a && NR < b && $0 != w && (index($0, k " ") == 1 || $0 == k) { print; exit }' "$log")
    [ -z "$seen" ] || during+="${during:+; }$seen"
    awk -v b="$closed" -v k="$probe: $kind" -v w="$own_warp" 'NR > b && $0 != w && (index($0, k " ") == 1 || $0 == k) { found = 1 } END { exit found ? 0 : 1 }' "$log" \
        || silent+="${silent:+, }$kind"
done
moved=$(awk 'FNR == 1 && $3 == "mouse" { x[NR == FNR] = $4; y[NR == FNR] = $5; n++ } END { if (n == 2) print x[0] - x[1], y[0] - y[1] }' \
    "$log.mouse-before" "$log.mouse-after" 2>/dev/null)
if [ -n "$during" ]; then
    echo "the game read input while the overlay was open: $during"
    exit 1
elif [ -n "$silent" ]; then
    echo "after the overlay closed the probe saw no $silent, so the case cannot show those are held while it is open"
    exit 1
elif [ "$moved" = "0 0" ]; then
    echo "the overlay's pointer stayed where it was for a move of 30 30, so the game's pointer grab still confined it"
    exit 1
elif ! awk -v m="$moved" 'BEGIN { split(m, d, " "); exit (m != "" && d[1] >= 29 && d[1] <= 31 && d[2] >= 29 && d[2] <= 31) ? 0 : 1 }'; then
    echo "the overlay's pointer moved ${moved:-by an unreadable amount} for a move of 30 30 while the game re-centred its own, so the game's warp moved the overlay's pointer"
    exit 1
fi
