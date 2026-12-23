#!/bin/sh
# Install the example plugin with cufetchpm and run its module, against an installed customfetch.
# It keeps everything in a temporary folder, so the user's config and plugins aren't touched.
#
# Usage: check_plugin_install.sh <prefix>      e.g. check_plugin_install.sh /usr
#
# For a customfetch of another architecture, set CXX to its compiler and EMULATOR to what runs it, e.g. qemu-arm.

set -eu

PREFIX_DIR=$(cd "${1:?usage: $0 <prefix>}" && pwd)
cd "$(dirname "$0")/.."

TMP=$(mktemp -d)
trap 'rm -rf "${TMP:?}"' EXIT
export XDG_CONFIG_HOME="$TMP/config" XDG_CACHE_HOME="$TMP/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$TMP/repo"

# The flags docs/build-plugin.md gives for each system
LIB=mod_library.so
LDFLAGS=
case "$(uname -o 2>/dev/null || uname -s)" in
    Darwin)
        LIB=mod_library.dylib
        LDFLAGS="-undefined dynamic_lookup"
        ;;
    Android) LDFLAGS="-L$PREFIX_DIR/lib -lcufetch" ;;
esac

cp examples/mod_library.cc "$TMP/repo"
cat > "$TMP/repo/cufetchpm.toml" << TOML
[repository]
name = "example"
url  = "$TMP/repo"

[mod-library]
description = "The example plugin"
prefixes    = ["modification"]
platforms   = ["all"]
output-dir  = "build"
build-steps = [
    "mkdir -p build",
    "${CXX:-c++} -std=c++20 -shared -fPIC -I$PREFIX_DIR/include -I$PREFIX_DIR/include/libcufetch mod_library.cc $LDFLAGS -o build/$LIB",
]
TOML

git -C "$TMP/repo" init -q
git -C "$TMP/repo" add .
git -C "$TMP/repo" -c user.name=test -c user.email=test@localhost -c commit.gpgsign=false commit -qm test

${EMULATOR:-} "$PREFIX_DIR/bin/cufetchpm" install --yes "$TMP/repo"
${EMULATOR:-} "$PREFIX_DIR/bin/cufetchpm" list --verbose

# Debug builds print their [DEBUG] lines to stdout too
${EMULATOR:-} "$PREFIX_DIR/bin/customfetch" --debug=false -n -N -O wrap-lines=true -m '$<modification.test>' > "$TMP/output"
cat "$TMP/output"
grep -q 'Hello!' "$TMP/output"

${EMULATOR:-} "$PREFIX_DIR/bin/cufetchpm" uninstall example
