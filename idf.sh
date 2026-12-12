#!/usr/bin/env bash
# Run idf.py with ESP-IDF's environment and the Python/cmake/ninja it needs.
cd "$(dirname "$0")"
exec nix --extra-experimental-features 'nix-command flakes' shell nixpkgs#python312 nixpkgs#cmake nixpkgs#ninja \
    -c bash -c '. ~/esp/esp-idf/export.sh >/dev/null && idf.py "$@"' _ "$@"
