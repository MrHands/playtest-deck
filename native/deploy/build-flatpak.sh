#!/bin/sh
set -eu
if [ "$#" -gt 2 ]; then
	echo "Usage: build-flatpak.sh [OUTPUT_DIR] [VERSION]" >&2
	exit 2
fi
root=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
out=${1:-"$root/build"}
version=${2:-}
manifest="$root/native/deploy/flatpak/io.github.MrHands.PlaytestDeck.yml"
app_id=io.github.MrHands.PlaytestDeck
state="$out/flatpak-state"
build="$out/flatpak-build"
repo="$out/flatpak-repo"
numeric_version=
if [ -n "$version" ]; then
	numeric_version=$(printf '%s\n' "$version" | awk -F. '
		NF < 3 { exit 1 }
		{
			for (i = 1; i <= 3; i++) {
				if ($i !~ /^[0-9]+$/) exit 1
			}
			printf "%s.%s.%s", $1, $2, $3
		}
	' || true)
	if [ -z "$numeric_version" ]; then
		echo "Flatpak version must start with three numeric parts: $version" >&2
		exit 1
	fi
fi
mkdir -p "$out"
flatpak-builder --force-clean --disable-rofiles-fuse --default-branch=stable \
	--repo="$repo" --state-dir="$state" "$build" "$manifest"
built_manifest="$build/files/share/playtest-deck/manifest.json"
if [ ! -f "$built_manifest" ]; then
	echo "Flatpak build is missing packaged manifest: $built_manifest" >&2
	exit 1
fi
built_version=$(sed -n 's/.*"version"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$built_manifest" | head -n 1)
if [ -z "$built_version" ]; then
	echo "Packaged Flatpak manifest has no version: $built_manifest" >&2
	exit 1
fi
if [ -n "$numeric_version" ] && [ "$numeric_version" != "$built_version" ]; then
	echo "Flatpak version $built_version does not match requested version $numeric_version" >&2
	exit 1
fi
metainfo="$build/files/share/metainfo/io.github.MrHands.PlaytestDeck.metainfo.xml"
if [ ! -f "$metainfo" ] || ! grep -q "<release version=\"$built_version\"" "$metainfo"; then
	echo "Flatpak metainfo is missing release version $built_version: $metainfo" >&2
	exit 1
fi
bundle="$out/PlaytestDeck-${built_version}-x86_64.flatpak"
flatpak build-bundle --arch=x86_64 --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
	"$repo" "$bundle" "$app_id" stable
echo "Created $bundle (version $built_version)"
