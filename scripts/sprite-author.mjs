/* Author sprites as 8-row character grids; emit TILE2 byte arrays.
 *  '.' / ' ' = color 0 (transparent on sprites, white on BG)
 *  '1'       = color 1 (light grey)
 *  '2'       = color 2 (dark grey)
 *  '3' / '#' = color 3 (black)
 * Each grid is 8 columns wide and 8 rows tall. Output: 16-byte TILE2 entries.
 */

function bytesForRow(row) {
  let p0 = 0, p1 = 0;
  for (let x = 0; x < 8; x++) {
    const ch = row[x] ?? ".";
    let v;
    if (ch === "." || ch === " ") v = 0;
    else if (ch === "1") v = 1;
    else if (ch === "2") v = 2;
    else if (ch === "3" || ch === "#") v = 3;
    else throw new Error(`bad char "${ch}" in row "${row}"`);
    const bit = 7 - x;
    if (v & 1) p0 |= 1 << bit;
    if (v & 2) p1 |= 1 << bit;
  }
  return [p0, p1];
}

export function tileBytes(rows) {
  if (rows.length !== 8) throw new Error(`tile must be 8 rows (got ${rows.length})`);
  const bytes = [];
  for (const row of rows) bytes.push(...bytesForRow(row));
  return bytes;
}

export function fmtTile(rows, label) {
  const bytes = tileBytes(rows);
  const hex = bytes.map((b) => `0x${b.toString(16).padStart(2, "0")}`).join(",");
  return `    TILE2(${hex}),${label ? ` /* ${label} */` : ""}`;
}

if (process.argv[1] && process.argv[1].endsWith("sprite-author.mjs")) {
  // demo
  const rows = [
    "...##...",
    "..####..",
    ".######.",
    "########",
    "########",
    ".######.",
    "..####..",
    "...##...",
  ];
  console.log(fmtTile(rows, "demo diamond"));
}
