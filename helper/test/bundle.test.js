'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const B = require('../../tools/make_helper_bundle.js');

test('the script stored for the web editor matches the helper files', () => {
  assert.equal(fs.readFileSync(B.OUT, 'utf8'), B.build(), 'run: node tools/make_helper_bundle.js');
});

const isRoot = process.getuid?.() === 0;

test('the setup script refuses to run as root', { skip: !isRoot && 'needs root' }, () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'buddy-root-'));
  fs.writeFileSync(path.join(dir, 'setup.sh'), B.build());
  assert.throws(() => execFileSync('bash', [path.join(dir, 'setup.sh')], { env: { ...process.env, DESK_BUDDY_DIR: path.join(dir, 'x') }, stdio: 'pipe' }), /without sudo/);
  assert.equal(fs.existsSync(path.join(dir, 'x')), false);
});

test('the setup script writes a working helper, then removes it', { skip: isRoot && 'needs a normal user' }, () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'buddy-bundle-'));
  const script = path.join(dir, 'setup.sh');
  const config = JSON.stringify({ token: 'abcdef0123456789abcdef01' });
  const actions = JSON.stringify({ hi: { type: 'open', app: "O'Brien $(whoami) `id`" } });
  const put = (n, t) => `cat > "$DIR/${n}" <<'DESKBUDDY_EOF'\n${t}\nDESKBUDDY_EOF\n`;
  fs.writeFileSync(script, B.build().replace(B.CONFIG_MARK, () => put('config.json', config) + put('actions.json', actions)));
  const env = { ...process.env, DESK_BUDDY_DIR: path.join(dir, 'install') };
  const out = execFileSync('bash', [script, '--no-start'], { env }).toString();
  assert.match(out, /1 action\(s\) OK/);
  assert.equal(fs.readFileSync(path.join(env.DESK_BUDDY_DIR, 'actions.json'), 'utf8'), actions + '\n');   // nothing was expanded
  assert.equal(fs.statSync(path.join(env.DESK_BUDDY_DIR, 'config.json')).mode & 0o777, 0o600);
  fs.rmSync(path.join(env.DESK_BUDDY_DIR, 'install-launchagent.sh'));     // there is no launchctl here
  execFileSync('bash', [script, '--uninstall'], { env });
  assert.equal(fs.existsSync(env.DESK_BUDDY_DIR), false);
});
