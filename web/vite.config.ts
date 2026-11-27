// RExtract - Flashback data extractor for the Atari ST
// Copyright (c) 2026 Neil Rackett
// SPDX-License-Identifier: GPL-3.0-or-later
//
import { defineConfig } from 'vite';

// GitHub Pages serves a project site from /<repo>/, so the built asset
// URLs need that prefix: this page is the atarist-reminiscence
// repository's site. A user site or a custom domain serves from the
// root instead, which is what BASE is for:
//
//   BASE=/ pnpm run build
export default defineConfig({
	base: process.env.BASE ?? '/atarist-reminiscence/',
	build: {
		target: 'es2022',
	},
});
