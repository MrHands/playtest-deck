#!/bin/sh
set -eu
if [ "$#" -ne 3 ]; then
	echo "Usage: package-linux.sh BUILD_DIR SOURCE_DIR APPDIR" >&2
	exit 2
fi
build=$1
source=$2
appdir=$3
rm -rf "$appdir"
mkdir -p "$appdir/usr/bin" "$appdir/usr/share/playtest-deck" "$appdir/usr/share/applications" "$appdir/usr/share/icons/hicolor/scalable/apps"
for executable in playtest-deck playtest-deck-cli; do
	if [ ! -x "$build/$executable" ]; then
		echo "Missing native executable: $build/$executable" >&2
		exit 1
	fi
	cp "$build/$executable" "$appdir/usr/bin/"
done
cp "$source/playtest/worker.py" "$source/playtest/requirements.txt" "$appdir/usr/share/playtest-deck/"
cp "$source/native/deploy/AppRun" "$appdir/AppRun"
cp "$source/native/deploy/playtest-deck.desktop" "$appdir/usr/share/applications/"
cp "$source/native/deploy/playtest-deck.svg" "$appdir/usr/share/icons/hicolor/scalable/apps/"
cp "$source/native/deploy/playtest-deck.desktop" "$appdir/"
cp "$source/native/deploy/playtest-deck.svg" "$appdir/playtest-deck.png"
chmod +x "$appdir/AppRun"
if command -v linuxdeploy >/dev/null 2>&1; then
	linuxdeploy --appdir "$appdir" --desktop-file "$appdir/playtest-deck.desktop" --icon-file "$appdir/playtest-deck.png" --output appimage
else
	echo "Staged AppDir at $appdir. AppImage packaging and clean-account portal/PipeWire/tray/IPC verification remain gated by G3; linuxdeploy was not available." >&2
fi
