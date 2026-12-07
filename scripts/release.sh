#!/usr/bin/env bash
# Cut a release: bump package.json, commit, tag vX.Y.Z and push.
# GitHub Actions then builds the .pbw and publishes the GitHub Release.
#
#   scripts/release.sh 1.1.0
set -euo pipefail

version="${1:-}"
if ! [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  echo "usage: scripts/release.sh MAJOR.MINOR.PATCH   (current: $(node -p "require('./package.json').version"))" >&2
  exit 1
fi
IFS=. read -r major minor _ <<< "$version"
if (( major > 255 || minor > 255 )); then
  echo "Pebble versions need MAJOR and MINOR in 0-255" >&2
  exit 1
fi

cd "$(git rev-parse --show-toplevel)"
[[ "$(git branch --show-current)" == "main" ]] || { echo "Switch to main first" >&2; exit 1; }
[[ -z "$(git status --porcelain)" ]] || { echo "Working tree not clean; commit or stash first" >&2; exit 1; }
git rev-parse -q --verify "refs/tags/v$version" >/dev/null && { echo "Tag v$version already exists" >&2; exit 1; }

git pull --ff-only

current="$(node -p "require('./package.json').version")"
if [[ "$current" != "$version" ]]; then
  node -e '
    const fs = require("fs");
    const pkg = JSON.parse(fs.readFileSync("package.json", "utf8"));
    pkg.version = process.argv[1];
    fs.writeFileSync("package.json", JSON.stringify(pkg, null, 2) + "\n");
  ' "$version"
  pebble build >/dev/null   # make sure it still builds before tagging
  git commit -am "Release v$version"
fi

git tag -a "v$version" -m "Cave Dive v$version"
git push origin main "v$version"

echo "Pushed v$version. Watch the build: gh run watch \$(gh run list --limit 1 --json databaseId -q '.[0].databaseId')"
