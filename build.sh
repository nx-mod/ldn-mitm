#!/bin/bash
# Builds ldn-mitm (DefenderOfHyrule fork) in the DOH layout: ldn_mitm
# sysmodule + ldnmitm_config .nro + config overlay. Invoked by build.bat in
# this same folder (and usable standalone from msys2):
#   bash build.sh [target] [jobs] [--dryrun]
#     target  all (default, also packs SD layout into out/sd/) | dist | clean
#
# The root Makefile here already builds every component and assembles
# out/sd/ with the correct SD-relative layout (title dir 4200000000000010,
# boot2.flag, config .nro, overlay .ovl) -- `dist` below just zips that.
#
# NOTE: ported from switch-cfw/ldn-mitm (nx-mod). This upstream fork still
# vendors nested Atmosphere-libs/ and libtesla/ submodules per its own
# .gitmodules, but those are never flat-cloned or kept in sync here -- all
# three Makefiles were repointed at the flat siblings ../atmosphere-libs and
# ../tesla-lib, matching every other project in switch-cfw.

source /etc/profile.d/devkit-env.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR" || exit 1

# Point at the flat-cloned libnx fork, not devkitPro's stock system libnx --
# the latter is stale and lacks API additions this repo's projects rely on
# (e.g. NacpStruct::lang_data). Matches the root Makefile's own override.
export LIBNX="$SCRIPT_DIR/../libnx/nx"

TARGET="${1:-all}"
JOBS="${2:-2}"
DRYRUN=""
[ "${3}" = "--dryrun" ] && DRYRUN="-n"

echo "DEVKITPRO=$DEVKITPRO"
echo "Target=$TARGET Jobs=$JOBS DryRun=${DRYRUN:-no} CWD=$(pwd)"

if [ "$TARGET" = "clean" ]; then
    make clean
    exit $?
fi

MAKE_TARGET="$TARGET"
[ "$TARGET" = "dist" ] && MAKE_TARGET="all"

make $DRYRUN -j"$JOBS" "$MAKE_TARGET"
STATUS=$?

if [ $STATUS -eq 0 ] && [ -z "$DRYRUN" ]; then
    echo "== Build ok. Output in out/sd/ =="
    find out/sd -type f 2>/dev/null

    if [ "$TARGET" = "dist" ] && [ -d out/sd ]; then
        ZIPS_DIR="$SCRIPT_DIR/../_ZIPS_"
        SDCARD_DIR="$SCRIPT_DIR/../_SDCARD_/ldn-mitm-doh"
        mkdir -p "$ZIPS_DIR"
        rm -rf "$SDCARD_DIR"
        mkdir -p "$SDCARD_DIR"
        cp -r out/sd/* "$SDCARD_DIR/"
        (cd out/sd && zip -rq "$ZIPS_DIR/ldn-mitm-doh-release.zip" ./*)
        echo "== Packaged: $ZIPS_DIR/ldn-mitm-doh-release.zip =="
        echo "== Extracted: $SDCARD_DIR =="
    fi
fi

exit $STATUS