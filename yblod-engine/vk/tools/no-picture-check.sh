#!/bin/sh
# DVVK_FRAME_NO_PICTURE's check, headless on a box with the GPU: a frame
# without its picture shows none of it.
#
#   no-picture-check.sh FEL_CLIP P81_CLIP SDR_CLIP
#
# For each output (the tunnel's full pass from a FEL and a P8.1 video, HDR10
# from the P8.1 video, the lean pass to SDR) dvvk-bench draws pictures 0 and
# 11 with --no-picture: without an overlay every pixel below the metadata
# rows is the same; under the overlay both pictures are the same bytes there,
# and differ from the same pictures drawn with their picture.
#
# BENCH: dvvk-bench (default: next to this script, else PATH). WORK: scratch
# directory (default /tmp/dvvk-no-picture; about 33 MB a dump).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
FEL=${1:?usage: no-picture-check.sh FEL_CLIP P81_CLIP SDR_CLIP}
P81=${2:?usage: no-picture-check.sh FEL_CLIP P81_CLIP SDR_CLIP}
SDR=${3:?usage: no-picture-check.sh FEL_CLIP P81_CLIP SDR_CLIP}
BENCH=${BENCH:-$HERE/dvvk-bench}
[ -x "$BENCH" ] || BENCH=dvvk-bench
WORK=${WORK:-/tmp/dvvk-no-picture}
mkdir -p "$WORK"
fails=0
fail() { echo "FAIL $*"; fails=$((fails + 1)); }

# The overlay: raw 3840x2160 BGRA premultiplied, a bar at the bottom and a
# translucent box in the middle (where the picture would be).
OV=$WORK/overlay.bgra
python3 -I - "$OV" <<'EOF'
import sys
W, H = 3840, 2160
clear = bytes(W * 4)
bar = bytes([40, 40, 40, 255]) * W
box = bytes(1000 * 4) + bytes([0, 0, 96, 128]) * 1840 + bytes(1000 * 4)
with open(sys.argv[1], "wb") as f:
    for y in range(H):
        f.write(bar if y >= 1900 else box if 800 <= y < 1300 else clear)
EOF

# The pictures' bytes below the metadata rows: "same A B", "differ A B",
# "uniform A".
compare() {
  python3 -I - "$@" <<'EOF'
import sys
SKIP = 8 * 3840 * 4
op, files = sys.argv[1], sys.argv[2:]
data = [open(f, "rb").read()[SKIP:] for f in files]
if op == "same":
    sys.exit(0 if data[0] == data[1] else 1)
if op == "differ":
    sys.exit(0 if data[0] != data[1] else 1)
unit = data[0][:8]  # the tunnel packs pixels in pairs
sys.exit(0 if data[0] == unit * (len(data[0]) // 8) else 1)
EOF
}

run() { # run NAME CLIP OPTIONS...: pictures 0 and 11 to WORK/NAME.0 and .11
  rn=$1 rclip=$2
  shift 2
  rm -f "$WORK/$rn".*
  "$BENCH" --frames 12 --rate 0 --dump "$WORK/$rn" --dump-at 0,11 "$@" "$rclip" > "$WORK/$rn.log" 2>&1 \
    || { fail "$rn: dvvk-bench exited $?"; cat "$WORK/$rn.log" >&2; return 1; }
  ! grep -q 'refused [1-9]' "$WORK/$rn.log" || { fail "$rn: frames refused"; cat "$WORK/$rn.log" >&2; return 1; }
}

case_() { # case_ NAME CLIP OPTIONS...
  name=$1 clip=$2
  shift 2
  ov="--overlay $OV --mode static"
  # shellcheck disable=SC2086
  run "$name-bare" "$clip" --no-picture "$@" || return 0
  for f in 0 11; do
    compare uniform "$WORK/$name-bare.$f" || fail "$name.$f: without an overlay, not one value"
  done
  # shellcheck disable=SC2086
  run "$name" "$clip" --no-picture $ov "$@" || return 0
  # shellcheck disable=SC2086
  run "$name-shown" "$clip" $ov "$@" || return 0
  compare same "$WORK/$name.0" "$WORK/$name.11" || fail "$name: pictures 0 and 11 differ"
  for f in 0 11; do
    compare differ "$WORK/$name.$f" "$WORK/$name-bare.$f" || fail "$name.$f: no overlay"
    compare differ "$WORK/$name.$f" "$WORK/$name-shown.$f" || fail "$name.$f: the same as with the picture"
  done
  echo "$name: done"
  rm -f "$WORK/$name".* "$WORK/$name"-*
}

case_ dv-fel "$FEL" --desktop
case_ dv-p81 "$P81" --desktop
case_ hdr10 "$P81" --output hdr10
case_ sdr-lean "$SDR" --output sdr --source sdr --no-dither --lean
rm -f "$OV"
[ "$fails" = 0 ] && echo "no-picture-check: OK" || { echo "no-picture-check: $fails failure(s)"; exit 1; }
