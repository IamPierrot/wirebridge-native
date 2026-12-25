#!/bin/sh
set -eu

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure

version=$(pkg-config --modversion ./build/wirebridge.pc)
if [ "${GITHUB_REF_TYPE:-}" = tag ] && [ "$GITHUB_REF_NAME" != "v$version" ]; then
    echo "Tag $GITHUB_REF_NAME does not match CMake version v$version" >&2
    exit 1
fi
abi=$(pkg-config --modversion wireshark | cut -d. -f1,2)
next="${abi%.*}.$((${abi#*.} + 1))"
mkdir -p build/dist
case "$1" in
    debian)
        root="$PWD/build/deb"
        DESTDIR="$root" cmake --install build --strip
        mkdir -p "$root/DEBIAN"
        cat > "$root/DEBIAN/control" <<EOF
Package: wirebridge
Version: $version-1
Architecture: amd64
Maintainer: WireBridge <IamPierrot@users.noreply.github.com>
Depends: libwireshark-dev (>= $abi), libwireshark-dev (<< $next), pkgconf
Description: WireBridge shared runtime and development headers for Wireshark $abi
EOF
        dpkg-deb --root-owner-group --build "$root" "build/dist/wirebridge_${version}-1_debian13-ws${abi}_amd64.deb"
        ;;
    arch)
        export version abi next
        cp packaging/PKGBUILD build/
        cd build
        PKGDEST="$PWD/dist" makepkg --clean --force --noconfirm
        ;;
    *) echo 'Usage: packaging/build.sh debian|arch' >&2; exit 2 ;;
esac
