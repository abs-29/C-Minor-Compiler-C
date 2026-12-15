/**
 * Vercel build: compile the real C11 compiler for the hosting platform.
 * No generated C Minor source is passed to GCC: GCC only builds the compiler itself.
 */
import { execFileSync } from 'node:child_process';
import { mkdirSync, copyFileSync, chmodSync } from 'node:fs';
import { join } from 'node:path';

const cc = process.env.CC || (process.platform === 'darwin' ? 'clang' : 'gcc');
const sources = ['main', 'lexer', 'parser', 'semantics', 'ir', 'llvm'].map(name => join('src', `${name}.c`));
mkdirSync('public', { recursive: true });
mkdirSync('bin', { recursive: true });
for (const name of ['index.html', 'styles.css', 'app.js']) {
  copyFileSync(join('web', name), join('public', name));
}
const args = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Wpedantic', ...sources, '-o', join('bin', 'cminorcc')];
console.log(`Building C Minor compiler with ${cc}`);
execFileSync(cc, args, { stdio: 'inherit' });
chmodSync(join('bin', 'cminorcc'), 0o755);
console.log('Built public UI + bin/cminorcc.');
