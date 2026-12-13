#!/usr/bin/env bash
# Installs the desktop's suspend setup. Run as your user, not root.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
[ "$(id -u)" -ne 0 ] || { echo "Run as your user; sudo is used where needed." >&2; exit 1; }

# Root-owned config gets a copy, so /etc never points into a home directory.
if ! cmp -s "$here/autosuspend.conf" /etc/autosuspend.conf; then
    sudo install -m 644 "$here/autosuspend.conf" /etc/autosuspend.conf
    sudo systemctl restart autosuspend.service
    echo "Installed /etc/autosuspend.conf and restarted autosuspend"
fi
sudo systemctl enable --now autosuspend.service

# User files are symlinked, so edits in the repo take effect directly.
mkdir -p ~/.config/systemd/user ~/.local/bin
ln -sfn "$here/swayidle-idlehint.service" ~/.config/systemd/user/swayidle-idlehint.service
ln -sfn "$here/test-idlehint" ~/.local/bin/test-idlehint
systemctl --user daemon-reload
systemctl --user enable --now swayidle-idlehint.service
systemctl --user restart swayidle-idlehint.service
echo "Linked swayidle service and test-idlehint"
