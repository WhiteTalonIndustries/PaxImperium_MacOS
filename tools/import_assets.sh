#!/usr/bin/env bash
# Import your own copy of Pax Imperia: Eminent Domain (GOG) into the port's data folder.
#
#   tools/import_assets.sh --gog <dir> [--mp3 <dir>] [--avi <dir>] [--upscale N] [--dest <dir>]
#
#   --gog      the game folder: either extracted GOG "app" dir (has Image/, Data/, Sound/)
#              or the GOG installer setup_pax_imperia_*.exe (needs innoextract)
#   --mp3      folder with the GOG soundtrack MP3s ("01-Eminent Domain.mp3" ...).
#              Track NN.mp3 replaces CD audio track NN+1. Without it, MUSIC/*.ogg are used.
#   --avi      folder with the GOG 24-bit AVI movies (_MOVIES_AVI). Without it, _Movie/*.smk are used.
#   --upscale  movie upscale factor (default 2 → 1280x576). 1 keeps the original size.
#   --dest     output (default ~/Library/Application Support/PaxImperium)
#
# Output:  <dest>/game/{Image,Data,Sound}   original data, unchanged
#          <dest>/media/movies/<Name>.mp4    H.264/AAC, playable by AVFoundation
#          <dest>/media/music/TrackNN.{mp3,m4a}
set -euo pipefail

GOG="" MP3="" AVI="" UPSCALE=2
DEST="$HOME/Library/Application Support/PaxImperium"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --gog) GOG="$2"; shift 2;;
    --mp3) MP3="$2"; shift 2;;
    --avi) AVI="$2"; shift 2;;
    --upscale) UPSCALE="$2"; shift 2;;
    --dest) DEST="$2"; shift 2;;
    -h|--help) sed -n '2,18p' "$0"; exit 0;;
    *) echo "unknown option: $1" >&2; exit 2;;
  esac
done
[[ -n "$GOG" ]] || { echo "--gog is required (see --help)" >&2; exit 2; }
command -v ffmpeg >/dev/null || { echo "ffmpeg not found: brew install ffmpeg" >&2; exit 1; }

if [[ -f "$GOG" ]]; then
  command -v innoextract >/dev/null || { echo "innoextract not found: brew install innoextract" >&2; exit 1; }
  TMP=$(mktemp -d); echo "Extracting installer to $TMP ..."
  innoextract -g -s -d "$TMP" "$GOG"
  GOG="$TMP/app"
fi
[[ -d "$GOG/Image" && -d "$GOG/Data" ]] || { echo "$GOG does not look like the game folder (no Image/ Data/)" >&2; exit 1; }
[[ -z "$AVI" && -d "$GOG/_MOVIES_AVI" ]] && AVI="$GOG/_MOVIES_AVI"

mkdir -p "$DEST/game" "$DEST/media/movies" "$DEST/media/music"
echo "Copying game data → $DEST/game"
rsync -a --delete "$GOG/Image" "$GOG/Data" "$GOG/Sound" "$DEST/game/"

# ---- movies ---------------------------------------------------------------
SCALE_VF="null"
[[ "$UPSCALE" != "1" ]] && SCALE_VF="scale=iw*${UPSCALE}:ih*${UPSCALE}:flags=lanczos"
convert_movie() {  # src dst
  ffmpeg -nostdin -v error -y -i "$1" -vf "$SCALE_VF,format=yuv420p" \
    -c:v libx264 -preset slow -crf 16 -tune animation -c:a aac -b:a 192k -movflags +faststart "$2"
}
shopt -s nullglob nocaseglob
for smk in "$GOG"/_Movie/*.smk; do
  name=$(basename "${smk%.*}"); src="$smk"
  for a in "$AVI"/*.avi; do
    [[ "$(basename "${a%.*}" | tr '[:upper:]' '[:lower:]')" == "$(echo "$name" | tr '[:upper:]' '[:lower:]')" ]] && src="$a"
  done
  out="$DEST/media/movies/$name.mp4"
  if [[ -f "$out" && "$out" -nt "$src" ]]; then echo "  movie $name: up to date"; continue; fi
  echo "  movie $name ← $(basename "$src")"
  convert_movie "$src" "$out"
done

# ---- music ----------------------------------------------------------------
if [[ -n "$MP3" ]]; then
  for f in "$MP3"/[0-9][0-9]-*.mp3; do
    n=$((10#$(basename "$f" | cut -c1-2) + 1))
    cp -f "$f" "$DEST/media/music/$(printf 'Track%02d.mp3' "$n")"
  done
  echo "  music: $(ls "$DEST/media/music"/*.mp3 | wc -l | tr -d ' ') MP3 tracks"
else
  for f in "$GOG"/MUSIC/Track*.ogg; do
    out="$DEST/media/music/$(basename "${f%.*}").m4a"
    [[ -f "$out" ]] || ffmpeg -nostdin -v error -y -i "$f" -c:a aac -b:a 192k "$out"
  done
  echo "  music: converted OGG CD tracks to AAC"
fi
echo "Done. Data folder: $DEST"
