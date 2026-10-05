// Derives BWGame field offsets from src-rom/game-logic.h so harnesses never
// drift when a field is added. SDCC packs struct members without padding; the
// boot checks in the harnesses fail loudly if that ever changes.
import fs from "node:fs";

export function parseGameOffsets(headerPath) {
  const source = fs.readFileSync(headerPath, "utf8");
  const body = source.match(/typedef struct BWGame \{([\s\S]*?)\} BWGame;/);
  if (!body) throw new Error("BWGame struct not found in game-logic.h");

  /* Resolve array lengths like [BW_TERRAIN_PATCH_MAX] or [BW_PASSWORD_LEN + 1u]. */
  const constants = {};
  for (const define of source.matchAll(/#define\s+(\w+)\s+(\d+)u?/g)) {
    constants[define[1]] = Number(define[2]);
  }
  const resolveLength = (expression) => {
    const substituted = expression.replace(/(\d+)[uU]\b/g, "$1").replace(/[A-Za-z_]\w*/g, (name) => {
      if (!(name in constants)) throw new Error(`unknown constant ${name} in array length`);
      return String(constants[name]);
    });
    const value = Function(`"use strict"; return (${substituted});`)();
    if (!Number.isFinite(value) || value <= 0) throw new Error(`bad array length ${expression}`);
    return value;
  };

  const offsets = {};
  let offset = 0;
  for (const line of body[1].split("\n")) {
    const match = line.match(/^\s*(uint8_t|uint16_t|uint32_t|char|BWHandle)\s+(\w+)(?:\[([^\]]+)\])?;/);
    if (!match) continue;
    const [, type, name, lengthExpression] = match;
    const elementSize = type === "uint8_t" || type === "char" ? 1 : type === "uint32_t" ? 4 : 2;
    const length = lengthExpression ? resolveLength(lengthExpression) : 1;
    offsets[name] = offset;
    offset += elementSize * length;
  }
  return offsets;
}
