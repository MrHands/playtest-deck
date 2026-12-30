#!/bin/sh
set -eu

script_dir=$(cd "$(dirname "$0")" && pwd -P)
script="$script_dir/package-linux.sh"
root=$(mktemp -d)
failures=0

trap 'rm -rf "$root"' EXIT HUP INT TERM

write_file() {
	path=$1
	content=$2
	mkdir -p "$(dirname "$path")"
	printf '%s' "$content" > "$path"
}

pass() {
	echo "PASS: $1"
}

fail() {
	echo "FAIL: $1"
	failures=$((failures + 1))
}

make_tree() {
	tree_root=$1
	make_source="$tree_root/source tree"
	make_build="$tree_root/build tree/native"
	write_file "$make_source/worker/worker.py" "print('worker')\n"
	write_file "$make_source/worker/requirements.txt" "faster-whisper==1.2.1\n"
	write_file "$make_source/native/deploy/model-manifest.json" "{\"format\":\"playtest-deck-model-manifest\",\"version\":1,\"models\":[]}\n"
	write_file "$make_source/native/deploy/AppRun" "#!/bin/sh\n"
	write_file "$make_source/native/deploy/playtest-deck.desktop" "[Desktop Entry]\n"
	write_file "$make_source/native/deploy/playtest-deck.svg" "<svg/>\n"
	write_file "$make_source/native/testsupport/fixtures/speech/transcription-check.wav" "wav"
	write_file "$make_build/playtest-deck" "stub"
	write_file "$make_build/playtest-deck-cli" "stub"
	write_file "$make_build/playtest-deck-manifest.json" "{\n  \"product\": \"playtest-deck\",\n  \"version\": \"0.1.2\"\n}\n"
}

make_tree "$root/tree"
source_dir="$root/tree/source tree"
build_dir="$root/tree/build tree/native"
destination="$root/destination with spaces/PlaytestDeck.AppDir"

if sh "$script" "$build_dir" "$source_dir" "$destination" > "$root/success.log" 2>&1; then
	pass "clean Linux package succeeds without package.json"
else
	fail "clean Linux package failed: $(cat "$root/success.log")"
fi
[ -f "$destination/.playtest-deck-package" ] && pass "package marker written" || fail "package marker missing"
[ -f "$destination/usr/share/playtest-deck/worker.py" ] && pass "worker asset staged" || fail "worker asset missing"
[ -f "$destination/usr/share/playtest-deck/model-manifest.json" ] && pass "model manifest staged" || fail "model manifest missing"
[ -f "$destination/usr/share/playtest-deck/fixtures/speech/transcription-check.wav" ] && pass "speech fixture staged" || fail "speech fixture missing"
grep -q '"version": "0.1.2"' "$destination/usr/share/playtest-deck/manifest.json" &&
	pass "package manifest uses native version" || fail "package manifest version wrong"
[ -z "$(find "$(dirname "$(dirname "$build_dir")")/package/.staging" -mindepth 1 -maxdepth 1 2>/dev/null)" ] &&
	pass "staging directory cleaned after success" || fail "staging directory not cleaned"

if sh "$script" "$build_dir" "$source_dir" "$destination" > "$root/second.log" 2>&1; then
	pass "owned destination can be replaced"
else
	fail "owned destination replacement failed: $(cat "$root/second.log")"
fi

unrelated="$root/unrelated"
mkdir -p "$unrelated"
write_file "$unrelated/keep.txt" "keep me"
if sh "$script" "$build_dir" "$source_dir" "$unrelated" > "$root/unrelated.log" 2>&1; then
	fail "unowned destination was not refused"
else
	pass "unowned destination is refused"
fi
[ -f "$unrelated/keep.txt" ] && pass "unowned sentinel preserved" || fail "unowned sentinel deleted"
[ ! -f "$unrelated/.playtest-deck-package" ] && pass "unowned destination not populated" || fail "unowned destination populated"

write_file "$destination/keep-owned.txt" "preserve on failure"
make_tree "$root/missing"
rm -f "$root/missing/build tree/native/playtest-deck-cli"
if sh "$script" "$root/missing/build tree/native" "$root/missing/source tree" "$destination" > "$root/missing.log" 2>&1; then
	fail "missing executable was not refused"
else
	pass "missing executable is refused"
fi
[ -f "$destination/keep-owned.txt" ] && pass "existing output preserved on missing input failure" ||
	fail "existing output changed on missing input failure"

if sh "$script" "$build_dir" "$source_dir" "$destination" "1.two.3" > "$root/badversion.log" 2>&1; then
	fail "invalid version was not refused"
else
	pass "invalid version is refused"
fi
if sh "$script" "$build_dir" "$source_dir" "$destination" "1.2" > "$root/shortversion.log" 2>&1; then
	fail "short version was not refused"
else
	pass "short version is refused"
fi
[ -f "$destination/keep-owned.txt" ] && pass "existing output preserved on invalid version" ||
	fail "existing output changed on invalid version"

if sh "$script" "$build_dir" "$source_dir" "$source_dir" > "$root/source.log" 2>&1; then
	fail "source root destination was not refused"
else
	pass "source root destination is refused"
fi
[ -f "$source_dir/worker/worker.py" ] && pass "source tree preserved" || fail "source tree changed"
legacy_count=$(find "$destination" -type f \( -name index.html -o -name deck.js -o -name deck.css -o -name token.json -o -name notify.ps1 -o -name screenshot.ps1 -o -name server.mjs -o -name action.mjs \) | wc -l)
[ "$legacy_count" -eq 0 ] && pass "staged package contains no legacy web, token, HTTP server or script files" || fail "legacy files found in staged package"
source_hits=$(grep -REn 'QTcpServer|QHttpServer|QHostAddress|PLAYTEST_TOKEN|Bearer ' "$source_dir/native" --include='*.cpp' --include='*.hpp' 2>/dev/null | wc -l)
[ "$source_hits" -eq 0 ] && pass "native source contains no HTTP listener or token authentication" || fail "HTTP listener or token reference found in native source"

mkdir -p "$root/reject"
write_file "$root/reject/keep.txt" "keep"
if sh "$script" "$build_dir" "$source_dir" "$root/reject" > "$root/reject.log" 2>&1; then
	fail "directory without package marker was not refused"
else
	pass "directory without package marker is refused"
fi

make_tree "$root/no-manifest"
rm -f "$root/no-manifest/build tree/native/playtest-deck-manifest.json"
if sh "$script" "$root/no-manifest/build tree/native" "$root/no-manifest/source tree" "$root/no-manifest-dest" > "$root/no-manifest.log" 2>&1; then
	fail "missing native manifest was not refused"
else
	pass "missing native manifest is refused"
fi
if sh "$script" "$root/no-manifest/build tree/native" "$root/no-manifest/source tree" "$root/explicit-dest" "0.9.4" > "$root/explicit.log" 2>&1; then
	pass "explicit version packages without manifest"
else
	fail "explicit version package failed: $(cat "$root/explicit.log")"
fi
grep -q '"version": "0.9.4"' "$root/explicit-dest/usr/share/playtest-deck/manifest.json" &&
	pass "explicit version written to package manifest" || fail "explicit version manifest wrong"

if [ "$failures" -ne 0 ]; then
	echo "Package script tests failed: $failures" >&2
	exit 1
fi
echo "All Linux package script checks passed."
