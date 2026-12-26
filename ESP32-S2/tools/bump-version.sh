#!/bin/bash
#
# Keep the calendar version prefix (YYYY.MM) in version.ini current.
# The agent owns YYYY.MM and runs this script on a code change. The script sets
# the prefix to the current year and month and resets Micro to 1. If the prefix
# already matches the current month, it does nothing. It never increments Micro:
# only the human does that.
# Usage: ./tools/bump-version.sh [--dry-run]
#
# Copyright Marc Ketel
# SPDX-License-Identifier: Apache-2.0
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VERSION_FILE="$SCRIPT_DIR/../version.ini"
DRY_RUN=0

if [ "${1:-}" = "--dry-run" ]; then
    DRY_RUN=1
fi

CURRENT_PREFIX="$(date +%Y.%m)"

FILE_PREFIX="$(sed -nE "s/.*product_version = ([0-9]{4}\.[0-9]{2})\.[0-9]+.*/\1/p" "$VERSION_FILE" | head -n 1)"

if [ -z "$FILE_PREFIX" ]; then
    echo "[ERROR] Could not read the YYYY.MM prefix from $VERSION_FILE"
    exit 1
fi

if [ "$CURRENT_PREFIX" = "$FILE_PREFIX" ]; then
    echo "Version prefix already current ($CURRENT_PREFIX)."
    exit 0
fi

if [ "$DRY_RUN" -eq 1 ]; then
    echo "Would bump version prefix from $FILE_PREFIX to $CURRENT_PREFIX (Micro reset to 1)."
    exit 0
fi

sed -i -E "s/(product_version = )[0-9]{4}\.[0-9]{2}\.[0-9]+(.*)/\1${CURRENT_PREFIX}.1\2/" "$VERSION_FILE"

echo "Version prefix bumped from $FILE_PREFIX to $CURRENT_PREFIX (Micro reset to 1)."
