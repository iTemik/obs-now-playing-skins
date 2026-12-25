// SPDX-License-Identifier: GPL-2.0-or-later
// .github/scripts/version.mjs: version numbers, the changelog, and the commits it makes in main.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import * as v from '../.github/scripts/version.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const script = join(root, '.github/scripts/version.mjs');
const spec = (version, obs = '31.1.1') =>
	`{\n    "dependencies": {\n        "obs-studio": {\n            "version": "${obs}"\n        }\n    },\n    "version": "${version}",\n    "author": "a"\n}\n`;
const log = (unreleased) => `# Changelog\n\nIntro.\n\n## Unreleased\n${unreleased}\n## 0.37.0 — 2026-11-24\n- Old\n`;

test('versions compare by number and only X.Y.Z is accepted', () => {
	assert.equal(v.nextPatch('0.37.9'), '0.37.10');
	assert.ok(v.compare('0.37.10', '0.37.9') > 0);
	assert.ok(v.compare('1.0.0', '0.99.99') > 0);
	for (const bad of ['', '1.0', '0.37.2.1', '1.0.0-rc1', 'v1.0.0', '01.0.0', '1.0.0\n', '$(id)']) {
		assert.throws(() => v.parse(bad), /not a version/, bad);
	}
});

test('only the plugin version in buildspec.json changes', () => {
	assert.equal(v.writeVersion(spec('0.37.2'), '0.38.0'), spec('0.38.0'));
	const real = readFileSync(join(root, 'buildspec.json'), 'utf8');
	assert.equal(v.readVersion(real), JSON.parse(real).version);
	assert.equal(JSON.parse(v.writeVersion(real, '9.8.7')).version, '9.8.7');
});

test('release version: empty takes the current one, or the next if it is out', () => {
	assert.equal(v.pickRelease('0.37.2', '', []), '0.37.2');
	assert.equal(v.pickRelease('0.37.5', '', ['0.37.2']), '0.37.5');
	assert.equal(v.pickRelease('0.37.2', '', ['0.37.1', '0.37.2']), '0.37.3');
	assert.equal(v.pickRelease('0.37.5', '1.0.0', ['0.37.2']), '1.0.0');
	assert.throws(() => v.pickRelease('0.37.5', '0.37.4', []), /lower than the version in main/);
	assert.throws(() => v.pickRelease('0.37.5', '0.37.2', ['0.37.2']), /already has a release/);
	assert.throws(() => v.pickRelease('0.37.5', '1.0', []), /not a version/);
});

test('release moves the Unreleased entries under the version', () => {
	const out = v.releaseChangelog(log('- New\n  two lines\n'), '0.38.0', '2026-12-25', []);
	assert.equal(
		out,
		'# Changelog\n\nIntro.\n\n## Unreleased\n\n## 0.38.0 — 2026-12-25\n- New\n  two lines\n\n## 0.37.0 — 2026-11-24\n- Old\n'
	);
	assert.equal(v.releaseNotes(out, '0.38.0'), '- New\n  two lines');
	// nothing new for users: no empty section
	assert.equal(v.releaseChangelog(out, '0.38.1', '2026-12-26', ['0.38.0']), out);
	assert.match(v.releaseNotes(out, '0.38.1'), /internal/);
	assert.throws(() => v.releaseChangelog('# C\n\n## 0.1.0 — x\n', '0.2.0', 'd', []), /Unreleased/);
});

test('a version whose draft was deleted is joined into the next release', () => {
	const first = v.releaseChangelog(log('- New\n'), '0.38.0', '2026-12-25', ['0.37.2']);
	const fixed = first.replace('## Unreleased\n', '## Unreleased\n- Fix\n');
	const out = v.releaseChangelog(fixed, '0.38.1', '2026-12-26', ['0.37.2']);
	assert.equal(v.releaseNotes(out, '0.38.1'), '- Fix\n- New');
	assert.ok(!out.includes('0.38.0 —'));
	assert.ok(out.includes('- Old'));
});

test("this repository's changelog can be released", () => {
	const text = readFileSync(join(root, 'CHANGELOG.md'), 'utf8').replaceAll('\r\n', '\n');
	const released = [...text.matchAll(/^## (\d+\.\d+\.\d+) — \d{4}-\d\d-\d\d$/gm)].map((m) => m[1]);
	assert.equal(released.length, text.match(/^## /gm).length - 1, 'every heading but Unreleased is "version — date"');
	const added = text.replace('## Unreleased\n', '## Unreleased\n- Test entry\n');
	const out = v.releaseChangelog(added, '99.0.0', '2026-12-25', released);
	assert.match(v.releaseNotes(out, '99.0.0'), /^- Test entry/);
});

test('pull request check', () => {
	const levels = (...a) => v.checkPullRequest(...a).map((m) => `${m.level} ${m.file}`);
	assert.deepEqual(levels(['README.md', 'tests/x.cpp'], '0.37.2', '0.37.2'), []);
	assert.deepEqual(levels(['src/dock.cpp', 'CHANGELOG.md'], '0.37.2', '0.37.2'), []);
	assert.deepEqual(levels(['src/dock.cpp'], '0.37.2', '0.37.2'), ['warning CHANGELOG.md']);
	assert.deepEqual(levels(['buildspec.json'], '0.37.2', '0.38.0'), ['warning buildspec.json']);
	assert.deepEqual(levels(['buildspec.json'], '0.37.2', '0.37.1'), ['error buildspec.json']);
	assert.deepEqual(levels(['buildspec.json'], '0.37.2', '0.37.2.1'), ['error buildspec.json']);
});

test('bump and release commit to main', (t) => {
	const dir = mkdtempSync(join(tmpdir(), 'np-version-'));
	t.after(() => rmSync(dir, { recursive: true, force: true }));
	const remote = join(dir, 'remote.git');
	const work = join(dir, 'work');
	const ci = join(dir, 'ci');
	const who = { GIT_AUTHOR_NAME: 't', GIT_AUTHOR_EMAIL: 't@t', GIT_COMMITTER_NAME: 't', GIT_COMMITTER_EMAIL: 't@t' };
	const env = { ...process.env, ...who, GITHUB_ACTIONS: 'true', GITHUB_OUTPUT: '', GITHUB_STEP_SUMMARY: '' };
	const git = (cwd, ...args) => execFileSync('git', args, { cwd, env, encoding: 'utf8' }).trim();
	const run = (args, extra = {}) =>
		execFileSync(process.execPath, [script, ...args], { cwd: ci, env: { ...env, ...extra }, encoding: 'utf8' });
	const mainFile = (file) => git(remote, 'show', `main:${file}`);
	const version = () => JSON.parse(mainFile('buildspec.json')).version;
	const commits = () => Number(git(remote, 'rev-list', '--count', 'main'));
	const merge = (files) => {
		git(work, 'pull', '-q', 'origin', 'main');
		git(work, 'checkout', '-q', '-b', 'pr');
		// one commit per file, so a version set by hand is not the last commit of its branch
		for (const [name, text] of Object.entries(files)) {
			mkdirSync(dirname(join(work, name)), { recursive: true });
			writeFileSync(join(work, name), text);
			git(work, 'add', '.');
			git(work, 'commit', '-q', '-m', name);
		}
		git(work, 'checkout', '-q', 'main');
		git(work, 'merge', '-q', '--no-ff', '--no-edit', 'pr');
		git(work, 'branch', '-q', '-D', 'pr');
		git(work, 'push', '-q', 'origin', 'main');
	};

	git(dir, 'init', '-q', '--bare', '-b', 'main', remote);
	git(dir, 'init', '-q', '-b', 'main', work);
	git(work, 'config', 'core.autocrlf', 'false');
	git(work, 'remote', 'add', 'origin', remote);
	writeFileSync(join(work, 'buildspec.json'), spec('0.37.2'));
	writeFileSync(join(work, 'CHANGELOG.md'), log(''));
	git(work, 'add', '.');
	git(work, 'commit', '-q', '-m', 'first');
	git(work, 'push', '-q', 'origin', 'main');
	git(dir, 'clone', '-q', '-c', 'core.autocrlf=false', remote, ci);

	merge({ 'README.md': 'docs' });
	const before = commits();
	run(['bump']);
	assert.equal(version(), '0.37.2', 'docs only: same version');
	assert.equal(commits(), before);

	merge({ 'src/a.cpp': '1' });
	assert.match(run(['bump']), /version=0\.37\.3\nsha=[0-9a-f]{40}/);
	assert.equal(version(), '0.37.3');
	run(['bump']);
	assert.equal(version(), '0.37.3', 'a second run finds nothing new');

	merge({ 'buildspec.json': spec('0.37.3', '32.0.0') });
	run(['bump']);
	assert.equal(version(), '0.37.4', "a dependency's version is not the plugin's");

	merge({ 'buildspec.json': spec('0.40.0'), 'src/a.cpp': '2', 'CHANGELOG.md': log('- New\n') });
	run(['bump']);
	assert.equal(version(), '0.40.0', 'set by hand in a pull request: kept');

	run(['release', ''], { RELEASED: '0.37.2' });
	assert.equal(version(), '0.40.0');
	assert.match(mainFile('CHANGELOG.md'), /## Unreleased\n\n## 0\.40\.0 — \d{4}-\d\d-\d\d\n- New\n/);
	assert.equal(run(['notes', '0.40.0']).trim(), '- New');

	run(['release', '1.0.0'], { RELEASED: '0.37.2\n0.40.0' });
	assert.equal(version(), '1.0.0');
	assert.throws(() => run(['release', '0.9.0'], { RELEASED: '1.0.0' }));
	assert.equal(version(), '1.0.0');
});
