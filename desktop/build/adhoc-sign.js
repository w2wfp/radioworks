// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// electron-builder's afterPack on macOS: an ad-hoc signature over the whole app. electron-builder renames Electron's
// executable and edits its Info.plist, which breaks the signature Electron shipped with, and with no Developer ID it
// signs nothing: an Apple silicon Mac then refuses the app as "damaged" with no way to open it. Ad-hoc signed, the
// app opens once the user allows it (System Settings > Privacy & Security > Open Anyway; docs/guide/01). No Apple
// account is needed. Every other platform is left alone
"use strict";
const { execFileSync } = require("node:child_process");
const path = require("node:path");

exports.default = async function adhocSign(context) {
	if (context.electronPlatformName !== "darwin") return;
	const app = path.join(context.appOutDir, `${context.packager.appInfo.productFilename}.app`);
	if (process.platform !== "darwin") {
		// Built on another system (no codesign there): the app goes out unsigned, and its owner signs it once on the Mac
		// with the same command (docs/guide/01-getting-started.md, Mac)
		console.warn(`adhoc-sign: not on macOS, ${path.basename(app)} left unsigned`);
		return;
	}
	execFileSync("codesign", ["--force", "--deep", "--sign", "-", "--timestamp=none", app], { stdio: "inherit" });
	execFileSync("codesign", ["--verify", "--deep", "--strict", app], { stdio: "inherit" });
};
