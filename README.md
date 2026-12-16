# Canon PIXMA MP250 pe macOS (Apple Silicon), fără driver

Imprimanta multifuncțională **Canon PIXMA MP250** (USB) nu mai are driver Canon pentru macOS
pe Apple Silicon. Proiectul acesta o face să meargă nativ (arm64), fără driver CUPS de tip PPD
(care e *deprecated*):

| Funcție | Cum | Unde apare în macOS |
|---|---|---|
| **Printare** | `mp250-app`: o „printer application” [PAPPL](https://www.msweet.org/pappl/) care randează cu [Gutenprint](https://gimp-print.sourceforge.io/) și vorbește USB direct | coadă IPP Everywhere / AirPrint |
| **Scanare** | [AirSane](https://github.com/SimulPiscator/AirSane) peste backend-ul SANE `pixma` | butonul de scanare din Setări, Captură imagine, Previzualizare |
| **Nivel cerneală** | `mp250-app` citește starea Canon (BSCC/IVEC) de pe USB | Setări › Imprimante și scanere › Supply Levels |

Imprimanta și scanerul apar ca **un singur dispozitiv** în Setări. Ambele servicii rulează ca
LaunchAgent al utilizatorului, ascultă doar local (localhost) și nu pun nimic în bara de meniu.

Testat pe macOS 27.3, Apple Silicon.

## Instalare

Cerințe: [Homebrew](https://brew.sh), imprimanta conectată pe USB.

```bash
brew install sane-backends libusb libpng jpeg-turbo openssl@3
```

1. **Gutenprint** (biblioteca de randare, în `/Library/Printers/Gutenprint` — singurul pas cu sudo):
   ```bash
   sudo bash install-mp250.sh
   ```
2. **Aplicația de printare** (`mp250-app`):
   ```bash
   bash pappl-app/install-pappl-app.sh
   ```
3. **Scanerul** (AirSane):
   ```bash
   bash scan/airsane/install-airsane.sh
   ```
4. **Unirea imprimantei cu scanerul** + Supply Levels în Setări:
   ```bash
   bash mfp/link-scanner.sh
   ```

Binarele `pappl-app/mp250-app`, `scan/airsane/airsaned` și Gutenprint din `stage/` sunt deja
compilate pentru arm64.

Dezinstalare: `pappl-app/uninstall-pappl-app.sh`, `scan/airsane/uninstall-airsane.sh`,
apoi `sudo rm -rf /Library/Printers/Gutenprint`.

## Compilare din surse

- **Gutenprint 5.3.5** (`gutenprint-5.3.5.tar.xz`):
  `./configure --prefix=/Library/Printers/Gutenprint --disable-static --disable-samples --disable-test --without-doc --disable-nls --disable-libgutenprintui2 --without-gimp2 --disable-translated-cups-ppds --disable-cups-ppds`
  apoi `make CPPFLAGS=-D_DARWIN_C_SOURCE`.
- **PAPPL 1.4.13** (`pappl-app/pappl-1.4.13.tar.gz`): dezarhivează în `pappl-app/`, aplică
  `patches/pappl-*.patch`, `./configure --disable-shared`, scoate `-arch x86_64` din `Makedefs`, `make`.
  Apoi `pappl-app/build.sh`.
- **AirSane 0.4.16** (`scan/airsane/airsane-0.4.16.tar.gz`): aplică `patches/airsane-uuid-option.patch`,
  compilează cu CMake.

## Patch-uri

| Patch | Ce face |
|---|---|
| `pappl-dnssd-scan.patch` | `Scan=T` în anunțul Bonjour (variabila `PAPPL_DNSSD_SCAN`), ca macOS să știe că e multifuncțională |
| `pappl-no-status-ui.patch` | fără iconiță în bara de meniu (variabila `PAPPL_NO_STATUS_UI`) |
| `pappl-marker-color-multiple.patch` | repară culoarea cartușului tricolor (PAPPL raporta `unknown`) |
| `airsane-uuid-option.patch` | opțiunea `uuid` în `options.conf`, ca scanerul să aibă UUID-ul imprimantei |

## Detalii tehnice

- **Printare:** Gutenprint (`bjc-MP250-series`) cu `JobMode=Job`. Fără el, imprimanta nu primește
  `StartJob` IVEC și ignoră datele.
- **Cerneală:** câmpurile `CIR` (nivel 100/70/40/10/0 sau necunoscut) și `CTK` (alerte LOW/LLOW/EMP/SETZ)
  din răspunsul `GetStatusResponse` (decodate după tabelele driverului Canon cnijfilter, seria MP240).
  `tools/canon-status` le citește direct de pe USB (doar citire). macOS primește nivelurile la fiecare printare.
- **Unire în Setări:** același UUID pentru imprimantă și scaner, coadă adăugată prin `dnssd://…?uuid=`
  și cheile `APAirPrint`, `PrinterUUID`, `APScannerUUID`, `APScannerModulePath` în PPD-ul cozii.
- Jurnalul complet al dezvoltării: [`NOTES.txt`](NOTES.txt).

## Licențe

Proiectul conține și redistribuie componente open-source, fiecare sub licența ei:
Gutenprint (GPL-2.0-or-later), PAPPL (Apache-2.0), AirSane (GPL-3.0). Sursele lor sunt incluse ca arhive.
SANE (`sane-backends`) se instalează separat, din Homebrew.
Codul propriu (`mp250-app.c`, scripturile, patch-urile) e distribuit sub **GPL-3.0-or-later** (vezi `LICENSE`):
`mp250-app` combină Gutenprint (GPL) cu PAPPL (Apache-2.0), iar combinația e compatibilă doar cu GPL-3.
Proiect neoficial, fără legătură cu Canon.
