#!/bin/sh
# The lean pass's checks (DVVK_FRAME_LEAN, shaders/lean.frag), headless on a
# box with the GPU, on SDR videos (sdr-video-clips.sh makes the first two):
#
#   lean-check.sh SDR8 SDR10 [SDR8_TOPLEFT [SDR8_FULL [SDR8_BT601_720]]]
#
# For each case dvvk-bench draws pictures by the lean pass into output images
# (a modifier the primary plane takes, without compression: they are read
# back through gbm_bo_map) and dvvk-map-test
# --lean computes the same pictures on the CPU from their decoded planes, in
# double precision: no sample may differ by more than one code. The canvas
# enlarges, keeps and reduces the picture, and puts it in a box; dithered,
# rounded, limited range. A linear output image must give the same bytes.
# Each case's picture is also drawn by today's SDR video pass, and how far
# the two are apart is printed (not checked: they sample chroma differently).
#
# BENCH, MAPTEST, COMPARE: dvvk-bench, dvvk-map-test, dvvk-sdr-compare
# (default: next to this script, else PATH). WORK: scratch directory
# (default /tmp/dvvk-lean; about 130 MB a 4K picture while it is checked).
# MODIFIER: the output images' modifier in hex (dvvk-bench --lean-modifier;
# 0 where the driver's GBM cannot map a tiled buffer back).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
V8=${1:?usage: lean-check.sh SDR8 SDR10 [SDR8_TOPLEFT [SDR8_FULL [SDR8_BT601_720]]]}
V10=${2:?usage: lean-check.sh SDR8 SDR10 [SDR8_TOPLEFT [SDR8_FULL [SDR8_BT601_720]]]}
TL=${3:-}
FULL=${4:-}
SD=${5:-}
tool() { if [ -x "$HERE/$1" ]; then echo "$HERE/$1"; else echo "$1"; fi; }
BENCH=${BENCH:-$(tool dvvk-bench)}
MAPTEST=${MAPTEST:-$(tool dvvk-map-test)}
COMPARE=${COMPARE:-$(tool dvvk-sdr-compare)}
WORK=${WORK:-/tmp/dvvk-lean}
LM=
[ -z "${MODIFIER:-}" ] || LM="--lean-modifier $MODIFIER"
AT=0,11
mkdir -p "$WORK"
bad=0
worst=0
fail() { echo "FAIL $*" >&2; bad=1; }

# name clip canvas dest "sdr options": the lean pictures against the CPU's
case_() {
  name=$1 clip=$2 canvas=$3 dest=$4 opts=$5
  cw=${canvas%,*} ch=${canvas#*,}
  # shellcheck disable=SC2086
  "$BENCH" --frames 12 --rate 0 --canvas "$canvas" --dest "$dest" --output sdr --source sdr $opts --lean $LM \
    --dump "$WORK/$name.gpu" --dump-at $AT --planes "$WORK/$name.planes" --metadata "$WORK/$name.md" \
    --metadata-frames 12 "$clip" > "$WORK/$name.log" 2>&1 \
    || { fail "$name: the lean run exited $?"; cat "$WORK/$name.log" >&2; return 0; }
  ! grep -q 'refused [1-9]' "$WORK/$name.log" || { fail "$name: frames refused"; cat "$WORK/$name.log" >&2; return 0; }
  for f in $(echo "$AT" | tr , ' '); do
    # the metadata's line: n width height has_el nv12 top_left bytes
    set -- $(awk -v f="$f" '$1 == f' "$WORK/$name.md.txt")
    [ $# = 7 ] || { fail "$name.$f: no metadata line"; continue; }
    bits=10
    [ "$5" = 1 ] && bits=8
    tl=
    [ "$6" = 1 ] && tl=--top-left
    # shellcheck disable=SC2086
    "$MAPTEST" --output sdr --sdr-video $opts --size "$canvas" --samples 1 --lean "$WORK/$name.planes.$f" \
      --picture "$2,$3,$bits" --dest "$dest" $tl --out "$WORK/$name.cpu.$f" "$WORK/$name.md.$f.bin" \
      > "$WORK/$name.cpu.$f.log" 2>&1 || { fail "$name.$f: dvvk-map-test exited $?"; continue; }
    r=$("$COMPARE" --size "$canvas" --rows "0,$ch" --ref "$WORK/$name.cpu.$f" "$WORK/$name.gpu.$f") \
      || { fail "$name.$f: dvvk-sdr-compare exited $?"; continue; }
    m=$(echo "$r" | sed -n 's/.*max \([0-9]*\) at.*/\1/p' | sort -n | tail -1)
    eq=$(echo "$r" | sed -n 's/.*equal \([0-9.]*\)%.*/\1/p' | sort -n | head -1)
    echo "$name.$f: ${2}x$3 $bits-bit in ${cw}x$ch at $dest: max $m code(s) from the CPU, at least $eq% of a channel's samples equal"
    [ "$m" -le 1 ] || { fail "$name.$f: more than one code from the CPU"; echo "$r" >&2; }
    [ "$m" -le "$worst" ] || worst=$m
  done
  # today's pass on the same pictures, for comparison
  # shellcheck disable=SC2086
  "$BENCH" --frames 12 --rate 0 --canvas "$canvas" --dest "$dest" --output sdr --source sdr $opts \
    --dump "$WORK/$name.old" --dump-at $AT "$clip" > "$WORK/$name.old.log" 2>&1 \
    || { fail "$name: today's pass exited $?"; return 0; }
  for f in $(echo "$AT" | tr , ' '); do
    r=$("$COMPARE" --size "$canvas" --rows "0,$ch" --ref "$WORK/$name.old.$f" "$WORK/$name.gpu.$f") || continue
    m=$(echo "$r" | sed -n 's/.*max \([0-9]*\) at.*/\1/p' | sort -n | tail -1)
    eq=$(echo "$r" | sed -n 's/.*equal \([0-9.]*\)%.*/\1/p' | sort -n | head -1)
    echo "  $name.$f against today's pass: max $m code(s), at least $eq% equal"
  done
  rm -f "$WORK/$name".*.[0-9]*
}

case_ sdr8-4k "$V8" 3840,2160 0,0,3840,2160 "--no-dither"
case_ sdr8-4k-dither "$V8" 3840,2160 0,0,3840,2160 ""
case_ sdr8-1080 "$V8" 1920,1080 0,0,1920,1080 "--no-dither --limited"
case_ sdr8-box "$V8" 3840,2160 960,540,1920,1080 ""
case_ sdr8-720 "$V8" 1280,720 0,0,1280,720 ""
case_ sdr10-4k "$V10" 3840,2160 0,0,3840,2160 ""
case_ sdr10-1080 "$V10" 1920,1080 0,0,1920,1080 "--limited"
case_ sdr10-letterbox "$V10" 3840,2160 0,280,3840,1600 ""
[ -z "$TL" ] || case_ sdr8-topleft "$TL" 3840,2160 0,0,3840,2160 ""
[ -z "$FULL" ] || case_ sdr8-full "$FULL" 3840,2160 0,0,3840,2160 ""
[ -z "$SD" ] || case_ sdr8-601 "$SD" 3840,2160 480,0,2880,2160 ""

# the same bytes in a linear output image
for m in tiled linear; do
  [ $m = tiled ] && lm=$LM || lm="--lean-modifier 0"
  # shellcheck disable=SC2086
  "$BENCH" --frames 12 --rate 0 --output sdr --source sdr $lm --lean --dump "$WORK/$m" --dump-at 11 "$V10" \
    > "$WORK/$m.log" 2>&1 || fail "$m: dvvk-bench exited $?"
done
[ "$(md5sum < "$WORK/tiled")" = "$(md5sum < "$WORK/linear")" ] || fail "a linear output image: other bytes"
rm -f "$WORK/tiled" "$WORK/linear"

[ "$bad" = 0 ] || { echo "lean-check.sh: FAILED" >&2; exit 1; }
echo "lean-check.sh: every sample within $worst code(s) of the CPU, a linear image the same bytes"
