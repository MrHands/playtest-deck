#!/bin/sh
set -eu

if [ "$#" -lt 3 ] || [ "$#" -gt 4 ]; then
	echo "Usage: package-linux.sh BUILD_DIR SOURCE_DIR APPDIR [VERSION]" >&2
	exit 2
fi
build=$1
source=$2
appdir=$3
version=${4:-}

if [ ! -d "$build" ]; then
	echo "Build directory not found: $build" >&2
	exit 1
fi
if [ ! -d "$source" ]; then
	echo "Source directory not found: $source" >&2
	exit 1
fi
build=$(cd "$build" && pwd -P)
source=$(cd "$source" && pwd -P)
build_root=$(cd "$build/.." && pwd -P)

if [ -z "$version" ]; then
	manifest="$build/playtest-deck-manifest.json"
	if [ ! -f "$manifest" ]; then
		echo "Version not supplied and native manifest is missing: $manifest. Pass VERSION or reconfigure the build." >&2
		exit 1
	fi
	version=$(sed -n 's/.*"version"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$manifest" | head -n 1)
	if [ -z "$version" ]; then
		echo "Native manifest has no version: $manifest" >&2
		exit 1
	fi
fi
numeric_version=$(printf '%s\n' "$version" | awk -F. '
	NF < 3 { exit 1 }
	{
		for (i = 1; i <= 3; i++) {
			if ($i !~ /^[0-9]+$/) exit 1
		}
		printf "%s.%s.%s", $1, $2, $3
	}
')
if [ -z "$numeric_version" ]; then
	echo "Package version must start with three numeric parts: $version" >&2
	exit 1
fi

executables="playtest-deck playtest-deck-cli"
for executable in $executables; do
	if [ ! -f "$build/$executable" ]; then
		echo "Missing native executable: $build/$executable" >&2
		exit 1
	fi
done
for required in \
	"$source/playtest/worker.py" \
	"$source/playtest/requirements.txt" \
	"$source/native/deploy/model-manifest.json" \
	"$source/native/deploy/AppRun" \
	"$source/native/deploy/playtest-deck.desktop" \
	"$source/native/deploy/playtest-deck.svg" \
	"$source/native/testsupport/fixtures/speech/transcription-check.wav"; do
	if [ ! -f "$required" ]; then
		echo "Missing required package input: $required" >&2
		exit 1
	fi
done

case "$appdir" in
	/*) ;;
	*) appdir="$(pwd -P)/$appdir" ;;
esac
if [ "$appdir" = "/" ]; then
	echo "Refusing to replace the filesystem root: $appdir" >&2
	exit 1
fi
while [ "${appdir%/}" != "$appdir" ]; do
	if [ "$appdir" = "/" ]; then
		break
	fi
	appdir=${appdir%/}
done
if [ "$appdir" = "/" ]; then
	echo "Refusing to replace the filesystem root: $appdir" >&2
	exit 1
fi

if [ "$appdir" = "$source" ] || [ "$appdir" = "$build" ] || [ "$appdir" = "$build_root" ]; then
	echo "Refusing to replace source or build root: $appdir" >&2
	exit 1
fi
case "$source" in
	"$appdir"|"$appdir"/*)
		echo "Refusing to replace a directory that contains the source root: $appdir" >&2
		exit 1
		;;
	esac
case "$build_root" in
	"$appdir"|"$appdir"/*)
		echo "Refusing to replace a directory that contains the build tree: $appdir" >&2
		exit 1
		;;
	esac

check_dir=${appdir}
while :; do
	if [ -L "$check_dir" ]; then
		echo "Refusing redirected destination path: $appdir" >&2
		exit 1
	fi
	[ ! -e "$check_dir" ] || [ ! -d "$check_dir" ] || break
	parent=$(dirname "$check_dir")
	if [ "$parent" = "$check_dir" ]; then
		break
	fi
	check_dir=$parent
done

if [ -e "$appdir" ]; then
	if [ ! -d "$appdir" ]; then
		echo "Destination is not a directory: $appdir" >&2
		exit 1
	fi
	if [ ! -f "$appdir/.playtest-deck-package" ]; then
		echo "Refusing to replace unowned destination (missing .playtest-deck-package): $appdir" >&2
		exit 1
	fi
fi

staging_root="$build_root/package/.staging"
mkdir -p "$staging_root"
stage=$(mktemp -d "$staging_root/linux-XXXXXX")
cleanup() {
	if [ -n "${stage:-}" ] && [ -d "$stage" ]; then
		rm -rf "$stage"
	fi
}
trap cleanup EXIT HUP INT TERM

mkdir -p "$stage/usr/bin" "$stage/usr/share/playtest-deck/fixtures/speech" "$stage/usr/share/applications" "$stage/usr/share/icons/hicolor/scalable/apps"
for executable in $executables; do
	cp "$build/$executable" "$stage/usr/bin/"
done
cp "$source/playtest/worker.py" "$source/playtest/requirements.txt" "$stage/usr/share/playtest-deck/"
cp "$source/native/deploy/model-manifest.json" "$stage/usr/share/playtest-deck/"
cp "$source/native/testsupport/fixtures/speech/transcription-check.wav" "$stage/usr/share/playtest-deck/fixtures/speech/"
cp "$source/native/deploy/AppRun" "$stage/AppRun"
cp "$source/native/deploy/playtest-deck.desktop" "$stage/usr/share/applications/"
cp "$source/native/deploy/playtest-deck.svg" "$stage/usr/share/icons/hicolor/scalable/apps/"
cp "$source/native/deploy/playtest-deck.desktop" "$stage/"
cp "$source/native/deploy/playtest-deck.svg" "$stage/playtest-deck.png"
chmod +x "$stage/AppRun"
cat > "$stage/usr/share/playtest-deck/manifest.json" <<EOF
{
  "product": "playtest-deck",
  "version": "$numeric_version"
}
EOF
printf 'format=playtest-deck-package\nproduct=playtest-deck\nversion=%s\n' "$numeric_version" > "$stage/.playtest-deck-package"

if command -v linuxdeploy >/dev/null 2>&1; then
	linuxdeploy --appdir "$stage" --desktop-file "$stage/playtest-deck.desktop" --icon-file "$stage/playtest-deck.png" --output appimage
fi

destination_parent=$(dirname "$appdir")
mkdir -p "$destination_parent"
previous=
if [ -e "$appdir" ]; then
	previous="$destination_parent/.playtest-deck-previous-$$-$(date +%s)"
	mv "$appdir" "$previous"
fi
if ! mv "$stage" "$appdir"; then
	if [ -n "$previous" ] && [ -e "$previous" ]; then
		rm -rf "$appdir"
		mv "$previous" "$appdir"
	fi
	exit 1
fi
stage=
if [ -n "$previous" ]; then
	rm -rf "$previous"
fi
echo "Staged AppDir at $appdir (version $numeric_version)."
if ! command -v linuxdeploy >/dev/null 2>&1; then
	echo "AppImage packaging and clean-account portal/PipeWire/tray/IPC verification remain gated by G3; linuxdeploy was not available." >&2
fi
