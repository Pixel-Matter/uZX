#!/bin/sh
# Burns the Chocolate Chip promo's captions (chocolate-chip.ass) and the app icon of its two titles into
# the scenario's render. See Captions in docs/scenario-render.md.
#
#   chocolate-chip-captions.sh <render.mp4> <out.mp4> [preview]
#
# preview: 1280 x 720 at 30 fps in H.264, in about four minutes; without it, the render's size in AV1, in longer.
# CARDS=<folder> also shows its card_tuning.png and card_tempo.png, pictures of the Tuning and Key window
# and the Tempo Inspector, under the two detection captions.
# FFMPEG=<path>: an ffmpeg with libass; Homebrew's ffmpeg@6 by default.
set -eu
in=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
out=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
mode=${3:-}
cd "$(dirname "$0")/../.."
ffmpeg=${FFMPEG:-/opt/homebrew/opt/ffmpeg@6/bin/ffmpeg}

# Positions are for the 3840 x 2160 render: the window's 1280 x 720 at scale 3.
# The pictures laid over the render take its BT.709 matrix; left to ffmpeg they get BT.601, and duller greens.
yuv="scale=out_color_matrix=bt709:out_range=tv,format=yuva444p"
# The icon, trimmed to its shape, 354 x 288 with a dark halo, in the room the titles leave it.
graph="[1:v]crop=975:794:15:115,scale=354:288:flags=lanczos,format=rgba,pad=474:408:60:60:color=black@0,split[i1][i2];
[i2]colorchannelmixer=rr=0:gg=0:bb=0,gblur=sigma=10,lut=a='min(255,val*8)',gblur=sigma=12[halo];
[halo][i1]overlay=format=rgb,$yuv,split[l1][l2];
[l1]fade=in:st=0.36:d=0.2:alpha=1,fade=out:st=5.2:d=0.2:alpha=1[intro];
[l2]fade=in:st=64.8:d=0.2:alpha=1,fade=out:st=68.4:d=0.4:alpha=1[outro]"
set -- -i "$in" -loop 1 -framerate 60 -i resources/icon_player.iconset/icon_512x512@2x.png
if [ -n "${CARDS:-}" ]; then
    set -- "$@" -loop 1 -framerate 60 -i "$CARDS/card_tuning.png" -loop 1 -framerate 60 -i "$CARDS/card_tempo.png"
    graph="$graph;
[2:v]$yuv,fade=in:st=34.56:d=0.2:alpha=1,fade=out:st=37.6:d=0.2:alpha=1[tuning];
[3:v]$yuv,fade=in:st=38.16:d=0.2:alpha=1,fade=out:st=41.2:d=0.2:alpha=1[tempo];
[0:v][tuning]overlay=900:575:shortest=1:enable='between(t,34.56,37.8)'[c1];
[c1][tempo]overlay=1036:440:shortest=1:enable='between(t,38.16,41.4)'[cards]"
    last=cards
else
    last=0:v
fi
# Each caption gets a lip under its letters, as the icon's arrow has: the letters pushed straight down by 0.05
# of the font size, in their own colour at 60 % (the icon's 80 % is too faint under white). libass has no
# extrusion, so the lip is a stack of hard shadows half a pixel apart, each in a layer of its own: lines in
# one layer push each other down the frame.
ass=$(mktemp -t chocolate-chip-captions)
trap 'rm -f "$ass"' EXIT
python3 - docs/scenarios/chocolate-chip.ass > "$ass" <<'EOF'
import math, re, sys
DEPTH, STEP, SHADE = 0.05, 0.5, 0.6
def lip(bgr):
    return "".join(f"{round(int(bgr[i:i + 2], 16) * SHADE):02X}" for i in (0, 2, 4))
sizes = {}
for line in open(sys.argv[1]):
    line = line.rstrip("\n")
    print(line)
    if line.startswith("Style:"):
        name, _, size = line[6:].strip().split(",")[:3]
        sizes[name] = float(size)
    if not line.startswith("Dialogue:"):
        continue
    fields = line.split(",", 9)
    used = [sizes[fields[3]]] + [float(size) for size in re.findall(r"\\fs(\d+)", fields[9])]
    steps = math.ceil(DEPTH * max(used) / STEP)
    for layer in range(1, steps + 1):  # the deepest first, under the others
        depth = lambda size: f"\\yshad{DEPTH * size * (steps + 1 - layer) / steps:.2f}"
        text = re.sub(r"\\c&H([0-9A-F]{6})&", lambda m: m.group(0) + f"\\4c&H{lip(m.group(1))}&", fields[9])
        text = re.sub(r"\\fs(\d+)", lambda m: m.group(0) + depth(float(m.group(1))), text)
        first = text.index("}") + 1
        face = f"{{\\bord0\\blur0\\xshad0{depth(used[0])}\\4a&H00&\\4c&H{lip('FFFFFF')}&}}"
        print(",".join([f"Dialogue: {layer}"] + fields[1:9] + [text[:first] + face + text[first:]]))
EOF
# The captions go over the cards, and the icon over the captions, so that no caption's halo dims it.
# The captions are drawn on a clear layer, not on the render: ffmpeg 6 draws them with the BT.601 matrix too.
graph="$graph;
color=black@0:s=3840x2160:r=60,format=gbrap,ass=$ass:alpha=1,unpremultiply=inplace=1,$yuv[captions];
[$last][captions]overlay=shortest=1[t];
[t][intro]overlay=1413:157:shortest=1:enable='between(t,0.36,5.4)'[t1];
[t1][outro]overlay=1413:157:shortest=1:enable='between(t,64.8,68.8)'[titled]"
if [ "$mode" = preview ]; then
    graph="$graph;[titled]scale=1280:720,fps=30[v]"
    set -- "$@" -filter_complex "$graph" -map "[v]" -map 0:a -c:v h264_videotoolbox -b:v 6M
else
    set -- "$@" -filter_complex "$graph" -map "[titled]" -map 0:a -c:v libsvtav1 -crf 18
fi
"$ffmpeg" -v error -y "$@" -c:a copy "$out"
