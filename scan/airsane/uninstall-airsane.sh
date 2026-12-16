#!/bin/bash
launchctl bootout gui/$(id -u)/local.airsaned 2>/dev/null || true
rm -f "$HOME/Library/LaunchAgents/local.airsaned.plist"
echo "AirSane oprit. Fisierele raman in ~/Library/Application Support/airsane."
