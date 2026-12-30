#!/usr/bin/env bash
# Makes the package for Debian 13 and newer, and Ubuntu 24.04 and newer. Nothing
# is compiled here: it packs the finished app, so the package holds exactly what
# was tested.
#   packaging/debian/pack.sh <folder of the finished app> <version> <where the package goes>
set -euo pipefail
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
chmod 755 "$work"
mkdir -p "$work/DEBIAN" "$work/usr/share/doc/guoi"
cp -a "$1/." "$work/usr/"
cat "$1/share/guoi/LICENSE" "$1/share/guoi/NOTICE" > "$work/usr/share/doc/guoi/copyright"
sed "s/@VERSION@/$2/; s/@SIZE@/$(du -sk "$work/usr" | cut -f1)/" "$(dirname "$(realpath "$0")")/control" > "$work/DEBIAN/control"
dpkg-deb --root-owner-group -Zxz --build "$work" "$3/guoi_$2_amd64.deb"
