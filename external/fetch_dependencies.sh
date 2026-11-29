#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "Downloading cpp-httplib (httplib.h)..."
curl -fsSL "https://raw.githubusercontent.com/yhirose/cpp-httplib/master/httplib.h" \
    -o "${DIR}/httplib.h"

echo "Downloading nlohmann/json (json.hpp)..."
curl -fsSL "https://github.com/nlohmann/json/releases/latest/download/json.hpp" \
    -o "${DIR}/json.hpp"

echo "Done. Dependencies saved in ${DIR}"