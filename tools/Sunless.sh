#!/bin/sh
set -eu
root=$(dirname -- "$0")
chmod u+x "$root/Sunless" "$root/linux/ld-musl-x86_64.so.1" "$root/linux/sunless-linux"
exec "$root/Sunless" "$@"
