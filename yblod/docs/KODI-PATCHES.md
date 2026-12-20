# Kodi patches

YBLOD's Kodi changes are one series of patches on Kodi Piers `3a61251b`
(22.0rc2 and 301 commits). The files live in two owner folders,
`yblod/patches/kodi/` (general fixes) and
`yblod-engine/patches/kodi/` (Dolby Vision), and are linked into
`projects/Generic/patches/kodi/` (`yblod/tools/link-patches.sh --fix`), where
LibreELEC applies them after `packages/mediacenter/kodi/patches/*.patch`, in
file-name order (`LC_ALL=C`). Each file is `git format-patch` output whose
message says what the patch is for, what it needs and which earlier patches it
replaces.

## Names

`kodi-99NN-<area>-<subject>.patch`, in three ranges so that either folder can
take a new patch without renumbering the other:

| Numbers | Folder | What |
| --- | --- | --- |
| 9900-9949 | `yblod/patches/kodi/` | General fixes. Each applies to Kodi as LibreELEC patches it, on its own. |
| 9950-9989 | `yblod-engine/patches/kodi/` | Dolby Vision, in dependency order. The patches build only together; `HAVE_DVBRIDGE` is defined by 9957. |
| 9990-9999 | `yblod/patches/kodi/` | General patches that change code the Dolby Vision patches add, so they sort after them. |

A new patch takes the next free number in its range.

## The series

| File | What it does | Lines added / removed |
| --- | --- | --- |
| `yblod/patches/kodi/kodi-9900-guilib-image-animation-restarts-when-shown.patch` | guilib: an image's animated texture restarts each time it shows | +18 / -0 |
| `yblod/patches/kodi/kodi-9901-guilib-grouplist-wheel-from-scroll-destination.patch` | guilib: grouplist mouse wheel steps from the scroll destination | +8 / -3 |
| `yblod/patches/kodi/kodi-9902-input-mouse-pointer-stays-on-keys.patch` | input: a key can leave the mouse pointer up | +23 / -3 |
| `yblod/patches/kodi/kodi-9903-activeae-sink-retry-and-display-lost.patch` | ActiveAE: reopen the sink after a failed init, answer DISPLAYLOST always | +37 / -3 |
| `yblod/patches/kodi/kodi-9904-videoplayer-realtime-passthrough.patch` | VideoPlayer: pass audio through for realtime (live) streams | +22 / -13 |
| `yblod/patches/kodi/kodi-9905-addons-preinstalled-addon-updates.patch` | addons: update the add-ons YBLOD pre-installs from its own repository | +14 / -0 |
| `yblod/patches/kodi/kodi-9906-vaapi-depth-and-chroma-from-sw-pix-fmt.patch` | VAAPI: take the surface bit depth and chroma from sw_pix_fmt | +14 / -12 |
| `yblod/patches/kodi/kodi-9907-ffmpeg-keep-draining-hardware-decoder.patch` | FFmpeg: keep draining a hardware decoder until it reaches EOF | +4 / -0 |
| `yblod/patches/kodi/kodi-9908-live-tv-start.patch` | VideoPlayer: start live TV sooner | +44 / -11 |
| `yblod/patches/kodi/kodi-9909-videoplayer-hable-default-tone-mapping.patch` | VideoPlayer: Hable is the default tone mapping method (it was off) | +1 / -1 |
| `yblod/patches/kodi/kodi-9910-videoplayer-mastering-luminance-by-value.patch` | VideoPlayer: mastering luminance compared by value, not by fraction (a periodic HDR10 renderer reconfiguration) | +8 / -4 |
| `yblod-engine/patches/kodi/kodi-9950-dv-stream-and-picture-metadata.patch` | Dolby Vision: carry stream and picture metadata through VideoPlayer | +101 / -1 |
| `yblod-engine/patches/kodi/kodi-9951-dv-dvbridge-library.patch` | Dolby Vision: add the tools/dvbridge library | +1571 / -1 |
| `yblod-engine/patches/kodi/kodi-9952-dv-decoder.patch` | Dolby Vision: decode both layers and the metadata in the FFmpeg decoder | +618 / -2 |
| `yblod-engine/patches/kodi/kodi-9953-dv-display-drm-and-diagnostics.patch` | Dolby Vision: display capabilities, DRM output state and diagnostics | +1590 / -26 |
| `yblod-engine/patches/kodi/kodi-9954-dv-gui-composite-hooks.patch` | Dolby Vision: GUI composite hooks | +66 / -9 |
| `yblod-engine/patches/kodi/kodi-9955-dv-settings-strings-and-player-info.patch` | Dolby Vision: settings, strings and player information | +1798 / -1 |
| `yblod-engine/patches/kodi/kodi-9956-dv-vulkan-engine-adapter.patch` | Dolby Vision: the Vulkan engine adapter | +2112 / -0 |
| `yblod-engine/patches/kodi/kodi-9957-dv-renderer-window-and-build.patch` | Dolby Vision: renderer, window and build switch | +2247 / -22 |
| `yblod-engine/patches/kodi/kodi-9958-dv-bridge-at-the-mode-size.patch` | Dolby Vision: the bridge (scanout, GUI raster, engine canvas) at the display mode's size | +84 / -34 |
| `yblod-engine/patches/kodi/kodi-9959-dv-sdr-output-and-fallback.patch` | Dolby Vision: "Convert to SDR" (the engine's SDR output as an ordinary RGB picture), its settings, automatic fallback | +440 / -66 |
| `yblod-engine/patches/kodi/kodi-9960-dv-hdr-videos-through-the-sdr-output.patch` | Dolby Vision: HDR10, HDR10+ and HLG videos through the SDR output, with the switch back to Kodi's tone mapping | +288 / -46 |
| `yblod-engine/patches/kodi/kodi-9961-dv-refused-title-plays-as-the-base-layer.patch` | Dolby Vision: a title whose pictures the engine keeps refusing (24 in a row over 3 s) restarts where it was as plain base-layer video | +37 / -0 |
| `yblod-engine/patches/kodi/kodi-9962-dv-output-of-the-title-in-the-video-osd.patch` | Dolby Vision: the playing title's output chosen in the video OSD (Video settings > Output mode), strings 45142 to 45145; the choice takes effect only with kodi-9967 | +379 / -13 |
| `yblod-engine/patches/kodi/kodi-9963-dv-sdr-displays-and-bt2020.patch` | Dolby Vision: CroqueMr's CB1 SDR displays (SDR display) and BT.2020 colours, strings 45146 to 45160 | +509 / -25 |
| `yblod-engine/patches/kodi/kodi-9964-dv-picture-upscaling.patch` | Dolby Vision: picture upscaling with FSR 1 (two tiers by source size), strings 45161 to 45166 | +193 / -1 |
| `yblod-engine/patches/kodi/kodi-9965-dv-player-led-dolby-vision.patch` | Dolby Vision: player-led Dolby Vision (the engine's LLDV to the TV's target from its Dolby Vision VSVDB, `DVBRIDGE_TUNNEL_FORMAT` lldv), strings 45167 to 45170 | +501 / -23 |
| `yblod-engine/patches/kodi/kodi-9966-dv-hdr10-rendering-reference.patch` | Dolby Vision: HDR10 Rendering Reference (the HDR10 output mapped to a display the user describes), strings 45171 to 45188 | +338 / -5 |
| `yblod-engine/patches/kodi/kodi-9967-dv-output-restarts-reconfigure-the-renderer.patch` | Dolby Vision: a restart for another output (the video OSD's choice, an output refused while playing, the engine not starting or refusing the pictures) configures the renderer again, so the window begins the new output | +42 / -8 |
| `yblod-engine/patches/kodi/kodi-9968-dv-gui-raster-share-failure-step.patch` | Dolby Vision: the GUI raster sharing warning names the step that failed and its value (logging only) | +57 / -7 |
| `yblod-engine/patches/kodi/kodi-9969-dv-hdr10plus-one-mode-change.patch` | Dolby Vision: an HDR10+ video that plays as Dolby Vision starts with one HDMI mode change (the demuxer finds HDR10+ in the first video packet, the player then starts the video as a Dolby Vision one) | +180 / -1 |
| `yblod-engine/patches/kodi/kodi-9970-dv-sdr-and-hdr10-videos-through-the-engine.patch` | Dolby Vision: SDR and HDR10 videos through the engine (dvbridge.enginevideo, off by default): SDR videos through the SDR output as they are, HDR10 and HDR10+ videos as HDR10 with their own signal where the TV takes HDR10 through the tunnel; strings 45189 and 45190 | +359 / -31 |
| `yblod-engine/patches/kodi/kodi-9971-dv-output-mode-off-keeps-videos-off-the-engine.patch` | Dolby Vision: with Output mode Off no SDR or HDR10 video goes through the engine, whatever dvbridge.enginevideo or `KODI_ENGINE_VIDEO` says; the setting is greyed out then; string 45190 reworded | +20 / -11 |
| `yblod-engine/patches/kodi/kodi-9972-dv-zoom-view-modes-and-picture-settings-in-the-engine.patch` | Dolby Vision: zoom, view modes, pixel ratio, vertical shift, brightness, contrast and the scaling method shown by the engine (dvvk_set_view) instead of sending an SDR or HDR10 video to Kodi's renderer; only a rotation still does; string 45190 reworded | +236 / -39 |
| `yblod-engine/patches/kodi/kodi-9973-dv-a-change-of-tunnel-signal-commits-as-a-modeset.patch` | Dolby Vision: a picture that changes the tunnel's signal (format or HDR metadata) commits with ALLOW_MODESET; the first HDR10 picture after the startup signal's Dolby Vision frame was refused (errno 22) and shown 0.3 to 0.4 s late | +15 / -5 |
| `yblod-engine/patches/kodi/kodi-9974-dv-sdr-videos-reach-the-engine-where-hdr-ones-are-converted.patch` | Dolby Vision: the SDR output's conversion of HDR10 or HLG videos, and HDR10 or HDR10+ to Dolby Vision, keep only the videos of their own transfer from the engine; an SDR video went to Kodi's renderer on an SDR display, with Kodi's HDR setting off or without HLG, with no log line | +7 / -3 |
| `yblod-engine/patches/kodi/kodi-9975-dv-software-decoded-videos-are-not-logged-as-the-engines.patch` | Dolby Vision: a video decoded in software (hardware decoding off, or a stream VAAPI does not decode) logs that it plays through Kodi's renderer instead of an "Engine video" line; the engine takes VAAPI surfaces only | +3 / -1 |
| `yblod-engine/patches/kodi/kodi-9976-dv-a-picture-prepared-and-not-presented-gives-its-slot-back.patch` | Dolby Vision: a picture prepared twice before a present (the GUI's stereoscopic 3D mode during a 2D video) gives the first one's scanout slot back; the slot stayed ready, every later picture was refused without a log line and the video stood still until the stop. A picture with no slot is logged with the slots' state | +18 / -1 |
| `yblod-engine/patches/kodi/kodi-9977-dv-a-window-without-a-video-control-still-shows-the-gui.patch` | Dolby Vision: a window with no video control (an add-on's `xbmcgui.Window`, a skin window without a `videowindow`) over a video the engine shows has the picture prepared at its last place with `DVVK_FRAME_NO_PICTURE`, where the library takes it: the GUI over black, the video playing on. Nothing was committed, the TV held the last frame and the video stalled until a window drew it again | +72 / -1 |
| `yblod-engine/patches/kodi/kodi-9978-dv-output-images-for-the-engines-lean-pass.patch` | Dolby Vision: while the engine shows SDR and HDR10 videos (dvbridge.enginevideo), each scanout slot gets an output image for the engine's lean pass (`dvvk_set_output_image`) in the layout the display plane scans out, or one without a compression plane if the engine does not draw into that; nothing is drawn into them yet. A Dolby Vision title gets them too while the setting is on, and leaves them unused (about 64 MB at 3840x2160) | +142 / -0 |
| `yblod-engine/patches/kodi/kodi-9979-dv-sdr-and-hdr10-videos-through-the-engines-lean-pass.patch` | Dolby Vision: an SDR or HDR10 video shown as it is, outside the Master Reference contract, is drawn by the engine's lean pass (`DVVK_FRAME_LEAN`) into the slot's output image; a frame the engine refuses takes the full pass into the slot's buffer, and the lean pass is not asked again until something the refusal may come from changes; the pass is logged when it changes | +85 / -7 |
| `yblod/patches/kodi/kodi-9990-variable-refresh-rate.patch` | windowing: variable refresh rate (FreeSync) for refresh rate changes | +251 / -2 |

The patches up to `kodi-9957` and `kodi-9990` add the 10538 lines and remove
the 109 lines that separated LibreELEC's Kodi from YBLOD 0.5.0's; no line is
added by one of them and removed by another.

The patches after those came later, each a layer on the series as it was,
written without touching the earlier files. `kodi-9909` and `kodi-9958` to
`kodi-9962` shipped in 0.5.1: 9909 and 9958 to 9960 are the SDR output
([OUTPUT-MODES.md](../../yblod-engine/docs/intel-dv/OUTPUT-MODES.md#convert-to-sdr)),
9961 and 9962 a refused title and the video OSD's output choice, which
took effect only with kodi-9967. `kodi-9910` and `kodi-9963` to `kodi-9968`
came after 0.5.1, `kodi-9969` after 0.6.0, `kodi-9970` after 0.6.1,
`kodi-9971` to `kodi-9979` after 0.6.2.

The three Dolby Vision patches of the SDR output change lines that 9950 to
9957 added (132 of them); with them and 9909 the series was +11205 / -110
against LibreELEC's Kodi. `kodi-9990` still applies after them with no
offset: what they change in the files it patches is above its hunks and line
for line. When the series is next regrouped they fold into 9953 (DRM state),
9955 (settings and strings, 45126 to 45141), 9956 (the adapter) and 9957 (the
window and renderer).

## Where the old patches went

Until 0.5.0 the series was its own development history: 70 files
(`kodi-9990` to `kodi-9999-yblod-61`), with about a quarter of what the older
ones added removed again by later ones. They were regrouped into the series
above with the tree unchanged: replayed on Kodi `e6192109` and LibreELEC's
patches, the old and the new series give the same git tree
(`f495ff9e4d5376b202fcc6e7dad7764e9be0f80a`). Each old patch went into the
new ones its surviving lines are in; a line a later patch rewrote stayed with
the patch that first added it, except that Dolby Vision code never moved into
a general patch and VRR code never into a Dolby Vision one.

| Old patch | Now in |
| --- | --- |
| `kodi-9990-native-dv` | 9950, 9951, 9952, 9953, 9955, 9957 |
| `kodi-9993-fel-presentation-pairing` | 9951, 9952 |
| `kodi-9993-guiimage-restart-animation-when-shown` | 9900 |
| `kodi-9994-hdmi-recovery` | 9953, 9957 |
| `kodi-9994-input-mouse-pointer-stays-on-keys` | 9902 |
| `kodi-9995-diagnostics` | 9953, 9957 |
| `kodi-9995-realtime-passthrough` | 9904 |
| `kodi-9996-output-modes-and-info` | 9953, 9955, 9957 |
| `kodi-9997-dv-static-metadata-latch` | 9952 |
| `kodi-9997-grouplist-wheel-destination` | 9901 |
| `kodi-9998-activeae-sink-retry` | 9903 |
| `kodi-9999-activeae-display-lost` | 9903 |
| `kodi-9999-dv-display-reset` | 9957 |
| `kodi-9999-dv-single-modeset` | 9953, 9957 |
| `kodi-9999-vaapi-live-10bit` | 9906 |
| `kodi-9999-yblod-01-qsv-offload` | 9951, 9955, 9957 |
| `kodi-9999-yblod-02-dv-menu` | 9951, 9955, 9957 |
| `kodi-9999-yblod-03-native-source` | 9907, 9951, 9952, 9953, 9954, 9956, 9957 |
| `kodi-9999-yblod-04-native-startup` | 9957 |
| `kodi-9999-yblod-05-remove-legacy-settings` | nothing (all it added was removed later) |
| `kodi-9999-yblod-06-menu-target` | 9957 |
| `kodi-9999-yblod-07-sdr-restore` | 9953, 9957 |
| `kodi-9999-yblod-08-live-decoder-framerate` | 9908 |
| `kodi-9999-yblod-09-live-single-open` | 9908 |
| `kodi-9999-yblod-10-live-display-coordination` | 9957 |
| `kodi-9999-yblod-11-live-audio-preroll` | 9908 |
| `kodi-9999-yblod-12-native-gui-redraw` | 9954 |
| `kodi-9999-yblod-13-native-home-cache` | 9954 |
| `kodi-9999-yblod-14-native-async-pack` | nothing (all it added was removed later) |
| `kodi-9999-yblod-15-native-gui-revision` | 9956, 9957 |
| `kodi-9999-yblod-18-dolby-vision-category` | 9955 |
| `kodi-9999-yblod-20-optional-addon-updates` | 9905 |
| `kodi-9999-yblod-21-dv-engine-settings` | 9955, 9957 |
| `kodi-9999-yblod-22-native-pgs-subtitles` | 9954, 9957 |
| `kodi-9999-yblod-23-vulkan-engine` | 9955, 9956, 9957 |
| `kodi-9999-yblod-24-mel-no-el` | 9950, 9952, 9957 |
| `kodi-9999-yblod-25-vulkan-cb1-reference` | 9956, 9957 |
| `kodi-9999-yblod-26-amdgpu-opaque-framebuffer` | 9953 |
| `kodi-9999-yblod-27-vulkan-engine-sync` | 9956 |
| `kodi-9999-yblod-28-dv-stable-commit` | 9953 |
| `kodi-9999-yblod-29-vulkan-engine-split` | 9951, 9956, 9957 |
| `kodi-9999-yblod-30-vulkan-only` | 9951, 9955, 9956, 9957 |
| `kodi-9999-yblod-31-dv-tunnel-hdr10` | 9953, 9955, 9956, 9957 |
| `kodi-9999-yblod-32-dolby-vision-menu` | 9953, 9955, 9956 |
| `kodi-9999-yblod-33-el-bilinear` | 9956 |
| `kodi-9999-yblod-34-hdr10plus` | 9952, 9953, 9955, 9956, 9957 |
| `kodi-9999-yblod-35-even-geometry` | 9957 |
| `kodi-9999-yblod-36-variable-refresh-rate` | 9990 |
| `kodi-9999-yblod-40-dv-surface-without-texture` | 9957 |
| `kodi-9999-yblod-41-dv-software-pictures` | 9957 |
| `kodi-9999-yblod-42-dv-surface-pool-reset` | 9956 |
| `kodi-9999-yblod-43-dv-hold-repeated-picture` | 9953, 9956, 9957 |
| `kodi-9999-yblod-44-dv-gui-unchanged` | 9956, 9957 |
| `kodi-9999-yblod-45-dv-engine-recovery` | 9956, 9957 |
| `kodi-9999-yblod-46-dv-restore-retry` | 9957 |
| `kodi-9999-yblod-47-dv-scaler-latch` | 9956, 9957 |
| `kodi-9999-yblod-48-dv-housekeeping` | 9956, 9957 |
| `kodi-9999-yblod-49-dv-queued-flips` | 9953, 9956, 9957 |
| `kodi-9999-yblod-50-fel-resync` | 9951, 9952 |
| `kodi-9999-yblod-51-dv-decoder-fallback` | 9952 |
| `kodi-9999-yblod-52-dv-edid-eeodb` | 9953 |
| `kodi-9999-yblod-53-addon-repository-pinning` | 9905 |
| `kodi-9999-yblod-54-string-ids` | 9955, 9990 |
| `kodi-9999-yblod-55-dvbridge-unused` | 9951 |
| `kodi-9999-yblod-56-unused-leftovers` | 9951, 9956 |
| `kodi-9999-yblod-57-diagnostics-cost` | 9953, 9955 |
| `kodi-9999-yblod-58-decode-allocations` | 9950, 9952, 9957 |
| `kodi-9999-yblod-59-string-ids-in-render` | 9955, 9956, 9957 |
| `kodi-9999-yblod-60-spdx-tags` | 9956 |
| `kodi-9999-yblod-61-hdr10plus-flags-type` | 9957 |
