#!/bin/sh
# The SDR videos sdr-check.sh plays as such (SDR_VIDEO8, SDR_VIDEO10): FFmpeg's
# testsrc2 (colour bars, a ramp, saturated moving shapes) as 1920x1080
# BT.709 limited-range H.264 8-bit and HEVC Main10, 24 pictures, chroma
# sited left. Needs ffmpeg with libx264 and libx265.
#
#   sdr-video-clips.sh DIR
set -eu
DIR=${1:?usage: sdr-video-clips.sh DIR}
mkdir -p "$DIR"
make() {
  out=$1 pixfmt=$2
  shift 2
  [ -s "$out" ] && return 0
  ffmpeg -v error -f lavfi -i testsrc2=size=1920x1080:rate=24,format=rgb24 -frames:v 24 \
    -vf "scale=out_color_matrix=bt709:out_range=tv:flags=accurate_rnd+full_chroma_int,format=$pixfmt" \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv -chroma_sample_location left \
    "$@" "$out"
}
make "$DIR/sdr-h264-8bit.mkv" yuv420p -c:v libx264 -qp 4 -profile:v high -threads 1
make "$DIR/sdr-hevc-10bit.mkv" yuv420p10le -c:v libx265 -x265-params log-level=error:qp=4:pools=1:frame-threads=1 -profile:v main10
echo "SDR_VIDEO8=$DIR/sdr-h264-8bit.mkv SDR_VIDEO10=$DIR/sdr-hevc-10bit.mkv"
