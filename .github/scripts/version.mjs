// SPDX-License-Identifier: GPL-2.0-or-later
// The plugin version ("version" in buildspec.json) and CHANGELOG.md, for GitHub Actions and for hand use.
// The rules are in CONTRIBUTING.md, "Version and changelog". Tests: tests/version.test.mjs.
//
//   node .github/scripts/version.mjs check [base]        what the pull request check says (base: origin/main)
//   node .github/scripts/version.mjs set 0.38.0          write a version by hand
//   node .github/scripts/version.mjs notes 0.38.0        print the release notes of a version
//   node .github/scripts/version.mjs bump                push workflow only: commits and pushes to main
//   node .github/scripts/version.mjs release [version]   Release workflow only: commits and pushes to main
import { execFileSync } from 'node:child_process';
import { appendFileSync, readFileSync, writeFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const BUILDSPEC = 'buildspec.json';
const CHANGELOG = 'CHANGELOG.md';
// Files that end up in the plugin or its archives: only changes here get a new version.
const PLUGIN_PATHS = /^(src|data|cmake|deps|packaging)\/|^(CMakeLists\.txt|CMakePresets\.json|buildspec\.json)$/;
// Files where a change is often visible to users: a pull request gets a changelog reminder.
const USER_VISIBLE_PATHS = /^(src|data|packaging)\//;
// The plugin version is the only "version" at this indent; the dependencies' versions are deeper.
const VERSION_LINE = /^( {4}"version": ")([^"]*)(")/m;
// Versions up to this one came out before releases on GitHub: their changelog sections are history.
const LAST_BEFORE_RELEASES = '0.37.0';

export function parse(version) {
	const m = /^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$/.exec(version);
	if (!m) throw new Error(`"${version}" is not a version like 0.38.0`);
	return m.slice(1).map(Number);
}

export function compare(a, b) {
	const [x, y] = [parse(a), parse(b)];
	return x[0] - y[0] || x[1] - y[1] || x[2] - y[2];
}

export function nextPatch(version) {
	const [major, minor, patch] = parse(version);
	return `${major}.${minor}.${patch + 1}`;
}

export function readVersion(buildspec) {
	const m = VERSION_LINE.exec(buildspec);
	if (!m) throw new Error(`no "version" line in ${BUILDSPEC}`);
	return m[2];
}

export function writeVersion(buildspec, version) {
	parse(version);
	readVersion(buildspec);
	return buildspec.replace(VERSION_LINE, `$1${version}$3`);
}

const highest = (versions) => versions.reduce((max, v) => (compare(max, v) > 0 ? max : v));

// The version to release. `released`: versions that have a tag or a release, drafts included.
export function pickRelease(current, requested, released) {
	const last = released.length ? highest(released) : null;
	if (!requested) return last && compare(current, last) <= 0 ? nextPatch(last) : current;
	parse(requested);
	if (released.includes(requested)) {
		throw new Error(`${requested} already has a release or a tag (delete its draft to make it again)`);
	}
	if (last && compare(requested, last) < 0) throw new Error(`${requested} is lower than the last release, ${last}`);
	if (compare(requested, current) < 0) throw new Error(`${requested} is lower than the version in main, ${current}`);
	return requested;
}

function splitChangelog(text) {
	const [intro, ...rest] = text.split(/^(?=## )/m);
	const sections = rest.map((s) => {
		const [heading] = s.split('\n', 1);
		return { heading: heading.slice(3).trim(), body: s.slice(heading.length).trim() };
	});
	return { intro, sections };
}

const versionOf = (section) => /^(\d+\.\d+\.\d+) — /.exec(section.heading)?.[1];

// Moves the "Unreleased" entries under a "<version> — <date>" heading and leaves "Unreleased" empty.
// Sections of versions that never came out (their draft was deleted) are joined into the new one.
export function releaseChangelog(text, version, date, released) {
	const { intro, sections } = splitChangelog(text);
	const [unreleased, ...rest] = sections;
	if (unreleased?.heading !== 'Unreleased') throw new Error(`${CHANGELOG}: the first section must be "## Unreleased"`);
	const bodies = [unreleased.body];
	const last = highest([LAST_BEFORE_RELEASES, ...released]);
	while (rest.length && versionOf(rest[0]) && compare(versionOf(rest[0]), last) > 0) bodies.push(rest.shift().body);
	const body = bodies.filter(Boolean).join('\n');
	if (!body) return text;
	const all = [{ heading: 'Unreleased', body: '' }, { heading: `${version} — ${date}`, body }, ...rest];
	return intro + all.map((s) => `## ${s.heading}\n${s.body && s.body + '\n'}`).join('\n');
}

export function releaseNotes(text, version) {
	const section = splitChangelog(text).sections.find((s) => versionOf(s) === version);
	return section?.body || 'No changes you would notice: only internal ones.';
}

// What the pull request check says. Errors fail the check, warnings do not.
export function checkPullRequest(files, before, after) {
	const messages = [];
	if (after !== before) {
		try {
			messages.push(
				compare(after, before) < 0
					? { level: 'error', file: BUILDSPEC, text: `The version goes down from ${before} to ${after}.` }
					: {
							level: 'warning',
							file: BUILDSPEC,
							text:
								`This pull request sets the version to ${after}, and it stays as it is after the merge. ` +
								`If you did not mean to, change it back to ${before}: the version goes up by itself.`,
						}
			);
		} catch (e) {
			messages.push({ level: 'error', file: BUILDSPEC, text: `${e.message}. Numbers for local builds are not committed.` });
		}
	}
	if (files.some((f) => USER_VISIBLE_PATHS.test(f)) && !files.includes(CHANGELOG)) {
		messages.push({
			level: 'warning',
			file: CHANGELOG,
			text: 'If users will see this change, add a line under "Unreleased" in CHANGELOG.md. Internal changes need none.',
		});
	}
	return messages;
}

export const needsBump = (files) => files.some((f) => PLUGIN_PATHS.test(f));

const git = (...args) => execFileSync('git', args, { encoding: 'utf8' }).trim();
const lines = (s) => s.split('\n').filter(Boolean);
const read = (file) => readFileSync(file, 'utf8');

function output(values) {
	const text = Object.entries(values).map(([k, v]) => `${k}=${v}\n`).join('');
	process.stdout.write(text);
	if (process.env.GITHUB_OUTPUT) appendFileSync(process.env.GITHUB_OUTPUT, text);
}

// Runs `change` on the newest main and pushes the result as one commit. If main moved meanwhile, the
// push is refused and everything is worked out again. `change` returns the version.
function commitToMain(change) {
	if (!process.env.GITHUB_ACTIONS) throw new Error('this command pushes to main and runs only in GitHub Actions');
	for (let attempt = 1; ; attempt++) {
		git('fetch', '--quiet', 'origin', 'main');
		git('checkout', '--quiet', '--force', '--detach', 'FETCH_HEAD');
		const version = change();
		if (git('status', '--porcelain', '--', BUILDSPEC, CHANGELOG)) {
			git('commit', '--quiet', '-m', `Version ${version}`, '--', BUILDSPEC, CHANGELOG);
			try {
				git('push', '--quiet', 'origin', 'HEAD:refs/heads/main');
			} catch (e) {
				if (attempt === 5) throw e;
				continue;
			}
		}
		return output({ version, sha: git('rev-parse', 'HEAD') });
	}
}

function bump() {
	const buildspec = read(BUILDSPEC);
	const version = readVersion(buildspec);
	// The last commit of main (a merge counts as one) that changed the version: everything up to it has
	// its number, and a version set by hand in a pull request stays.
	const last = git('log', '-1', '--first-parent', '-m', '--format=%H', `-G^ {4}"version":`, '--', BUILDSPEC);
	if (!needsBump(lines(git('diff', '--name-only', last, 'HEAD')))) return version;
	const next = nextPatch(version);
	writeFileSync(BUILDSPEC, writeVersion(buildspec, next));
	return next;
}

function release(requested) {
	const released = lines(process.env.RELEASED ?? '').filter((v) => /^\d+\.\d+\.\d+$/.test(v));
	const buildspec = read(BUILDSPEC);
	const version = pickRelease(readVersion(buildspec), requested, released);
	writeFileSync(BUILDSPEC, writeVersion(buildspec, version));
	const today = new Date().toISOString().slice(0, 10);
	writeFileSync(CHANGELOG, releaseChangelog(read(CHANGELOG), version, today, released));
	return version;
}

function check(base) {
	const from = git('merge-base', base, 'HEAD');
	const files = lines(git('diff', '--name-only', from));
	const messages = checkPullRequest(files, readVersion(git('show', `${from}:${BUILDSPEC}`)), readVersion(read(BUILDSPEC)));
	for (const { level, file, text } of messages) {
		console.log(process.env.GITHUB_ACTIONS ? `::${level} file=${file}::${text}` : `${level}: ${text}`);
	}
	if (!messages.length) console.log('Version and changelog: nothing to add.');
	if (process.env.GITHUB_STEP_SUMMARY) {
		appendFileSync(process.env.GITHUB_STEP_SUMMARY, messages.map((m) => `- **${m.level}**: ${m.text}\n`).join(''));
	}
	if (messages.some((m) => m.level === 'error')) process.exitCode = 1;
}

const commands = {
	check: (base = 'origin/main') => check(base),
	set: (version) => writeFileSync(BUILDSPEC, writeVersion(read(BUILDSPEC), version ?? '')),
	notes: (version) => console.log(releaseNotes(read(CHANGELOG), version)),
	bump: () => commitToMain(bump),
	release: (version = '') => commitToMain(() => release(version.trim())),
};

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
	const [command, ...args] = process.argv.slice(2);
	try {
		if (!Object.hasOwn(commands, command ?? '')) throw new Error(`commands: ${Object.keys(commands).join(', ')}`);
		process.chdir(git('rev-parse', '--show-toplevel'));
		commands[command](...args);
	} catch (e) {
		console.error(process.env.GITHUB_ACTIONS ? `::error::${e.message}` : `error: ${e.message}`);
		process.exitCode = 1;
	}
}
