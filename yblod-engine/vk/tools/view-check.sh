#!/bin/sh
# dvvk_set_view's checks (crop, brightness, contrast), headless on a box with
# the GPU, on tunnel pictures of one letterboxed 4K Profile 8.1 clip:
#
#   view-check.sh YL_CLIP        (28yl-p81.mkv)
#
#   1. a view that changes nothing (a zero crop, brightness 0, contrast 1)
#      gives the bytes of a run that never calls dvvk_set_view;
#   2. crops (enlarged, reduced, at fractions of a pixel, the whole picture
#      in a box) against dvvk-view-compare's CPU sample of the unscaled
#      picture: no luma code more than one off;
#   3. contrast exactly as the formula from the unscaled picture, brightness
#      a lift that is the same for every sample and in proportion to the
#      value, both together as the formula with that lift; nothing changes
#      outside the film;
#   4. a crop with FSR 1 (dvvk_set_scaler) renders.
#
# BENCH, COMPARE: dvvk-bench, dvvk-view-compare (default: next to this
# script, else PATH, else COMPARE is built into WORK). WORK: scratch
# directory (default /tmp/dvvk-view; about 33 MB a picture, 16 kept).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
YL=${1:?usage: view-check.sh YL_CLIP}
tool() { if [ -x "$HERE/$1" ]; then echo "$HERE/$1"; elif command -v "$1" >/dev/null; then command -v "$1"; fi; }
BENCH=${BENCH:-$(tool dvvk-bench)}
WORK=${WORK:-/tmp/dvvk-view}
mkdir -p "$WORK"
COMPARE=${COMPARE:-$(tool dvvk-view-compare)}
if [ -z "$COMPARE" ]; then
  COMPARE=$WORK/dvvk-view-compare
  cc -O2 -std=gnu11 -ffp-contract=off -o "$COMPARE" "$HERE/dvvk-view-compare.c" -lm
fi
bad=0
fail() { echo "FAIL $*" >&2; bad=1; }
# name dvvk-bench options...: picture 2 as $WORK/name
render() {
  name=$1
  shift
  rm -f "$WORK/$name"
  "$BENCH" --frames 3 --rate 0 --mode none --dump "$WORK/$name" --dump-at 2 "$@" "$YL" > "$WORK/$name.log" 2>&1 \
    || { fail "$name: dvvk-bench exited $?"; cat "$WORK/$name.log" >&2; return 0; }
  [ -f "$WORK/$name" ] || fail "$name: no picture"
}
same() { cmp -s "$WORK/$1" "$WORK/$2" || fail "$2: not the bytes of $1"; }
compare() {
  what=$1 name=$2
  shift 2
  out=$("$COMPARE" "$what" "$WORK/plain" "$WORK/$name" "$@") || fail "$name: $out"
  echo "$name: $out"
}

FULL=0,0,3840,2160
render plain --dest $FULL
# 1
render neutral --dest $FULL --view 0,0,0,0 --brightness 0 --contrast 1
same plain neutral
render box --dest 960,540,1920,1080
render box-neutral --dest 960,540,1920,1080 --brightness 0
same box box-neutral
# 2
for c in "quarter 960,540,1920,1080 $FULL" \
         "fractions 1000.25,700.5,1234.75,640.3 200,100,2400,1240" \
         "reduced 512,288,2816,1584 960,540,1920,1080" \
         "whole 0,0,3840,2160 480,270,2880,1620" \
         "shifted 0,400,3840,1760 0,0,3840,1760"; do
  set -- $c
  render "crop-$1" --dest "$3" --view "$2"
  compare crop "crop-$1" --source $FULL --crop "$2" --dest "$3"
done
# 3
render contrast --dest $FULL --contrast 1.3
compare adjust contrast --area $FULL --contrast 1.3 --lift 0
render bright1 --dest $FULL --brightness 0.1
render bright2 --dest $FULL --brightness 0.2
l1=$("$COMPARE" adjust "$WORK/plain" "$WORK/bright1" --area $FULL --contrast 1 | sed -n 's/.*lift \([-0-9.]*\) codes.*/\1/p')
l2=$("$COMPARE" adjust "$WORK/plain" "$WORK/bright2" --area $FULL --contrast 1 | sed -n 's/.*lift \([-0-9.]*\) codes.*/\1/p')
echo "brightness 0.1: lift $l1 codes, 0.2: $l2"
compare adjust bright1 --area $FULL --contrast 1 --lift "$(awk -v l="$l1" 'BEGIN { printf "%.0f", l }')"
compare adjust bright2 --area $FULL --contrast 1 --lift "$(awk -v l="$l2" 'BEGIN { printf "%.0f", l }')"
awk -v a="$l1" -v b="$l2" 'BEGIN { exit !(a > 0 && (b - 2 * a) < 1.5 && (2 * a - b) < 1.5) }' \
  || fail "brightness: lifts $l1 and $l2 are not in proportion"
render both --dest $FULL --brightness -0.05 --contrast 0.8
compare adjust both --area $FULL --contrast 0.8 --lift "$(awk -v l="$l2" 'BEGIN { printf "%.4f", -l / 4 }')"
# 4
render crop-easu --dest $FULL --view 960,540,1920,1080 --scaler easu
render crop-rcas --dest $FULL --view 960,540,1920,1080 --scaler rcas
[ "$bad" = 0 ] && echo "view-check.sh: passed" || { echo "view-check.sh: FAILED" >&2; exit 1; }
