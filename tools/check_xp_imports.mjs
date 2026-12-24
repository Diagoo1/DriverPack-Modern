// SPDX-License-Identifier: GPL-3.0-or-later
// Windows refuses to start a program that needs one function it does not have. This compares
// every imported function with the reviewed list of functions present in Windows XP.
// Usage: node tools/check_xp_imports.mjs program.exe [helper.exe …]   (exit 1 on a problem)
import fs from 'fs';
import path from 'path';
import { fileURLToPath } from 'url';
const list = path.join(path.dirname(fileURLToPath(import.meta.url)), 'xp_imports.txt');
export function imports(file) {
  const b = fs.readFileSync(file), pe = b.readUInt32LE(0x3c);
  if (b.toString('latin1', pe, pe + 4) !== 'PE\0\0') throw new Error('not a Windows program: ' + file);
  const optional = pe + 24, wide = b.readUInt16LE(optional) === 0x20b, sections = b.readUInt16LE(pe + 6);
  const first = optional + b.readUInt16LE(pe + 20);
  const at = rva => {
    for (let i = 0; i < sections; ++i) {
      const s = first + i * 40, start = b.readUInt32LE(s + 12);
      if (rva >= start && rva < start + Math.max(b.readUInt32LE(s + 8), b.readUInt32LE(s + 16))) return rva - start + b.readUInt32LE(s + 20);
    }
    throw new Error('bad address in ' + file);
  };
  const text = o => b.toString('latin1', o, b.indexOf(0, o)), names = [];
  const table = b.readUInt32LE(optional + (wide ? 112 : 96) + 8), size = wide ? 8 : 4;
  for (let d = at(table); b.readUInt32LE(d + 12); d += 20) {
    const dll = text(at(b.readUInt32LE(d + 12))).toLowerCase();
    for (let t = at(b.readUInt32LE(d) || b.readUInt32LE(d + 16)); ; t += size) {
      const low = b.readUInt32LE(t), high = wide ? b.readUInt32LE(t + 4) : low;
      if (!low && !(wide && high)) break;
      names.push(dll + ' ' + (high >>> 31 ? '#' + (low & 0xffff) : text(at(low) + 2)));
    }
  }
  return { names, wide, system: b.readUInt16LE(optional + 48) * 100 + b.readUInt16LE(optional + 50) };
}
const known = new Set(fs.existsSync(list) ? fs.readFileSync(list, 'utf8').split(/\r?\n/).filter(x => x && !x.startsWith('#')) : []);
let bad = 0;
for (const file of process.argv.slice(2)) {
  const found = imports(file), missing = found.names.filter(n => !known.has(n));
  if (found.system > (found.wide ? 502 : 501)) { ++bad; console.log(`${file}: needs Windows ${found.system / 100}`); }
  for (const name of missing) { ++bad; console.log(`${file}: not on the Windows XP list: ${name}`); }
  if (!missing.length) console.log(`${path.basename(file)}: all ${found.names.length} Windows functions exist in XP`);
}
process.exit(bad ? 1 : 0);
