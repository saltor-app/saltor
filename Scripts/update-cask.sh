#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <version> <sha256>" >&2
    exit 1
fi

version="${1#v}"
sha="$2"
cask="Casks/saltor.rb"

if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Invalid version: $version" >&2
    exit 1
fi

if [[ ! "$sha" =~ ^[0-9a-fA-F]{64}$ ]]; then
    echo "Invalid SHA-256 checksum: $sha" >&2
    exit 1
fi

perl -0777 -i -pe "s/version \"[^\"]+\"/version \"${version}\"/; s/sha256 (?::no_check|\"[0-9a-fA-F]+\")/sha256 \"${sha}\"/" "$cask"
echo "Updated $cask -> version ${version}, sha256 ${sha}"
