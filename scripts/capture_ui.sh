#!/usr/bin/env bash
set -euo pipefail
ART="$1"
mkdir -p "$ART"

WINEDEBUG=-all WINEARCH=win64 WINEPREFIX=/home/antigravity/.wine_starhide xvfb-run -a -s "-screen 0 1240x820x24" bash -c '
  # First test CLI commands live under Wine!
  wine /home/antigravity/StarHide/dist/StarHide-2.1.0/spoofctl.exe --no-color status
  wine /home/antigravity/StarHide/dist/StarHide-2.1.0/spoofctl.exe --no-color perm backup
  wine /home/antigravity/StarHide/dist/StarHide-2.1.0/spoofctl.exe --no-color perm apply-device apple-macbook-pro-16-1 --randomize
  wine /home/antigravity/StarHide/dist/StarHide-2.1.0/spoofctl.exe --no-color perm status

  # Now launch the Modern Dark StarHide GUI
  wine /home/antigravity/StarHide/dist/StarHide-2.1.0/StarHide.exe &
  WPID=$!
  WID=""
  for i in $(seq 1 50); do
    WID=$(xdotool search --name "StarHide" 2>/dev/null | head -n 1)
    [ -n "$WID" ] && break
    sleep 0.4
  done
  if [ -n "$WID" ]; then
    xdotool windowmove "$WID" 10 10
    sleep 1.2
    # 1. Overview Dashboard
    scrot -o "'"$ART"'/starhide_v21_overview.png"

    # 2. Click Sidebar: Device Spoofing (84 OEMs) -> y=88 + 2*44 + 21 = 197
    xdotool mousemove --window "$WID" 110 197 click 1
    sleep 0.9
    # Select first visible device row
    xdotool mousemove --window "$WID" 420 152 click 1
    sleep 0.8
    scrot -o "'"$ART"'/starhide_v21_device.png"

    # 3. Click Sidebar: Permanent Changes -> y=88 + 4*44 + 21 = 285
    xdotool mousemove --window "$WID" 110 285 click 1
    sleep 0.9
    scrot -o "'"$ART"'/starhide_v21_perm.png"

    # 4. Click Sidebar: System & Live Probe -> y=88 + 5*44 + 21 = 329
    xdotool mousemove --window "$WID" 110 329 click 1
    sleep 0.8
    # Click "Run Live Identity Probe" button (x=252+485+150=887, y=236)
    xdotool mousemove --window "$WID" 887 236 click 1
    sleep 2.2
    scrot -o "'"$ART"'/starhide_v21_probe.png"
  fi
  kill $WPID 2>/dev/null || true
'

python3 -c '
from PIL import Image, ImageChops
import glob, sys
art = sys.argv[1]
for p in sorted(glob.glob(art + "/starhide_v21_*.png")):
    im = Image.open(p).convert("RGB")
    bg = Image.new("RGB", im.size, (0, 0, 0))
    diff = ImageChops.difference(im, bg)
    bbox = diff.getbbox()
    if bbox:
        im.crop(bbox).save(p)
        print("Cropped", p, bbox)
' "$ART"
