// Formats only the file Claude just edited. Never blocks: any problem is ignored.
import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { join, relative, isAbsolute } from 'node:path';
const root = process.env.CLAUDE_PROJECT_DIR ?? process.cwd();
let file;
try { file = JSON.parse(readFileSync(0, 'utf8')).tool_input?.file_path; } catch { process.exit(0); }
const inside = file && !relative(root, file).startsWith('..') && !isAbsolute(relative(root, file));
if (inside && /\.(cpp|hpp)$/.test(file)) {
  try { execFileSync('clang-format', ['-i', file], { cwd: root, stdio: 'ignore' }); } catch {}
}
