#!/bin/sh
# A view or an upscaler set while pictures come never holds one: dvvk-bench
# at 24 pictures a second with an empty pipeline cache (the variant the
# change needs is compiled while pictures come), on one 4K Profile 8.1 clip:
#
#   change-check.sh YL_CLIP        (28yl-p81.mkv)
#
# For each change, set at picture 2 (before the engine could have made its
# variant ahead) and at picture 30 (after):
#   1. no submit from the change on takes longer than BOUND ms (default 8:
#      half a refresh at 60 Hz);
#   2. the last picture, after SETTLE ms without pictures (default 5000: the
#      time a busy machine takes to make the variants), equals a run with
#      the change set from the start (the change took effect);
#   3. the picture at the change is the one without it or the one with it
#      (a picture shown while its variant is made is the last one's).
# zoom is Kodi's: a crop with its destination and the view-mode toast at the
# same picture, CB1's contract until then, HDR10 output.
#
# BENCH: dvvk-bench (default: next to this script, else PATH). WORK: scratch
# directory (default /tmp/dvvk-change; about 33 MB a picture).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
YL=${1:?usage: change-check.sh YL_CLIP}
BOUND=${BOUND:-8}
SETTLE=${SETTLE:-5000}
FRAMES=48
if [ -x "$HERE/dvvk-bench" ]; then BENCH=${BENCH:-$HERE/dvvk-bench}; else BENCH=${BENCH:-dvvk-bench}; fi
WORK=${WORK:-/tmp/dvvk-change}
mkdir -p "$WORK"
bad=0
# run NAME dvvk-bench options...: the pictures --dump-at names as $WORK/NAME.N,
# a pipeline cache of its own
run() {
  r=$1
  shift
  rm -rf "${WORK:?}/cache-$r"
  mkdir -p "$WORK/cache-$r"
  XDG_CACHE_HOME=$WORK/cache-$r "$BENCH" --frames $FRAMES --rate 24 --settle $SETTLE --mode none --dump "$WORK/$r" "$@" "$YL" \
    > "$WORK/$r.log" 2>&1 || { echo "FAIL $r: dvvk-bench failed (log $WORK/$r.log)"; bad=1; }
}
head -c $((3840 * 2160 * 4)) /dev/zero > "$WORK/toast.bgra"
CROP="--view 960,540,1920,1080"
for change in "view||$CROP" "bright||--brightness 0.1 --contrast 1.2" "easu||$CROP --scaler easu" \
  "zoom|--cb1 --output hdr10 --overlay $WORK/toast.bgra --mode static|$CROP --view-dest 0,0,3840,2160"; do
  name=${change%%|*}
  rest=${change#*|}
  base=${rest%%|*}
  opts=${rest#*|}
  # shellcheck disable=SC2086
  run "$name-start" --dump-at 2,30,$((FRAMES - 1)) $base $opts
  # shellcheck disable=SC2086
  run "$name-none" --dump-at 2,30 $base
  for from in 2 30; do
    case $name in
      easu) set -- --scaler-from "$from" --view-from "$from" ;;
      zoom) set -- --overlay-from "$from" --view-from "$from" ;;
      *) set -- --view-from "$from" ;;
    esac
    # shellcheck disable=SC2086
    run "$name-$from" --dump-at "$from,$((FRAMES - 1))" $base $opts "$@"
    max=$(sed -n "s/^dvvk-bench: submit from picture $from: max \([0-9.]*\) ms$/\1/p" "$WORK/$name-$from.log")
    made=$(grep -c '^dvvk pipelines: .* made in' "$WORK/$name-$from.log" || true)
    if [ -z "$max" ]; then
      echo "FAIL $name from $from: no submit time"; bad=1
    elif awk -v m="$max" -v b="$BOUND" 'BEGIN { exit !(m > b) }'; then
      echo "FAIL $name from $from: a submit took $max ms (bound $BOUND)"; bad=1
    elif ! cmp -s "$WORK/$name-start.$((FRAMES - 1))" "$WORK/$name-$from.$((FRAMES - 1))"; then
      echo "FAIL $name from $from: the last picture is not the one with it from the start"; bad=1
    elif [ $name != zoom ] && ! cmp -s "$WORK/$name-none.$from" "$WORK/$name-$from.$from" &&
      ! cmp -s "$WORK/$name-start.$from" "$WORK/$name-$from.$from"; then
      echo "FAIL $name from $from: picture $from is neither the one without it nor the one with it"; bad=1
    else
      echo "ok   $name from $from: submits at most $max ms, $made pipelines made apart"
    fi
  done
  rm -f "${WORK:?}/$name"-*.[0-9]*
done
if [ $bad = 0 ]; then echo "change-check: OK"; else echo "change-check: FAILED"; exit 1; fi
