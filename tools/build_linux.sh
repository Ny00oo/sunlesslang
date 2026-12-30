#!/bin/sh
set -eu
# Alpine x86_64 with build-base, libx11-dev and openssl-dev
make -B -j3 CFLAGS=-O2 sunless-linux
gcc -static -s -Os -std=c17 -Wall -Wextra -Werror tools/linux_entry.c -o Sunless
mkdir -p linux
cp sunless-linux linux/
strip linux/sunless-linux
cp -L /lib/ld-musl-x86_64.so.1 /usr/lib/libX11.so.6 /usr/lib/libcrypto.so.3 /usr/lib/libxcb.so.1 /usr/lib/libXau.so.6 /usr/lib/libXdmcp.so.6 /usr/lib/libbsd.so.0 /usr/lib/libmd.so.0 linux/
