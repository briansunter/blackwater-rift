import childProcess from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";

const root = process.cwd();
const outDir = path.join(root, "artifacts", "art");
const binDir = path.join(root, "test-artifacts");
const exporterBin = path.join(binDir, "export-art");
const assetsPath = path.join(root, "src-rom", "assets.c");

const palette = [
  [248, 248, 232, 255],
  [170, 178, 154, 255],
  [82, 92, 82, 255],
  [18, 20, 18, 255],
];

const stageSlugs = [
  "sunken-docks",
  "glass-reef",
  "bone-canal",
  "ash-flats",
  "night-relay",
  "rift-heart",
];

function ensureDir(dir) {
  fs.mkdirSync(dir, { recursive: true });
}

function compileExporter() {
  ensureDir(binDir);
  const cc = process.env.HOST_CC || "cc";
  childProcess.execFileSync(
    cc,
    [
      "-std=c99",
      "-Wall",
      "-Wextra",
      "-Wno-unused-parameter",
      "-O0",
      "-g",
      "-Isrc-rom",
      "-o",
      exporterBin,
      "tools/export_art.c",
      "src-rom/game-logic.c",
      "src-rom/enemies.c",
      "src-rom/bosses.c",
      "src-rom/password.c",
    ],
    { cwd: root, stdio: "inherit" },
  );
}

function parseNumber(value) {
  const trimmed = value.trim();
  if (trimmed.startsWith("0x") || trimmed.startsWith("0X")) {
    return Number.parseInt(trimmed, 16);
  }
  return Number.parseInt(trimmed, 10);
}

function parseTileArray(source, symbol) {
  const escaped = symbol.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
  const match = source.match(new RegExp(`const\\s+uint8_t\\s+${escaped}\\[\\]\\s*=\\s*\\{([\\s\\S]*?)\\n\\};`));
  if (!match) throw new Error(`${symbol} was not found in assets.c`);

  const tiles = [];
  const tilePattern = /TILE(8|2)\(([^)]*)\)\s*,?\s*(?:\/\*\s*([^*]*?)\s*\*\/)?/g;
  for (const tile of match[1].matchAll(tilePattern)) {
    const macro = tile[1];
    const values = tile[2].split(",").map(parseNumber);
    const bytes = [];
    if (macro === "8") {
      if (values.length !== 8) throw new Error(`TILE8 in ${symbol} does not have 8 rows`);
      for (const value of values) {
        bytes.push(value, value);
      }
    } else {
      if (values.length !== 16) throw new Error(`TILE2 in ${symbol} does not have 16 bytes`);
      bytes.push(...values);
    }
    tiles.push({
      name: tile[3] ? tile[3].trim() : `${symbol}-${tiles.length}`,
      bytes,
      pixels: decodeTile(bytes),
    });
  }
  return tiles;
}

function decodeTile(bytes) {
  const pixels = new Uint8Array(64);
  for (let y = 0; y < 8; y++) {
    const lo = bytes[y * 2];
    const hi = bytes[y * 2 + 1];
    for (let x = 0; x < 8; x++) {
      const bit = 7 - x;
      pixels[y * 8 + x] = ((lo >> bit) & 1) | (((hi >> bit) & 1) << 1);
    }
  }
  return pixels;
}

function crc32(buffer) {
  let crc = 0xffffffff;
  for (const byte of buffer) {
    crc = crcTable[(crc ^ byte) & 0xff] ^ (crc >>> 8);
  }
  return (crc ^ 0xffffffff) >>> 0;
}

const crcTable = (() => {
  const table = new Uint32Array(256);
  for (let i = 0; i < table.length; i++) {
    let c = i;
    for (let k = 0; k < 8; k++) {
      c = (c & 1) ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    }
    table[i] = c >>> 0;
  }
  return table;
})();

function pngChunk(type, data) {
  const typeBuffer = Buffer.from(type, "ascii");
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length);
  const checksum = Buffer.alloc(4);
  checksum.writeUInt32BE(crc32(Buffer.concat([typeBuffer, data])));
  return Buffer.concat([length, typeBuffer, data, checksum]);
}

function writePng(filename, width, height, rgba) {
  const raw = Buffer.alloc((width * 4 + 1) * height);
  for (let y = 0; y < height; y++) {
    const row = y * (width * 4 + 1);
    raw[row] = 0;
    rgba.copy(raw, row + 1, y * width * 4, (y + 1) * width * 4);
  }

  const header = Buffer.alloc(13);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  header[8] = 8;
  header[9] = 6;
  header[10] = 0;
  header[11] = 0;
  header[12] = 0;

  const png = Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    pngChunk("IHDR", header),
    pngChunk("IDAT", zlib.deflateSync(raw, { level: 9 })),
    pngChunk("IEND", Buffer.alloc(0)),
  ]);
  fs.writeFileSync(filename, png);
}

function makeCanvas(width, height, shade = 0) {
  const canvas = Buffer.alloc(width * height * 4);
  const color = palette[shade];
  for (let i = 0; i < width * height; i++) {
    canvas[i * 4] = color[0];
    canvas[i * 4 + 1] = color[1];
    canvas[i * 4 + 2] = color[2];
    canvas[i * 4 + 3] = color[3];
  }
  return canvas;
}

function putPixel(canvas, width, x, y, color) {
  if (x < 0 || y < 0 || x >= width) return;
  const offset = (y * width + x) * 4;
  canvas[offset] = color[0];
  canvas[offset + 1] = color[1];
  canvas[offset + 2] = color[2];
  canvas[offset + 3] = color[3];
}

function drawTile(canvas, width, tile, dx, dy, scale, options = {}) {
  if (!tile) return;
  const { flipX = false, flipY = false, transparentZero = false } = options;
  for (let ty = 0; ty < 8; ty++) {
    for (let tx = 0; tx < 8; tx++) {
      const sx = flipX ? 7 - tx : tx;
      const sy = flipY ? 7 - ty : ty;
      const shade = tile.pixels[sy * 8 + sx];
      if (transparentZero && shade === 0) continue;
      const color = palette[shade];
      for (let py = 0; py < scale; py++) {
        for (let px = 0; px < scale; px++) {
          putPixel(canvas, width, dx + tx * scale + px, dy + ty * scale + py, color);
        }
      }
    }
  }
}

function drawGrid(canvas, width, height, step, color) {
  for (let y = 0; y < height; y += step) {
    for (let x = 0; x < width; x++) putPixel(canvas, width, x, y, color);
  }
  for (let x = 0; x < width; x += step) {
    for (let y = 0; y < height; y++) putPixel(canvas, width, x, y, color);
  }
}

function renderTileSheet(tiles, filename, columns = 16, scale = 4) {
  const cell = 8 * scale + 4;
  const rows = Math.ceil(tiles.length / columns);
  const width = columns * cell + 1;
  const height = rows * cell + 1;
  const canvas = makeCanvas(width, height, 0);
  drawGrid(canvas, width, height, cell, [82, 92, 82, 255]);
  for (let i = 0; i < tiles.length; i++) {
    const x = (i % columns) * cell + 2;
    const y = Math.floor(i / columns) * cell + 2;
    drawTile(canvas, width, tiles[i], x, y, scale);
  }
  writePng(filename, width, height, canvas);
}

function fontTileFor(char) {
  if (char >= "A" && char <= "Z") return char.charCodeAt(0) - "A".charCodeAt(0);
  if (char >= "0" && char <= "9") return 26 + char.charCodeAt(0) - "0".charCodeAt(0);
  if (char === ":") return 37;
  if (char === "-") return 38;
  if (char === "@") return 42;
  return 36;
}

function drawFontLine(canvas, width, fontTiles, text, tileY, scale) {
  const line = text.padEnd(frameWidth, " ").slice(0, frameWidth);
  for (let x = 0; x < line.length; x++) {
    drawTile(canvas, width, fontTiles[fontTileFor(line[x])], x * 8 * scale, tileY * 8 * scale, scale);
  }
}

function drawFrameBackground(canvas, width, frame, bgTiles, fontTiles, scale) {
  const themed = bgTiles.slice();
  const start = frame.stage * 3;
  themed[frame.stage === 0 || frame.stage === 2 ? 1 : 2] = stageTerrain[start];
  themed[3] = stageTerrain[start + 1];
  themed[4] = stageTerrain[start + 2];
  if (frame.activeVent) themed[11] = activeVent;
  for (let tileY = 0; tileY < frameHeight; tileY++) {
    for (let tileX = 0; tileX < frameWidth; tileX++) {
      const tileIndex = frame.map[tileY * frameWidth + tileX];
      drawTile(canvas, width, themed[tileIndex], tileX * 8 * scale, tileY * 8 * scale, scale);
    }
  }
  if (frame.hud) drawFontLine(canvas, width, fontTiles, frame.hud, 0, scale);
  if (frame.hudDetail) drawFontLine(canvas, width, fontTiles, frame.hudDetail, 1, scale);
}

function renderFrame(frame, bgTiles, fontTiles, spriteTiles, filename, scale = 4) {
  const width = frameWidth * 8 * scale;
  const height = frameHeight * 8 * scale;
  const canvas = makeCanvas(width, height, 0);

  drawFrameBackground(canvas, width, frame, bgTiles, fontTiles, scale);

  for (const sprite of frame.sprites) {
    drawTile(
      canvas,
      width,
      spriteTiles[sprite.tile],
      sprite.x * scale,
      sprite.y * scale,
      scale,
      {
        transparentZero: true,
        flipX: (sprite.flags & 0x20) !== 0,
        flipY: (sprite.flags & 0x40) !== 0,
      },
    );
  }

  writePng(filename, width, height, canvas);
}

function blit(dest, destWidth, src, srcWidth, srcHeight, dx, dy) {
  for (let y = 0; y < srcHeight; y++) {
    const srcStart = y * srcWidth * 4;
    const destStart = ((dy + y) * destWidth + dx) * 4;
    src.copy(dest, destStart, srcStart, srcStart + srcWidth * 4);
  }
}

function renderFrameToCanvas(frame, bgTiles, fontTiles, spriteTiles, scale) {
  const width = frameWidth * 8 * scale;
  const height = frameHeight * 8 * scale;
  const canvas = makeCanvas(width, height, 0);
  drawFrameBackground(canvas, width, frame, bgTiles, fontTiles, scale);
  for (const sprite of frame.sprites) {
    drawTile(canvas, width, spriteTiles[sprite.tile], sprite.x * scale, sprite.y * scale, scale, {
      transparentZero: true,
      flipX: (sprite.flags & 0x20) !== 0,
      flipY: (sprite.flags & 0x40) !== 0,
    });
  }
  return { canvas, width, height };
}

function renderContactSheet(frames, bgTiles, fontTiles, spriteTiles, filename) {
  const scale = 2;
  const gap = 6;
  const cols = 3;
  const rows = Math.ceil(frames.length / cols);
  const cellW = frameWidth * 8 * scale;
  const cellH = frameHeight * 8 * scale;
  const width = cols * cellW + (cols + 1) * gap;
  const height = rows * cellH + (rows + 1) * gap;
  const sheet = makeCanvas(width, height, 1);

  frames.forEach((frame, index) => {
    const rendered = renderFrameToCanvas(frame, bgTiles, fontTiles, spriteTiles, scale);
    const x = gap + (index % cols) * (cellW + gap);
    const y = gap + Math.floor(index / cols) * (cellH + gap);
    blit(sheet, width, rendered.canvas, rendered.width, rendered.height, x, y);
  });

  writePng(filename, width, height, sheet);
}

compileExporter();
ensureDir(outDir);

const assets = fs.readFileSync(assetsPath, "utf8");
const [activeVent] = parseTileArray(assets, "active_vent_tile");
const stageTerrain = parseTileArray(assets, "stage_terrain_tiles");
const bgTiles = parseTileArray(assets, "bg_tiles");
const fontTiles = parseTileArray(assets, "font_tiles");
const spriteTiles = parseTileArray(assets, "sprite_tiles");
const exportData = JSON.parse(childProcess.execFileSync(exporterBin, { cwd: root, encoding: "utf8" }));
const frameWidth = exportData.width;
const frameHeight = exportData.height;
const written = [];

const bgSheet = path.join(outDir, "bg-tiles.png");
const spriteSheet = path.join(outDir, "sprite-tiles.png");
renderTileSheet([...bgTiles, ...stageTerrain, activeVent], bgSheet, 14, 5);
renderTileSheet(spriteTiles, spriteSheet, 16, 4);
written.push(bgSheet, spriteSheet);

for (const frame of exportData.frames) {
  const filename = path.join(
    outDir,
    `stage-${frame.stage + 1}-${stageSlugs[frame.stage]}-${frame.view}.png`,
  );
  renderFrame(frame, bgTiles, fontTiles, spriteTiles, filename);
  written.push(filename);
}

const contact = path.join(outDir, "stage-contact-sheet.png");
renderContactSheet(exportData.frames, bgTiles, fontTiles, spriteTiles, contact);
written.push(contact);

const manifest = {
  generatedAt: new Date().toISOString(),
  source: {
    tiles: "src-rom/assets.c",
    stageMaps: "src-rom/game-logic.c via tools/export_art.c",
  },
  bgTileCount: bgTiles.length,
  spriteTileCount: spriteTiles.length,
  frames: exportData.frames.map((frame) => ({
    stage: frame.stage + 1,
    stageName: frame.stageName,
    view: frame.view,
    scrollY: frame.scrollY,
    boss: Boolean(frame.boss),
    file: path.relative(root, path.join(outDir, `stage-${frame.stage + 1}-${stageSlugs[frame.stage]}-${frame.view}.png`)),
  })),
  files: written.map((file) => path.relative(root, file)),
};
const manifestPath = path.join(outDir, "manifest.json");
fs.writeFileSync(manifestPath, `${JSON.stringify(manifest, null, 2)}\n`);
written.push(manifestPath);

for (const file of written) {
  console.log(path.relative(root, file));
}
