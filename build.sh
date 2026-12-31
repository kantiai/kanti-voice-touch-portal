#!/bin/sh
# Builds the program for Windows, Mac and Linux with zig 0.14, then KantiVoice.tpp. Needs zig, python3 and zip.
set -eu
cd "$(dirname "$0")"; rm -rf build; mkdir -p build/KantiVoice; Z="${ZIG:-zig}"; O=build/KantiVoice
cc() { "$Z" cc -target "$1" -O2 -s -DNDEBUG -DKANTI_STATIC -D_GNU_SOURCE -ffp-contract=off -Wall '-DKT_WEIGHTS="kt_weights.h"' -Inative -Iengine src/plugin.c native/kanti_lib.c engine/kt.c engine/g2p.c -o "$2" $3; }
cc x86_64-windows-gnu $O/kanti-voice.exe "-lws2_32 -lwinmm -Wl,--subsystem,windows"
cc x86_64-linux-musl $O/kanti-voice-linux -lm
cc aarch64-macos.11.0 build/arm ""; cc x86_64-macos.11.0 build/intel ""
python3 - build/arm build/intel $O/kanti-voice-mac <<'P'
# Both Mac programs in one file, the way Apple's lipo does it.
import struct, sys
parts = [open(f, "rb").read() for f in sys.argv[1:3]]
at, head, body = 1 << 14, struct.pack(">II", 0xCAFEBABE, 2), b""
for cpu, sub, d in ((0x0100000C, 0, parts[0]), (0x01000007, 3, parts[1])):
    head += struct.pack(">5I", cpu, sub, at + len(body), len(d), 14)
    body += d + bytes(-len(d) % (1 << 14))
open(sys.argv[3], "wb").write(head.ljust(at, b"\0") + body)
P
cp entry.tp icon.png LICENSE NOTICE CMUDICT-LICENSE $O; chmod +x $O/kanti-voice*
(cd build; zip -qr KantiVoice-1.0.1.tpp KantiVoice); ls -l build/*.tpp $O
