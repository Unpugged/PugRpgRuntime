# The part of build.sh that every engine shares. An engine's runtime/build.sh goes to its own folder, sets PUG to this
# repo's folder, sources this file, does what only it needs, and calls `build "$@"`.
# DEVKITPRO is set to the install's real location (its MSYS /opt/devkitpro mount may be stale).
export DEVKITPRO=/c/Modding/3ds/devkitPro
export DEVKITARM=$DEVKITPRO/devkitARM

# <commit>, with -dirty if anything isn't committed. Local patches inside a submodule (mruby, QuickJS) don't count.
commit_of() {
    local c
    c=$(git -C "$1" describe --always 2>/dev/null) || { echo unknown; return; }
    git -C "$1" -c core.autocrlf=true diff --quiet --ignore-submodules=dirty HEAD 2>/dev/null || c="$c-dirty"
    echo "$c"
}

build() {
    # Line 1 of the log names the engine's commit and this repo's. start.c, which has them, is always compiled again.
    export RUNTIME_GIT="$(commit_of .)+shared-$(commit_of "$PUG")"
    rm -f build/start.o
    make "$@" 2>&1 | grep -v -E '^\s+\||^\s+\^|^\s*[0-9]+ \|'
    return "${PIPESTATUS[0]}"
}
