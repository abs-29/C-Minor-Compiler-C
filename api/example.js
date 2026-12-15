import { readFile } from 'node:fs/promises';
import path from 'node:path';
const NAMES = new Set(['B1_precedence.cm', 'B2_recursion.cm', 'B3_loops.cm', 'B4_void_calls.cm']);
export default async function handler(req, res) {
  if (req.method !== 'GET') return res.status(405).json({ error: 'Method not allowed' });
  const name = Array.isArray(req.query?.name) ? req.query.name[0] : req.query?.name;
  if (!NAMES.has(name)) return res.status(400).json({ error: 'Unknown example' });
  try {
    const content = await readFile(path.resolve(process.cwd(), 'examples', name), 'utf8');
    res.setHeader('Content-Type', 'text/plain; charset=utf-8');
    res.setHeader('Cache-Control', 'public, max-age=3600');
    return res.status(200).send(content);
  } catch {
    return res.status(500).json({ error: 'Example source missing from deployment' });
  }
}
