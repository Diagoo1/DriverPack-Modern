// Usage: node tools/i18n_coverage.mjs [--check]
// Measures how much of the interface each language covers and stores it in i18n/index.json.
// Interface text is every English literal that is paired with its Arabic text in src/.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const literal = String.raw`(?:"(?:[^"\\]|\\.)*"\s*)+`;
const pair = new RegExp(String.raw`(${literal})\)?\s*,\s*(?:QString::fromUtf8\(|QStringLiteral\()?\s*(${literal})`, 'g');
const value = source => [...source.matchAll(/"((?:[^"\\]|\\.)*)"/g)]
  .map(m => m[1].replace(/\\n/g, '\n').replace(/\\"/g, '"').replace(/\\\\/g, '\\')).join('');
const texts = new Set();
for (const name of fs.readdirSync(path.join(root, 'src')).filter(n => /\.(cpp|h)$/.test(n))) {
  const source = fs.readFileSync(path.join(root, 'src', name), 'utf8');
  pair.lastIndex = 0;
  for (let m; (m = pair.exec(source));) {
    const english = value(m[1]), other = value(m[2]);
    if (/[\u0600-\u06ff]/.test(other) && /[A-Za-z]{2}/.test(english) && !/[\u0600-\u06ff]/.test(english)) texts.add(english);
    else pair.lastIndex = m.index + m[1].length; // The second literal may start the next pair.
  }
  // Texts kept in two parallel lists: en[] with the English and ar[] with the Arabic.
  for (const list of source.matchAll(/const char \*en\[\] = \{([^}]*)\}/g))
    for (const word of list[1].match(/"(?:[^"\\]|\\.)*"/g)) texts.add(value(word));
}
const file = path.join(root, 'i18n', 'index.json');
const raw = fs.readFileSync(file, 'utf8');
const index = JSON.parse(raw);
for (const locale of index.locales) {
  const messages = JSON.parse(fs.readFileSync(path.join(root, 'i18n', locale.id + '.json'), 'utf8')).messages;
  const covered = [...texts].filter(t => messages[t] || messages[t.trim()]).length;
  // English is the source text and Arabic is written next to it.
  locale.coverage = ['english', 'arabic'].includes(locale.id) ? 100 : Math.floor(100 * covered / texts.size);
}
const next = JSON.stringify(index, null, 2) + '\n';
const same = JSON.stringify(JSON.parse(raw)) === JSON.stringify(index);
console.log(`${texts.size} texts;`, index.locales.map(l => `${l.id} ${l.coverage}`).join(', '));
if (process.argv.includes('--check')) process.exit(same ? 0 : 1);
if (!same) fs.writeFileSync(file, raw.includes('\r\n') ? next.replace(/\n/g, '\r\n') : next);
