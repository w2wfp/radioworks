#!/bin/bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# Installs the CPS into Applications and signs it for this Mac (ad-hoc, no Apple account), so macOS
# stops calling it "damaged". Right-click this file, choose Open, then Open again.
set -e
cd "$(dirname "$0")"
APP="W2WFP RadioWorks CPS.app"
if [ ! -d "$APP" ]; then echo "Put this file next to $APP and run it again."; read -r -p "Press Return to close."; exit 1; fi
echo "Copying $APP to Applications (your password may be asked)..."
if [ -w /Applications ]; then rm -rf "/Applications/$APP"; cp -R "$APP" /Applications/; else sudo rm -rf "/Applications/$APP"; sudo cp -R "$APP" /Applications/; fi
DEST="/Applications/$APP"
xattr -cr "$DEST" 2>/dev/null || sudo xattr -cr "$DEST"
codesign --force --deep --sign - "$DEST" 2>/dev/null || sudo codesign --force --deep --sign - "$DEST"
echo "Done. Opening the CPS."
open "$DEST"
