#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
out=${1:-"$root/build"}
manifest="$root/native/deploy/flatpak/io.github.MrHands.PlaytestDeck.yml"
app_id=io.github.MrHands.PlaytestDeck
state="$out/flatpak-state"
build="$out/flatpak-build"
repo="$out/flatpak-repo"
bundle="$out/PlaytestDeck-x86_64.flatpak"
mkdir -p "$out"
flatpak-builder --force-clean --disable-rofiles-fuse --default-branch=stable \
	--repo="$repo" --state-dir="$state" "$build" "$manifest"
flatpak build-bundle --arch=x86_64 --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
	"$repo" "$bundle" "$app_id" stable
echo "Created $bundle"
