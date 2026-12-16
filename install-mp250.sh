#!/bin/bash
# Instaleaza Gutenprint (biblioteca folosita de mp250-app). Ruleaza cu: sudo bash install-mp250.sh
set -e
D="$(cd "$(dirname "$0")" && pwd)"
[ "$(id -u)" = 0 ] || { echo "Ruleaza cu sudo"; exit 1; }
rm -rf /usr/local/gutenprint /Library/Printers/Gutenprint
mkdir -p /Library/Printers/Gutenprint/PPDs
cp -R "$D/stage/Library/Printers/Gutenprint/." /Library/Printers/Gutenprint/
install -m 755 "$D/stage/usr/libexec/cups/filter/rastertogutenprint.5.3" /Library/Printers/Gutenprint/rastertogutenprint.5.3
gunzip -c "$D/ppd/stp-bjc-MP250-series.5.3.ppd.gz" \
 | sed 's#"application/vnd.cups-raster 100 rastertogutenprint.5.3"#"application/vnd.cups-raster 100 /Library/Printers/Gutenprint/rastertogutenprint.5.3"#' \
 > /Library/Printers/Gutenprint/PPDs/Canon-MP250.ppd
chown -R root:wheel /Library/Printers/Gutenprint
chmod -R go-w /Library/Printers/Gutenprint
# Coada CUPS veche (driver PPD, "deprecated") - doar cu: sudo bash install-mp250.sh --cups-queue
[ "$1" = "--cups-queue" ] || { echo "Gutenprint instalat in /Library/Printers/Gutenprint."; exit 0; }
lpadmin -x Canon_MP250 2>/dev/null || true
URI="$(lpinfo -v | awk '/usb:\/\/Canon\/MP250/{print $2; exit}')"; [ -n "$URI" ] || { echo 'Imprimanta nu e conectata pe USB'; exit 1; }
lpadmin -p Canon_MP250 -E -v "$URI" -P /Library/Printers/Gutenprint/PPDs/Canon-MP250.ppd -D "Canon MP250 (Gutenprint)"
lpstat -p Canon_MP250
