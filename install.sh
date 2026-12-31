#!/usr/bin/env bash
# ip2region PHP C extension one-click installer (Linux / macOS)
# Zero php.ini [ip2region] settings: XDB files live in <current directory>/data.
set -euo pipefail

REPO="linjuchen/ip2region"
RELEASE_TAG="${IP2REGION_RELEASE_TAG:-v1.0.0}"
RELEASE_BASE="https://github.com/${REPO}/releases/download/${RELEASE_TAG}"

START_DIR="$PWD"
cd "$(dirname "$0")"
SRC_DIR="$PWD"

if ! command -v phpize >/dev/null 2>&1; then
  echo "ERROR: phpize not found, install php-dev first" >&2
  exit 1
fi

phpize
./configure                    # enabled by default; no --enable-ip2region needed
make -j"$(nproc 2>/dev/null || echo 2)"
sudo make install

# Create <current directory>/data and place XDB files there
sudo mkdir -p "$START_DIR/data"
for name in ip2region_v4.xdb ip2region_v6.xdb; do
  target="$START_DIR/data/$name"
  if [ -f "$target" ]; then
    echo "Using existing $target"
    continue
  fi
  if [ -n "${IP2REGION_DATA_DIR:-}" ] && [ -f "$IP2REGION_DATA_DIR/$name" ]; then
    sudo cp "$IP2REGION_DATA_DIR/$name" "$target"
  elif [ -f "$SRC_DIR/data/$name" ]; then
    sudo cp "$SRC_DIR/data/$name" "$target"
  else
    url="$RELEASE_BASE/$name"
    tmp="/tmp/$name"
    echo "Downloading $url"
    if command -v curl >/dev/null 2>&1; then
      curl -fL --retry 3 "$url" -o "$tmp"
    elif command -v wget >/dev/null 2>&1; then
      wget -q -O "$tmp" "$url"
    else
      echo "ERROR: curl or wget required to download $name" >&2
      exit 1
    fi
    sudo mv "$tmp" "$target"
  fi
done
echo "XDB data directory = $START_DIR/data"

# Enable extension in php.ini if not already present
INI_FILE="$(php --ini | sed -n 's/^Loaded Configuration File: *//p' | head -n1)"
if [ -n "$INI_FILE" ] && [ -f "$INI_FILE" ]; then
  if ! grep -Eq '^[[:space:]]*extension[[:space:]]*=[[:space:]]*"?ip2region(\.so)?"?' "$INI_FILE"; then
    echo "extension=ip2region" | sudo tee -a "$INI_FILE" >/dev/null
    echo "Enabled extension=ip2region in $INI_FILE"
  fi
fi

echo "--- verification (from $START_DIR) ---"
cd "$START_DIR"
php -m | grep -i '^ip2region$' || echo "NOT LOADED YET (restart php-fpm / web server if needed)"
php -r 'if (extension_loaded("ip2region")) echo (new Ip2Region())->simple("61.142.118.231"), PHP_EOL;' || true
