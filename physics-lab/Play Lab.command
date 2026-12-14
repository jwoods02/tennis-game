#!/bin/zsh
set -eu
cd "${0:A:h}"
if curl -fsS --max-time 2 http://localhost:5184/ 2>/dev/null | grep -q 'Baseline · Physics Lab'; then
  open http://localhost:5184/
  exit
fi
path+=("$HOME/.local/share/mise/shims" "$HOME/.local/share/mise/installs/node/lts/bin" "$HOME/.local/share/mise/installs/pnpm/latest" /opt/homebrew/bin)
if [[ ! -x node_modules/.bin/vite ]]; then
  pnpm install --frozen-lockfile
fi
exec pnpm dev --open
