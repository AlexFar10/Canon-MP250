#!/bin/bash
# Compileaza mp250-app (arm64). Necesita PAPPL construit in ../pappl-1.4.13 si Gutenprint instalat in /Library/Printers/Gutenprint
cd "$(dirname "$0")"
P="$PWD/../pappl-1.4.13"; GP=/Library/Printers/Gutenprint
clang -arch arm64 -O2 -Wall -I$P -I$GP/include -D_DARWIN_C_SOURCE mp250-app.c -o mp250-app $P/pappl/libpappl.a -L$GP/lib -lgutenprint -lcups -L/opt/homebrew/opt/openssl@3/lib -lssl -lcrypto -L/opt/homebrew/lib -lpng -ljpeg -lusb-1.0 -lz -lpam -lpthread -lm -framework AppKit -framework CoreFoundation -framework SystemConfiguration -framework Security -framework IOKit
