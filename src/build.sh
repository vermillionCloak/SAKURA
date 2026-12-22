#!/bin/sh
# Usage: DRIFTOS=/path/to/DriftOS ./build.sh      needs gcc-arm-linux-gnueabi (Debian/Ubuntu) and a DriftOS checkout
set -e; D=${DRIFTOS:-../DriftOS}; I="-isystem $D/third_party/clap/include -I$D/sdk/sp16-clap/include"
W="-std=c11 -D_DEFAULT_SOURCE -O3 -fPIC -shared -fvisibility=hidden -Wall -Wextra -Wno-misleading-indentation -ffp-contract=off -fno-math-errno -U_FORTIFY_SOURCE -U_TIME_BITS -U_FILE_OFFSET_BITS -fno-stack-protector -Wl,--version-script=$D/sdk/sp16-clap/clap-entry.map -Wl,--no-undefined"
arm-linux-gnueabi-gcc -march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp -mthumb -funsafe-math-optimizations $W -static-libgcc -Wl,--as-needed -Wl,--hash-style=both -s $I sakura.c hazecore.c -o SAKURA.clap -lm
sh $D/sdk/sp16-clap/check-plugin.sh SAKURA.clap --unit
[ "$1" = desktop ] && mkdir -p desktop && gcc $W $I sakura.c hazecore.c -o desktop/SAKURA.clap -lm && sh $D/sdk/sp16-clap/check-plugin.sh desktop/SAKURA.clap || true
