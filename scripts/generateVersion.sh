#!/bin/sh

# Shit stolen from Hyprland, ts script so gud
set -e

OUT="./include/version.h"
TMP="$(mktemp)"

# The version CMakeLists.txt declares (e.g. v2.0.0-beta2), for when there's no tag to describe
FALLBACK_TAG="v$(sed -n 's/^project(customfetch VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)$(sed -n 's/^set(PROJECT_VERSION_SUFFIX "\(.*\)")/\1/p' CMakeLists.txt)"

# Fallback values if git is missing or not a git repository
# rev-parse rather than testing ./.git, which is a file in worktrees and submodules. It prints a prefix when the
# sources are inside another repository, as in an AUR clone, whose commit isn't ours
IS_GIT_REPO=true
if ! command -v git >/dev/null 2>&1 || ! SUBDIR=$(git rev-parse --show-prefix 2>/dev/null) || [ -n "$SUBDIR" ]; then
    IS_GIT_REPO=false
fi

if [ "$IS_GIT_REPO" = false ]; then
    HASH=${HASH:-"unknown"}
    BRANCH=${BRANCH:-"unknown"}
    MESSAGE=${MESSAGE:-"standalone release"}
    DATE=${DATE:-"unknown"}
    DIRTY=${DIRTY:-"clean"}
    TAG=${TAG:-"$FALLBACK_TAG"}
    COMMITS=${COMMITS:-"0"}
else
    HASH=${HASH-$(git rev-parse HEAD)}
    BRANCH=${BRANCH-$(git branch --show-current)}
    # Empty when a tag is checked out
    BRANCH=${BRANCH:-"unknown"}
    MESSAGE=${MESSAGE-$(git log -1 --pretty=%B | head -n1)}
    DATE=${DATE-$(git show --no-patch --format=%cd --date=local)}
    DIRTY=${DIRTY-$(git diff-index --quiet HEAD && echo clean || echo dirty)}
    TAG=${TAG-$(git describe --tags 2>/dev/null || echo "$FALLBACK_TAG")}
    COMMITS=${COMMITS-$(git rev-list --count HEAD 2>/dev/null || echo "0")}
fi

# Escape a value for a C string, then for the right side of sed's s#..#..#
esc() {
    printf '%s\n' "$1" | sed -e 's/[\"]/\\&/g' -e 's/[\&#]/\\&/g'
}

# No sed -i: BSD and macOS sed take its argument as a backup suffix
sed -e "s#@HASH@#$HASH#" \
    -e "s#@BRANCH@#$(esc "$BRANCH")#" \
    -e "s#@MESSAGE@#$(esc "$MESSAGE")#" \
    -e "s#@DATE@#$DATE#" \
    -e "s#@DIRTY@#$DIRTY#" \
    -e "s#@TAG@#$(esc "$TAG")#" \
    -e "s#@COMMITS@#$COMMITS#" \
    ./include/version.h.in > "$TMP"

if [ ! -f "$OUT" ] || [ "$(cat "$TMP")" != "$(cat "$OUT")" ]; then
    mv "$TMP" "$OUT"
else
    rm "$TMP"
fi
