#!/bin/bash
# Instaleaza aplicatia Canon MP250 (PAPPL + Gutenprint, fara driver CUPS). Ruleaza FARA sudo:  bash install-pappl-app.sh
# Necesita: Gutenprint in /Library/Printers/Gutenprint (vezi ../install-mp250.sh) si Homebrew: openssl@3 libpng jpeg-turbo libusb
set -e
D="$(cd "$(dirname "$0")" && pwd)"
A="$HOME/Library/Application Support/mp250-app"
P="$HOME/Library/LaunchAgents/local.canon-mp250-app.plist"
mkdir -p "$A/spool" "$HOME/Library/LaunchAgents"
launchctl bootout gui/$(id -u)/local.canon-mp250-app 2>/dev/null || true
install -m 755 "$D/mp250-app" "$A/mp250-app"
sed "s#/Users/[^/]*/#$HOME/#g" "$D/local.canon-mp250-app.plist" > "$P"
launchctl bootstrap gui/$(id -u) "$P"
sleep 4
# Daca nu exista inca imprimanta in aplicatie, o adaugam pe USB
"$A/mp250-app" printers 2>/dev/null | grep -qx MP250 || "$A/mp250-app" add -d MP250 -v "$("$A/mp250-app" devices | grep -m1 'usb://Canon/MP250')" -m canon-mp250
lpadmin -p Canon_MP250_IPP -E -v ipp://localhost:8631/ipp/print/MP250 -m everywhere -D "Canon MP250 (fara driver, IPP)"
lpstat -p Canon_MP250_IPP
echo "Gata. Interfata web: http://localhost:8631"
