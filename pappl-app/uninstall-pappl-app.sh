#!/bin/bash
# Dezinstaleaza aplicatia (nu atinge Gutenprint din /Library/Printers/Gutenprint)
launchctl bootout gui/$(id -u)/local.canon-mp250-app 2>/dev/null || true
rm -f "$HOME/Library/LaunchAgents/local.canon-mp250-app.plist"
lpadmin -x Canon_MP250_IPP 2>/dev/null || true
echo "Aplicatia oprita. Fisierele raman in ~/Library/Application Support/mp250-app (sterge-le manual daca vrei)."
