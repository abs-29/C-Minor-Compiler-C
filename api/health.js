import { access } from 'node:fs/promises';
import { constants } from 'node:fs';
import path from 'node:path';
export default async function handler(req, res) {
  if (req.method !== 'GET') return res.status(405).json({ ok: false, error: 'Method not allowed' });
  let available = false;
  try { await access(path.resolve(process.cwd(), 'bin', 'cminorcc'), constants.X_OK); available = true; }
  catch { /* unavailable */ }
  return res.status(available ? 200 : 503).json({
    ok: available, compiler_available: available, backend_available: false,
    version: '1.0-C', hosting: 'vercel-serverless'
  });
}
