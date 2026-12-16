#!/bin/bash
# Scaneaza de pe Canon MP250 (SANE/pixma, arm64) si salveaza pe Desktop.
# Utilizare: scan-mp250.sh [rezolutie: 75|150|300|600] [mod: Color|Gray|Lineart] [format: pdf|png|jpg]
# Exemplu:   scan-mp250.sh 300 Color pdf
set -e
RES="${1:-300}"; MODE="${2:-Color}"; FMT="${3:-pdf}"
DEV="$(/opt/homebrew/bin/scanimage -f '%d%n' | grep -m1 '^pixma:04A9173A')"
[ -n "$DEV" ] || { echo "Scanerul MP250 nu a fost gasit (e pornit si conectat?)"; exit 1; }
OUT="$HOME/Desktop/Scan-$(date +%Y%m%d-%H%M%S)"
TMP="$(mktemp -d)"
echo "Scanez la ${RES} dpi, ${MODE}..."
/opt/homebrew/bin/scanimage -d "$DEV" --resolution "$RES" --mode "$MODE" --format=png -o "$TMP/scan.png"
case "$FMT" in
  png) mv "$TMP/scan.png" "$OUT.png"; F="$OUT.png" ;;
  jpg) sips -s format jpeg -s formatOptions 90 "$TMP/scan.png" --out "$OUT.jpg" >/dev/null; F="$OUT.jpg" ;;
  *)   sips -s format pdf "$TMP/scan.png" --out "$OUT.pdf" >/dev/null; F="$OUT.pdf" ;;
esac
rm -rf "$TMP"
echo "Salvat: $F"
open -R "$F"
