/** Serverless adapter for the original C compiler; only presentation/API code is JS. */
import { spawn } from 'node:child_process';
import { mkdtemp, writeFile, readFile, rm, access } from 'node:fs/promises';
import { constants } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { performance } from 'node:perf_hooks';

const MAX_SOURCE = 128 * 1024;
const MAX_OUTPUT = 256 * 1024;
const TIMEOUT_MS = 7000;
const FLAGS = Object.freeze({
  check: '--check', tokens: '--dump-tokens', ast: '--dump-ast',
  symbols: '--dump-symbols', ir: '--dump-ir', llvm: '--emit-backend-ir'
});
const BINARY = path.resolve(process.cwd(), 'bin', 'cminorcc');

function fail(res, status, error) {
  res.status(status).json({ ok: false, error, output: error, exit_code: 1, elapsed_ms: 0, truncated: false });
}
async function getBody(req) {
  if (Buffer.isBuffer(req.body)) return req.body;
  if (typeof req.body === 'string') return Buffer.from(req.body, 'utf8');
  if (req.body !== undefined && req.body !== null) return null;
  const chunks = [];
  let total = 0;
  for await (const chunk of req) {
    total += chunk.length;
    if (total > MAX_SOURCE) return Buffer.alloc(MAX_SOURCE + 1);
    chunks.push(Buffer.from(chunk));
  }
  return Buffer.concat(chunks);
}
async function runCompiler(args) {
  return new Promise((resolve, reject) => {
    const child = spawn(BINARY, args, { stdio: ['ignore', 'pipe', 'pipe'], env: { ...process.env, LC_ALL: 'C' } });
    const fragments = [];
    let size = 0, truncated = false, timedOut = false, settled = false;
    const onData = data => {
      if (size < MAX_OUTPUT) {
        fragments.push(data.subarray(0, MAX_OUTPUT - size));
        size += Math.min(data.length, MAX_OUTPUT - size);
      }
      if (size >= MAX_OUTPUT) truncated = true;
    };
    child.stdout.on('data', onData);
    child.stderr.on('data', onData);
    const timer = setTimeout(() => { timedOut = true; child.kill('SIGKILL'); }, TIMEOUT_MS);
    child.on('error', error => {
      clearTimeout(timer);
      if (!settled) { settled = true; reject(error); }
    });
    child.on('close', code => {
      clearTimeout(timer);
      if (settled) return;
      settled = true;
      const output = Buffer.concat(fragments).toString('utf8');
      resolve({ code: timedOut ? 124 : (code ?? 1), output: timedOut ? `${output}\nCompiler exceeded the 7-second execution limit.` : output, truncated });
    });
  });
}

export default async function handler(req, res) {
  res.setHeader('Cache-Control', 'no-store');
  if (req.method !== 'POST') return fail(res, 405, 'Method not allowed.');
  const stage = Array.isArray(req.query?.stage) ? req.query.stage[0] : req.query?.stage;
  if (typeof stage !== 'string' || !(stage in FLAGS || stage === 'assembly')) return fail(res, 400, 'Unknown compiler stage.');
  if (stage === 'assembly') return fail(res, 422, 'Assembly generation requires LLVM llc on Linux. The hosted Vercel environment supports the other compiler stages; use the local Linux/Docker backend for .s files.');
  if (!String(req.headers?.['content-type'] || '').toLowerCase().startsWith('text/plain')) return fail(res, 415, 'Send source code as text/plain.');
  const body = await getBody(req);
  if (!body) return fail(res, 400, 'The request must contain plain text C Minor source.');
  if (body.length > MAX_SOURCE) return fail(res, 413, 'Source file exceeds 128 KiB limit.');
  if (body.includes(0)) return fail(res, 400, 'NUL bytes are not allowed.');
  try { await access(BINARY, constants.X_OK); }
  catch { return fail(res, 503, 'C compiler binary is missing from the deployment. Check the Vercel build logs.'); }

  let folder;
  try {
    folder = await mkdtemp(path.join(os.tmpdir(), 'cminor-'));
    const sourcePath = path.join(folder, 'main.cm');
    await writeFile(sourcePath, body, { mode: 0o600 });
    const start = performance.now();
    const result = await runCompiler([FLAGS[stage], sourcePath]);
    const elapsed = Math.round(performance.now() - start);
    return res.status(200).json({
      ok: result.code === 0, exit_code: result.code, elapsed_ms: elapsed,
      truncated: result.truncated,
      output: result.output.replaceAll(sourcePath, 'main.cm') || (result.code === 0 ? 'Compilation completed successfully.' : 'Compiler failed.')
    });
  } catch (error) {
    console.error('C Minor compiler invocation failed:', error);
    return fail(res, 500, 'Compiler execution failed. Check the deployment Function Logs.');
  } finally {
    if (folder) await rm(folder, { recursive: true, force: true }).catch(() => {});
  }
}
