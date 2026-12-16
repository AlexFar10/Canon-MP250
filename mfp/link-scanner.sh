#!/bin/bash
# Uneste imprimanta (mp250-app) si scanerul (AirSane) intr-un singur dispozitiv in
# Setari > Imprimante si scanere, cu Supply Levels si butonul de scanare.
# Ruleaza FARA sudo, dupa install-pappl-app.sh si install-airsane.sh.
#
# 1. citeste UUID-ul imprimantei din mp250-app
# 2. da scanerului AirSane acelasi UUID (options.conf) si reporneste AirSane
# 3. reface coada macOS prin Bonjour (dnssd://...?uuid=...)
# 4. adauga in PPD-ul cozii cheile AirPrint + AirScan (lpadmin afiseaza un
#    avertisment "deprecated" - e doar cosmetic, nu exista niciun filtru/driver)
set -e
Q=Canon_MP250_IPP
AS="$HOME/Library/Application Support/airsane"

UUID="$(ipptool -T 10 -tv ipp://localhost:8631/ipp/print/MP250 get-printer-attributes.test 2>/dev/null \
        | awk -F'urn:uuid:' '/printer-uuid/{print $2; exit}')"
[ -n "$UUID" ] || { echo "Nu pot citi UUID-ul din mp250-app (ruleaza?)"; exit 1; }
UP="$(echo "$UUID" | tr a-f A-F)"
echo "UUID imprimanta: $UUID"

# 2. AirSane: acelasi UUID pentru scaner
if [ -f "$AS/options.conf" ]; then
  sed -i '' '/^# Canon MP250: UUID/,/^uuid /d' "$AS/options.conf"
  printf '# Canon MP250: UUID egal cu al imprimantei (generat de link-scanner.sh)\ndevice pixma:04A9173A.*\nuuid %s\n' "$UUID" >> "$AS/options.conf"
  launchctl kickstart -k gui/$(id -u)/local.airsaned || true
fi

# 3. coada macOS prin Bonjour
DESC="Canon MP250 (fara driver, IPP)"
lpadmin -x "$Q" 2>/dev/null || true
lpadmin -p "$Q" -E -v "dnssd://MP250._ipp._tcp.local./?uuid=$UUID" -m everywhere -D "$DESC" -L "USB, Mac"

# 4. chei AirPrint + AirScan in PPD
TMP="$(mktemp -d)"
cp "/etc/cups/ppd/$Q.ppd" "$TMP/orig.ppd"
awk -v u="$UUID" -v U="$UP" '{print} /^\*NickName:/ && !d {
  print "*APAirPrint: True"; print "*APAirPrintVersion: 1.2"; print "*PrinterUUID: \"" u "\"";
  print "*APICADriver: True"; print "*APScannerUUID: \"" U "\"";
  print "*APScannerModulePath: \"/System/Library/Image Capture/Devices/AirScanScanner.app\""; d=1}' \
  "$TMP/orig.ppd" > "$TMP/mfp.ppd"
lpadmin -p "$Q" -P "$TMP/mfp.ppd"
rm -rf "$TMP"

# intrarea separata a scanerului (daca a fost adaugata din Setari) nu mai e necesara
lpstat -v 2>/dev/null | grep -q '^device for CANON_Canon_PIXMA_MP250:' && lpadmin -x CANON_Canon_PIXMA_MP250 || true
echo "Gata. Inchide si redeschide Setari > Imprimante si scanere."
