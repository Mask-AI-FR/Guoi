#!/usr/bin/env bash
# Installs a package of Guoi in a clean system, as somebody who downloaded it
# would, and starts it there: on a screen that is not there, drawn by the
# processor. Changes the system it runs in, so it is for the official images of
# Debian and Arch only:
#   packaging/try.sh <guoi_1.2.3_amd64.deb | guoi-1.2.3-1-x86_64.pkg.tar.zst>
set -euo pipefail
package=$(realpath "$1")
case $package in
    *.deb)
        apt-get update -qq
        apt-get install -qq --yes --no-install-recommends "$package" xvfb xauth ;;
    *.pkg.tar.zst)
        pacman -Syu --noconfirm --noprogressbar xorg-server-xvfb xorg-xauth vulkan-swrast
        pacman -U --noconfirm --noprogressbar "$package" ;;
    *) echo "neither a Debian nor an Arch package: $package"; exit 1 ;;
esac

if ldd /usr/bin/guoi | grep "not found"; then exit 1; fi

# As a normal user. The line it waits for comes once the first picture was
# drawn; then the app is asked to end.
useradd --create-home visitor
log=$(mktemp)
setpriv --reuid=visitor --regid=visitor --init-groups env HOME=/home/visitor \
    timeout --signal=TERM --kill-after=10 20 \
    xvfb-run --auto-servernum --server-args='-screen 0 1280x800x24' \
    guoi /usr/share/guoi/languages > "$log" 2>&1 || true
cat "$log"
grep -q 'Startup:' "$log"
echo "installed and started: $(basename "$package")"
