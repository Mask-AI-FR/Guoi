#!/usr/bin/env bash
# Makes the Arch package of the finished app. Runs on Arch, or in its official
# image `archlinux/archlinux:base-devel`:
#   packaging/arch/pack.sh <folder of the finished app> <version> <where the package goes>
set -euo pipefail
export GUOI_APP GUOI_VERSION=$2 PKGDEST
# Otherwise the name and address from the settings of whoever packs it go inside.
export PACKAGER="Mask AI <https://github.com/Mask-AI-FR/Guoi/issues>"
GUOI_APP=$(realpath "$1")
PKGDEST=$(realpath "$3")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp "$(dirname "$(realpath "$0")")/PKGBUILD" "$work/"

# makepkg refuses to work as root, and in the image one is root.
if [ "$(id -u)" = 0 ]; then
    chown -R nobody "$work"
    PKGDEST=$work/made
    install -d -o nobody "$PKGDEST"
    (cd "$work" && setpriv --reuid=nobody --clear-groups env HOME="$work" makepkg --nodeps)
    install -m644 -t "$(realpath "$3")" "$PKGDEST"/*.pkg.tar.zst
else
    (cd "$work" && makepkg --nodeps)
fi
