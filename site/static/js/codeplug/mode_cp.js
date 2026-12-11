// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Motorola Capacity Plus mode module of the Codeplug Editor (docs/spec/dmr-capacity-plus.md): kind 5 and system
// type 5 on the channel-mode layer (channelmodes.js). Bytes to fields and back; what the pages show is declared here
// as data (modes.js says how) and drawn by the editor's generic views, and the two tables a system needs (its repeater
// pool and the talk groups it writes) by this file.
//
// A Capacity Plus site has no control channel: the radios that are idle sit on a Rest Channel, every call starts there,
// and the rest channel moves to another repeater when a call takes the one it was on. So a system is a pool of
// repeaters (a frequency pair and a colour code each) and the 8-bit group addresses the radio follows; its channels
// are talk groups of that pool, with no frequency of their own.
//
// The system record's block (type 5), little endian, after the generic header (channelmodes.js):
//   0  block version, 1
//   1  options: 0x01 follow every talk group, 0x02 private calls to the radio's ID, 0x04 late entry from a site
//      status, 0x08 ignore the programmed colour codes
//   2  repeater count, 0..8
//   3  talk group count, 0..16
//   4  9 octets a repeater: its receive frequency (u32), its transmit frequency (u32, 0 when the codeplug doesn't know
//      it), its colour code (0xFF any)
//   .. 2 octets a talk group: its address (1..255), its flags (bit 0: follow it in a monitor scan)

import { u8, u32, put32 } from "./modebytes.js";
import { parseSpec, formatSpec, label } from "../editor/modefields.js";

export const CP_REPS = 8, CP_TGS = 16;
export const CP_BLOCK = 4 + 9 * CP_REPS + 2 * CP_TGS;	// a full pool: 108 octets
export const CP_CC_ANY = 0xFF;
// The options octet (1): the bits the editor knows, by field
export const CP_OPTS = { followAll: 0x01, privateCalls: 0x02, lateEntry: 0x04, anyColorCode: 0x08 };

export function newCpSystem() {
	return {
		followAll: false, privateCalls: true, lateEntry: true, anyColorCode: false,
		repeaters: [], talkgroups: [],
	};
}

function decodeBlock(v) {
	const s = newCpSystem();
	if (!v || v.length < 4 || u8(v, 0) !== 1) return s;
	const opts = u8(v, 1);
	for (const [k, bit] of Object.entries(CP_OPTS)) s[k] = (opts & bit) !== 0;
	const reps = Math.min(u8(v, 2), CP_REPS), tgs = Math.min(u8(v, 3), CP_TGS);
	for (let i = 0; i < reps && 4 + 9 * (i + 1) <= v.length; i++) {
		const at = 4 + 9 * i, cc = u8(v, at + 8);
		s.repeaters.push({ rxHz: u32(v, at), txHz: u32(v, at + 4), cc: cc === CP_CC_ANY ? null : cc & 0x0F });
	}
	const base = 4 + 9 * reps;
	for (let i = 0; i < tgs && base + 2 * (i + 1) <= v.length; i++)
		s.talkgroups.push({ addr: u8(v, base + 2 * i), monitor: (u8(v, base + 2 * i + 1) & 1) !== 0 });
	return s;
}

function encodeBlock(s, prev) {
	const reps = (s.repeaters ?? []).slice(0, CP_REPS);
	// an address above 255 is not one the air carries: it is a problem the editor reports, never a byte written here
	const tgs = (s.talkgroups ?? []).filter((x) => x.addr >= 1 && x.addr <= 255).slice(0, CP_TGS);
	const v = new Uint8Array(4 + 9 * reps.length + 2 * tgs.length);
	v[0] = 1;
	v[1] = Object.entries(CP_OPTS).reduce((a, [k, bit]) => a | (s[k] ? bit : 0), 0);
	v[2] = reps.length;
	v[3] = tgs.length;
	reps.forEach((x, i) => {
		const at = 4 + 9 * i;
		put32(v, at, x.rxHz || 0);
		put32(v, at + 4, x.txHz || 0);
		v[at + 8] = x.cc == null ? CP_CC_ANY : x.cc & 0x0F;
	});
	tgs.forEach((x, i) => {
		v[4 + 9 * reps.length + 2 * i] = x.addr & 0xFF;
		v[4 + 9 * reps.length + 2 * i + 1] = x.monitor ? 1 : 0;
	});
	return v;
}

const range = (lo, hi) => ({ type: "int", min: lo, max: hi });
// Each option's section in the system form (the editor adds its own fields to identity and sharing)
const OPT_SECTION = { followAll: "calls", privateCalls: "calls", lateEntry: "calls", anyColorCode: "repeaters" };
const OPT_HELP = new Set(["followAll", "privateCalls", "lateEntry", "anyColorCode"]);
const optionFields = (section) => Object.keys(CP_OPTS).filter((k) => OPT_SECTION[k] === section).map((k) =>
	({ key: k, label: `editor.cp.opt.${k}`, type: "bool", section, help: OPT_HELP.has(k) ? `editor.cp.opt.${k}_help` : undefined }));

// --- The system's tables (what a system record holds that a table shows better than a field does) ---

// The talk groups a system's record carries: the addresses of its channels, in channel order, each once
export function cpTalkgroups(m, s) {
	const out = [];
	for (const c of m.channels ?? []) {
		if (c.kind !== 5 || c.system !== s) continue;
		const id = c.contact?.id;
		if (!(id >= 1) || out.some((x) => x.addr === id)) continue;
		out.push({ addr: id, name: c.contact?.name ?? "", number: c.number, channel: c });
	}
	return out;
}

const FREQ = (key, text) => ({ key, label: text, type: "freq" });
const CC_COL = { key: "cc", label: "editor.col.cc", type: "select", options: (t) => [[null, t("editor.cp.cc_any")], ...[...Array(16).keys()].map((n) => [n, String(n)])] };

// One cell's input in the repeater table: a select, or text kept as typed until Save parses it
function repCell(h, t, col, r) {
	if (col.type === "select") {
		const opts = col.options(t);
		const sel = h("select", { "aria-label": label(t, col.label) }, ...opts.map(([, l], i) => h("option", { value: String(i) }, label(t, l))));
		sel.selectedIndex = Math.max(0, opts.findIndex(([v]) => v === r[col.key]));
		sel.addEventListener("change", () => (r[col.key] = opts[sel.selectedIndex][0]));
		return sel;
	}
	const input = h("input", { type: "text", size: col.type === "freq" ? 9 : 5, spellcheck: "false",
		"aria-label": label(t, col.label), value: r._text?.[col.key] ?? formatSpec(col, r[col.key], t) });
	input.addEventListener("input", () => (r._text = { ...r._text, [col.key]: input.value }));
	return input;
}

// The repeater pool: rows added and removed, each a receive frequency, a transmit frequency and a colour code. The
// rows are copies until the form saves
function repeaterTable(api, s) {
	const { t, h, button } = api;
	const rows = (s.fields?.repeaters ?? []).map((x) => ({ ...x }));
	const cols = [FREQ("rxHz", "editor.col.rx"), { ...FREQ("txHz", "editor.col.tx"), zero: true }, CC_COL];
	const tbody = h("tbody", {});
	const draw = () => {
		tbody.replaceChildren(...rows.map((r, i) => h("tr", {},
			...cols.map((col) => h("td", {}, repCell(h, t, col, r))),
			h("td", {}, h("div", { class: "ed-actions" },
				button("↑", () => {
					if (i) [rows[i - 1], rows[i]] = [rows[i], rows[i - 1]];
					draw();
				}, { quiet: true, disabled: !i }),
				button("−", () => {
					rows.splice(i, 1);
					draw();
				}, { quiet: true, danger: true }))))));
	};
	draw();
	const add = button(`+ ${t("editor.cp.add_rep")}`, () => {
		if (rows.length >= CP_REPS) return;
		rows.push({ rxHz: 0, txHz: 0, cc: null });
		draw();
	}, { quiet: true, disabled: rows.length >= CP_REPS });
	const table = h("div", { class: "form-table" },
		h("div", { class: "table-wrap" }, h("table", { class: "data" },
			h("thead", {}, h("tr", {}, ...cols.map((c) => h("th", {}, label(t, c.label))), h("th", {}, ""))), tbody)),
		add);
	return [
		{ group: t("editor.cp.reps") },
		{ type: "note", key: "sys.cp_reps", text: () => t("editor.cp.reps_help", { max: CP_REPS }) },
		{ type: "custom", key: "sys.cp_reps_table", render: () => table, parse: (form) => {
			const bad = [], out = [];
			rows.forEach((r, i) => {
				const e = {};
				for (const col of cols) {
					if (col.type === "select") {
						e[col.key] = r[col.key] ?? null;
						continue;
					}
					const res = parseSpec(col, r._text?.[col.key] ?? formatSpec(col, r[col.key], t), t, e);
					if (res.error) bad.push(`${t("editor.cp.rep")} ${i + 1}, ${label(t, col.label)}: ${res.error}`);
					else e[col.key] = res.value;
				}
				if (!(e.rxHz > 0)) bad.push(`${t("editor.cp.rep")} ${i + 1}: ${t("editor.cp.need_rx")}`);
				else out.push(e);
			});
			if (!bad.length) form.fields = { ...form.fields, repeaters: out };
			return bad;
		} },
	];
}

// The talk groups the record will carry, as the channels of the system say: shown, not typed, since a talk group's
// address is its contact's and the channels are where they are made (the Contacts and Talkgroups trees)
function talkgroupTable(api, s) {
	const { model: m, t, h } = api;
	const list = cpTalkgroups(m, s);
	const rows = list.length
		? list.map((x) => h("tr", {}, h("td", {}, x.number ? String(x.number) : ""), h("td", {}, x.name || "—"),
			h("td", {}, String(x.addr)), h("td", {}, x.addr <= 255 ? "" : t("editor.cp.too_big_row"))))
		: [h("tr", {}, h("td", { colspan: "4", class: "muted" }, t("editor.cp.no_tgs")))];
	const table = h("div", { class: "form-table" }, h("div", { class: "table-wrap" }, h("table", { class: "data" },
		h("thead", {}, h("tr", {}, ...["#", t("editor.col.name"), t("editor.cp.address"), ""].map((x) => h("th", {}, x)))),
		h("tbody", {}, ...rows))));
	return [
		{ group: t("editor.cp.tgs") },
		{ type: "note", key: "sys.cp_tgs", text: () => t("editor.cp.tgs_help", { max: CP_TGS }) },
		{ type: "custom", key: "sys.cp_tgs_table", render: () => table },
	];
}

// The tables the system form draws: the pool before the radio's own settings, the talk groups before sharing
export function cpTables(api, s) {
	return { before: repeaterTable(api, s), after: talkgroupTable(api, s) };
}

export const cpSystem = {
	id: 5,
	idLen: 0,		// no identity on air: two sites of one network are told apart by name
	defaultTx: false,	// a follower never transmits: the site wouldn't grant it, and it has no ID on it
	label: "editor.mode_name.DMR_CP",
	newFields: newCpSystem,
	decode: decodeBlock,
	encode: encodeBlock,
	// What the Systems tab shows of it
	identity: (s) => `${(s.repeaters ?? []).length} × ${(s.talkgroups ?? []).length}`,
	sections: [
		{ id: "identity", intro: "editor.cp.intro.identity" },
		{ id: "repeaters", intro: "editor.cp.intro.repeaters" },
		{ id: "calls", intro: "editor.cp.intro.calls" },
		{ id: "sharing" },
	],
	fields: () => [...optionFields("repeaters"), ...optionFields("calls")],
	classes: [],
	tables: cpTables,
	// The talk groups the record carries, from the system's channels, before it is written (channelmodes.js)
	syncFields(s, m) {
		// `monitor` is not a per-talk-group choice in this editor: the system's own option follows everything
		s.fields = { ...(s.fields ?? newCpSystem()), talkgroups: cpTalkgroups(m, s).filter((x) => x.addr <= 255).map((x) => ({ addr: x.addr, monitor: false })) };
	},
	validate(s, f, chans, problem) {
		const reps = f.repeaters ?? [];
		if (!reps.length) problem.err("fields", "cp_no_repeaters");
		if (reps.length > CP_REPS) problem.err("fields", "too_many", { max: CP_REPS, count: reps.length });
		const seen = new Set();
		for (const r of reps) {
			if (!(r.rxHz > 0)) problem.err("fields", "cp_rep_no_freq");
			else if (seen.has(r.rxHz)) problem.warn("fields", "duplicate", { value: r.rxHz / 1e6 });
			if (r.rxHz > 0) seen.add(r.rxHz);
			if (r.cc != null && !(Number.isInteger(r.cc) && r.cc >= 0 && r.cc <= 15)) problem.err("fields", "range", { min: 0, max: 15 });
		}
		if (!s.tx) return;
		problem.warn("fields", "cp_listen_only");
	},
};

export const cpKind = {
	id: 5,
	systemType: 5,
	contacts: true,		// the channel's talk target is the address the radio follows
	recordFields: ["contact"],
	ownFreqs: false,	// no frequency of its own: the pool has them
	standInHz: (s) => (s.fields?.repeaters ?? [])[0]?.rxHz || 0,
	defaultTx: false,
	fallback: true,
	flags: {},
	newParams: () => ({}),
	decode: () => ({}),
	encode: (p, prev) => prev ?? new Uint8Array(0),
	fields: () => [],
	validate(c, p, { err }) {
		const id = c.contact?.id;
		if (!(id >= 1)) err("contact", "no_contact");
		else if (id > 255) err("contact", "cp_addr_range", { max: 255 });
	},
};
