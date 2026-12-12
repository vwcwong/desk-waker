#!/usr/bin/env bash
# Run idf.py with ESP-IDF's environment and the Python/cmake/ninja it needs.
project_dir="$(cd "$(dirname "$0")" && pwd)"
exec nix --extra-experimental-features 'nix-command flakes' shell nixpkgs#python312 nixpkgs#cmake nixpkgs#ninja \
    -c bash -c '. ~/esp/esp-idf/export.sh >/dev/null && idf.py -C "$0" "$@"' "$project_dir" "$@"
