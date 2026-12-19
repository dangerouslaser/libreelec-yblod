#!/bin/sh
# SDR output's checks (docs/intel-dv/OUTPUT-MODES.md), headless on a box with
# the GPU, beside golden.sh (which stays the oracle of the other outputs):
#
#   sdr-check.sh [check|update] FEL_CLIP [MEL_CLIP [P81_CLIP [P5_CLIP]]]
#
# For each configuration dvvk-bench renders the same pictures twice, as the
# Dolby Vision tunnel's bytes (the Master Reference reconstruction, which
# golden.sh pins) and as SDR, and each SDR picture is compared with
#   1. the CPU's double-precision map of the tunnel picture (dvvk-map-test
#      --out, the overlay blended as the pack blends it): no sample may
#      differ by more than one 8-bit code. This holds on any GPU.
#   2. its sha256 in sdr.sha256, recorded on the GPU named in that file's
#      header. Float arithmetic differs between GPU makes by a code here and
#      there, so on another GPU a different hash with check 1 passing is
#      expected (reported, not an error; SDR_STRICT=1 makes it one).
# and the overlay stored bottom first (DVVK_OVERLAY_FLIP_Y) must give its
# twin's bytes. `update` rewrites sdr.sha256 from this run. The canvas is
# 3840x2160, then 1920x1080, 1280x720 and 4096x2160 (dvvk_create_canvas: the
# film fitted into it, i.e. resized in the smaller two). The P8.1 clip also
# plays as a video without Dolby Vision (HDR10, and its codes read as HLG).
#
# BENCH, MAPTEST, COMPARE: dvvk-bench, dvvk-map-test, dvvk-sdr-compare
# (default: next to this script, else PATH). WORK: scratch directory (default
# /tmp/dvvk-sdr; about 100 MB a picture while it is checked). GOLDEN: the hash
# file. P5_START: seconds into the P5 clip (default 34.6: the Dolby Vision
# landscape demo's 4000 cd/m2 scene). SDR_VIDEO8, SDR_VIDEO10: an 8-bit and
# a 10-bit SDR video (sdr-video-clips.sh makes them), played as such.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
MODE=check
case ${1:-} in check|update) MODE=$1; shift ;; esac
FEL=${1:?usage: sdr-check.sh [check|update] FEL_CLIP [MEL_CLIP [P81_CLIP [P5_CLIP]]]}
MEL=${2:-}
P81=${3:-}
P5=${4:-}
tool() { if [ -x "$HERE/$1" ]; then echo "$HERE/$1"; else echo "$1"; fi; }
BENCH=${BENCH:-$(tool dvvk-bench)}
MAPTEST=${MAPTEST:-$(tool dvvk-map-test)}
COMPARE=${COMPARE:-$(tool dvvk-sdr-compare)}
GOLDEN=${GOLDEN:-$HERE/sdr.sha256}
WORK=${WORK:-/tmp/dvvk-sdr}
FRAMES=${FRAMES:-12}
AT=${AT:-0,11}
mkdir -p "$WORK"

# golden.sh's overlay (a bottom bar with a soft top edge, a clock box, a dim
# strip), in a canvas of $1 x $2: its place and size scaled, at 3840x2160 the
# same bytes.
overlay() {
  OV=$WORK/overlay-$1x$2.bgra
  [ -s "$OV" ] && return 0
  python3 -I - "$OV" "$1" "$2" <<'PY'
import sys
W, H = int(sys.argv[2]), int(sys.argv[3])
def sy(v): return v * H // 2160
def sx(v): return v * W // 3840
rows = []
clear = bytes(W * 4)
step = max(4, sx(16))
for y in range(H):
    if sy(1700) <= y < sy(2000):
        a = min(255, (y - sy(1700)) * 4 * 2160 // H)
        px = bytearray()
        for x in range(0, W, step):
            c = (x * 255 // W) * a // 255
            px += bytes((c, a // 2, (a * 3) // 4, a)) * step
        rows.append(bytes(px[:W * 4]))
    elif sy(100) <= y < sy(220):
        row = bytearray(clear)
        row[sx(3300) * 4:sx(3700) * 4] = bytes((200, 200, 200, 230)) * (sx(3700) - sx(3300))
        rows.append(bytes(row))
    elif sy(900) <= y < sy(960):
        rows.append(bytes((10, 10, 10, 96)) * W)
    else:
        rows.append(clear)
open(sys.argv[1], 'wb').write(b''.join(rows))
PY
}
# the canvas of the runs that follow
canvas() {
  CW=$1 CH=$2
  overlay "$1" "$2"
  S="--mode static --overlay $OV"
  SIZE=
  [ "$1x$2" = 3840x2160 ] || SIZE="--canvas $1,$2"
}

OUT=$WORK/run.sha256
: > "$OUT"
size() { wc -c < "$1" | tr -d ' '; }
echo "# clip fel $(basename "$FEL") $(size "$FEL")" >> "$OUT"
[ -z "$MEL" ] || echo "# clip mel $(basename "$MEL") $(size "$MEL")" >> "$OUT"
[ -z "$P81" ] || echo "# clip p81 $(basename "$P81") $(size "$P81")" >> "$OUT"
[ -z "$P5" ] || echo "# clip p5 $(basename "$P5") $(size "$P5")" >> "$OUT"
[ -z "${SDR_VIDEO8:-}" ] || echo "# clip sdr8 $(basename "$SDR_VIDEO8") $(size "$SDR_VIDEO8")" >> "$OUT"
[ -z "${SDR_VIDEO10:-}" ] || echo "# clip sdr10 $(basename "$SDR_VIDEO10") $(size "$SDR_VIDEO10")" >> "$OUT"
bad=0
worst=0

# name clip "reconstruction options" "sdr options" "map-test options" [overlay options]
# The reconstruction options are the tunnel run's and the SDR run's; the SDR
# options the display (dvvk-bench's and dvvk-map-test's spell the same); the
# overlay options go to the SDR run only (the tunnel run is the film alone).
run() {
  name=$1 clip=$2 recon=$3 sdr=$4 cpu=$5 ov=${6:-}
  for f in $(echo "$AT" | tr , ' '); do
    for x in dv sdr cpu md.$f.bin md.txt; do : > "$WORK/$name.$f.$x"; done
  done
  # shellcheck disable=SC2086
  "$BENCH" --frames "$FRAMES" --rate 0 --dump "$WORK/$name.dv" --dump-at "$AT" --metadata "$WORK/$name.md" \
    --metadata-frames "$FRAMES" $SIZE $recon "$clip" > "$WORK/$name.dv.log" 2>&1 \
    || { echo "FAIL $name: the tunnel run exited $?" >&2; bad=1; return 0; }
  # shellcheck disable=SC2086
  "$BENCH" --frames "$FRAMES" --rate 0 --dump "$WORK/$name.sdr" --dump-at "$AT" --output sdr $SIZE $recon $sdr $ov "$clip" \
    > "$WORK/$name.sdr.log" 2>&1 || { echo "FAIL $name: the SDR run exited $?" >&2; bad=1; return 0; }
  for f in $(echo "$AT" | tr , ' '); do
    if [ ! -s "$WORK/$name.sdr.$f" ] || [ ! -s "$WORK/$name.dv.$f" ]; then
      echo "missing $name.$f" >> "$OUT"
      bad=1
      continue
    fi
    echo "$(sha256sum < "$WORK/$name.sdr.$f" | cut -c1-64) $name.$f" >> "$OUT"
    layer=
    case "$ov" in *--overlay*) layer="--overlay $OV" ;; esac
    # shellcheck disable=SC2086
    "$MAPTEST" --output sdr --size "$CW,$CH" $cpu $layer --samples 1 --frame "$WORK/$name.dv.$f" --out "$WORK/$name.cpu.$f" \
      "$WORK/$name.md.$f.bin" > "$WORK/$name.cpu.$f.log" 2>&1 \
      || { echo "FAIL $name.$f: dvvk-map-test exited $?" >&2; bad=1; continue; }
    # the tunnel picture's first rows carry its metadata packets in the
    # chroma's low bit (5 packets of 3072 pixels at most: 24 rows at 640)
    r=$("$COMPARE" --size "$CW,$CH" --rows "24,$CH" --ref "$WORK/$name.cpu.$f" "$WORK/$name.sdr.$f") \
      || { echo "FAIL $name.$f: dvvk-sdr-compare exited $?" >&2; bad=1; continue; }
    m=$(echo "$r" | sed -n 's/.*max \([0-9]*\) at.*/\1/p' | sort -n | tail -1)
    eq=$(echo "$r" | sed -n 's/.*equal \([0-9.]*\)%.*/\1/p' | sort -n | head -1)
    echo "$name.$f: max $m code(s) from the CPU map, at least $eq% of a channel's samples equal"
    [ "$m" -le 1 ] || { echo "FAIL $name.$f: more than one code from the CPU map" >&2; echo "$r" >&2; bad=1; }
    [ "$m" -le "$worst" ] || worst=$m
    for x in dv sdr cpu md.$f.bin; do : > "$WORK/$name.$f.$x"; done
    for x in "$WORK/$name.dv.$f" "$WORK/$name.sdr.$f" "$WORK/$name.cpu.$f"; do : > "$x"; done
  done
}

B="--el-scaler bilinear"
canvas 3840 2160
run fel-cb1           "$FEL" "--cb1" "" ""
run fel-bl            "$FEL" "$B" "" ""
run fel-off           "$FEL" "--fel 0" "" ""
run fel-cb1-100       "$FEL" "--cb1" "--white 100" "--white 100"
run fel-cb1-g22       "$FEL" "--cb1" "--gamma22" "--gamma22"
run fel-cb1-limited   "$FEL" "--cb1" "--limited" "--limited"
run fel-cb1-nodither  "$FEL" "--cb1" "--no-dither" "--no-dither"
run fel-cb1-static    "$FEL" "--cb1" "" "" "$S"
run fel-bl-static     "$FEL" "$B" "" "" "$S"
run fel-cb1-lim-static "$FEL" "--cb1" "--limited" "--limited" "$S"
run fel-box           "$FEL" "$B --dest 960,540,1920,1080" "" ""
if [ -n "$MEL" ]; then
  run mel-cb1         "$MEL" "--cb1" "" ""
  run mel-cb1-100     "$MEL" "--cb1" "--white 100" "--white 100"
  run mel-cb1-static  "$MEL" "--cb1" "" "" "$S"
fi
if [ -n "$P81" ]; then
  run p81-cb1         "$P81" "--cb1" "" ""
  run p81-cb1-100     "$P81" "--cb1" "--white 100" "--white 100"
  run p81-box         "$P81" "$B --dest 960,540,1920,1080" "" ""
fi
if [ -n "$P5" ]; then
  P=${P5_START:-34.6}
  run p5-cb1          "$P5" "--cb1 --start $P" "" ""
  run p5-cb1-100      "$P5" "--cb1 --start $P" "--white 100" "--white 100"
fi
# Videos without Dolby Vision (dvvk_hdr10_to_dovi's metadata, dvvk-bench
# --source): the Profile 8.1 clip's base layer as the HDR10 video it is, and
# the same codes read as an HLG video's
if [ -n "$P81" ]; then
  run hdr10           "$P81" "--cb1 --source hdr10" "" ""
  run hdr10-100       "$P81" "--cb1 --source hdr10" "--white 100" "--white 100"
  run hdr10-static    "$P81" "--cb1 --source hdr10" "" "" "$S"
  run hlg             "$P81" "--cb1 --source hlg" "" "--hlg"
  run hlg-100         "$P81" "--cb1 --source hlg" "--white 100" "--hlg --white 100"
  run hlg-g22-static  "$P81" "--cb1 --source hlg" "--gamma22" "--hlg --gamma22" "$S"
fi
# CroqueMr's CB1 targets (DVVK_SDR_POWER, _BLACK, _BT2020): Reference, Bright
# room, Custom at both ends of its gamma and with a black, BT.2020 with the
# GUI, and an HLG source
REF="--white 100 --gamma 2.4 --exact-black 0"
run fel-cb1-reference "$FEL" "--cb1" "$REF" "$REF"
run fel-cb1-custom    "$FEL" "--cb1" "--white 48 --gamma 2.6 --exact-black 0.05" "--white 48 --gamma 2.6 --exact-black 0.05"
run fel-cb1-g18-black "$FEL" "--cb1" "--white 20 --gamma 1.8 --exact-black 5" "--white 20 --gamma 1.8 --exact-black 5"
run fel-cb1-bt2020-static "$FEL" "--cb1" "$REF --bt2020" "$REF --bt2020" "$S"
[ -z "$MEL" ] || run mel-cb1-bright "$MEL" "--cb1" "--white 200 --gamma 2.2 --exact-black 0" \
  "--white 200 --gamma 2.2 --exact-black 0"
[ -z "$P5" ] || run p5-cb1-g28 "$P5" "--cb1 --start ${P5_START:-34.6}" "--white 500 --gamma 2.8 --exact-black 0" \
  "--white 500 --gamma 2.8 --exact-black 0"
[ -z "$P81" ] || run hlg-bt2020 "$P81" "--cb1 --source hlg" "$REF --bt2020" "--hlg $REF --bt2020"
# SDR videos (dvvk_sdr_to_dovi's metadata, dvvk-bench --source sdr), a
# 1920x1080 picture fitted into the canvas: rounded 8-bit, dithered 10-bit,
# limited range with the GUI
V="--sdr-video"
if [ -n "${SDR_VIDEO8:-}" ]; then
  run sdr8            "$SDR_VIDEO8" "--source sdr" "--no-dither" "$V --no-dither"
  run sdr8-lim-static "$SDR_VIDEO8" "--source sdr" "--no-dither --limited" "$V --no-dither --limited" "$S"
fi
[ -z "${SDR_VIDEO10:-}" ] || run sdr10 "$SDR_VIDEO10" "--source sdr" "" "$V"

# Other canvases: the film fitted (a 3840 wide one resized into the smaller
# two, unscaled and pillarboxed in 4096x2160)
canvas 1920 1080
run fel-1080          "$FEL" "$B" "" ""
run fel-1080-cb1      "$FEL" "--cb1" "" ""
run fel-1080-100      "$FEL" "$B" "--white 100" "--white 100"
run fel-1080-static   "$FEL" "$B" "" "" "$S"
[ -z "$MEL" ] || run mel-1080 "$MEL" "$B" "" ""
[ -z "$P81" ] || run p81-1080 "$P81" "$B" "" ""
[ -z "$P81" ] || run p81-1080-static "$P81" "$B" "--limited" "--limited" "$S"
[ -z "$P5" ] || run p5-1080 "$P5" "--cb1 --start ${P5_START:-34.6}" "" ""
[ -z "$P81" ] || run hdr10-1080 "$P81" "$B --source hdr10" "" ""
[ -z "$P81" ] || run hlg-1080 "$P81" "$B --source hlg" "--limited" "--hlg --limited" "$S"
[ -z "${SDR_VIDEO8:-}" ] || run sdr8-1080 "$SDR_VIDEO8" "--source sdr" "--no-dither" "$V --no-dither"
[ -z "${SDR_VIDEO10:-}" ] || run sdr10-1080-static "$SDR_VIDEO10" "--source sdr" "" "$V" "$S"
canvas 1280 720
run fel-720           "$FEL" "$B" "" ""
[ -z "$P81" ] || run p81-720-static "$P81" "$B" "" "" "$S"
canvas 4096 2160
run fel-4096-cb1      "$FEL" "--cb1" "" ""
[ -z "$P81" ] || run p81-4096-static "$P81" "--cb1" "" "" "$S"

# DVVK_OVERLAY_FLIP_Y: the overlay stored bottom first gives its twin's bytes
canvas 3840 2160
twin() {
  name=$1 clip=$2
  shift 2
  # shellcheck disable=SC2086
  "$BENCH" --frames "$FRAMES" --rate 0 --dump "$WORK/$name.flip" --dump-at "$AT" --output sdr $SIZE --flip "$@" "$clip" \
    > "$WORK/$name.flip.log" 2>&1 || { echo "FAIL $name~flip: dvvk-bench exited $?" >&2; bad=1; return 0; }
  for f in $(echo "$AT" | tr , ' '); do
    h=$(sha256sum < "$WORK/$name.flip.$f" | cut -c1-64)
    : > "$WORK/$name.flip.$f"
    if ! grep -q "^$h $name.$f\$" "$OUT"; then
      echo "sdr-check.sh: FLIP_Y $name.$f differs from its twin" >&2
      bad=1
    fi
  done
}
# shellcheck disable=SC2086
twin fel-cb1-static "$FEL" --cb1 $S
# shellcheck disable=SC2086
twin fel-bl-static "$FEL" $B $S
canvas 1920 1080
# shellcheck disable=SC2086
twin fel-1080-static "$FEL" $B $S

n=$(grep -vc '^#' "$OUT")
if [ "$bad" != 0 ]; then
  echo "sdr-check.sh: FAILED"
  exit 1
fi
echo "sdr-check.sh: every sample within $worst code(s) of the CPU map ($n pictures), FLIP_Y twins identical"
if [ "$MODE" = update ]; then
  {
    echo "# SDR output hashes (tools/sdr-check.sh), valid for the GPU and driver they were recorded on:"
    echo "# ${SDR_GPU:-unknown GPU}"
    cat "$OUT"
  } > "$GOLDEN"
  echo "sdr-check.sh: wrote $n hashes to $GOLDEN"
  exit 0
fi
if [ ! -s "$GOLDEN" ]; then
  echo "sdr-check.sh: no $GOLDEN to compare hashes with"
  exit 0
fi
grep -v '^# ' "$GOLDEN" > "$WORK/golden.cmp" || true
grep -v '^# ' "$OUT" > "$WORK/run.cmp" || true
grep '^# clip' "$GOLDEN" > "$WORK/golden.clips" || true
grep '^# clip' "$OUT" > "$WORK/run.clips" || true
if [ "$(sha256sum < "$WORK/golden.clips")" != "$(sha256sum < "$WORK/run.clips")" ]; then
  echo "sdr-check.sh: other clips than $GOLDEN was recorded with: hashes not compared"
elif [ "$(sha256sum < "$WORK/golden.cmp")" = "$(sha256sum < "$WORK/run.cmp")" ]; then
  echo "sdr-check.sh: hashes identical ($n)"
else
  d=$(grep -vxFf "$WORK/golden.cmp" "$WORK/run.cmp" | wc -l | tr -d ' ')
  echo "sdr-check.sh: $d of $n hashes differ from $GOLDEN ($(sed -n 2p "$GOLDEN" | cut -c3-)): expected on another GPU or driver"
  [ "${SDR_STRICT:-0}" = 0 ] || exit 1
fi
