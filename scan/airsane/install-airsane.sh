#!/bin/bash
# Instaleaza AirSane (scanare AirScan pentru Captura imagine / Previzualizare), doar local. Fara sudo.
# Necesita: brew install sane-backends
set -e
D="$(cd "$(dirname "$0")" && pwd)"
A="$HOME/Library/Application Support/airsane"
P="$HOME/Library/LaunchAgents/local.airsaned.plist"
mkdir -p "$A" "$HOME/Library/LaunchAgents"
launchctl bootout gui/$(id -u)/local.airsaned 2>/dev/null || true
install -m 755 "$D/airsaned" "$A/airsaned"
cp "$D"/*.conf "$A/"
sed "s#/Users/[^/]*/#$HOME/#g" "$D/local.airsaned.plist" > "$P"
launchctl bootstrap gui/$(id -u) "$P"
echo "Gata. Scanerul apare in Captura imagine ca 'CANON Canon PIXMA MP250'."
