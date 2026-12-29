#!/usr/bin/env bash
# Packs dist/Immersive-OStim-<version>.zip.
set -euo pipefail
cd "$(dirname "$0")/.."
name="Immersive-OStim-$(cat release/VERSION)"
out="$PWD/dist/$name"
rm -rf dist
mkdir -p "$out"
(cd release/plugins && sha256sum --check --quiet ../SHA256SUMS)
mkdir "$out/plugins" "$out/where your OStimGTA.asi is"
cp release/plugins/immersive_ostim.asi "$out/plugins/"
cp release/plugins/OStimGTA.asi release/OStimGTA.voices.txt "$out/where your OStimGTA.asi is/"
cp -r immersive/scripts README.md CHANGELOG.md LICENSE NOTICE.md "$out/"
(cd "dist/$name" && zip -qr "../$name.zip" .)
rm -r "$out"
unzip -l "dist/$name.zip"
