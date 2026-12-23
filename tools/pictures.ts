// Pictures for the tools that look at the game: the raw frames `grab` writes, PNG files, and sheets of frames side by side.
import fs from 'node:fs';
import zlib from 'node:zlib';

/** red, green and blue, one byte each, row after row from the top */
export interface Pic { w: number; h: number; px: Uint8Array }
export const blank = (w: number, h: number, grey = 0): Pic => ({ w, h, px: new Uint8Array(w * h * 3).fill(grey) });
export function readRaw(file: string): Pic {
  const b = fs.readFileSync(file), w = b.readUInt32LE(0), h = b.readUInt32LE(4);
  return { w, h, px: new Uint8Array(b.subarray(8, 8 + w * h * 3)) };
}
export function writePng(file: string, p: Pic) {
  const row = p.w * 3 + 1, raw = Buffer.alloc(row * p.h);
  for (let y = 0; y < p.h; y++) raw.set(p.px.subarray(y * p.w * 3, (y + 1) * p.w * 3), y * row + 1);
  const chunk = (type: string, data: Buffer) => {
    const body = Buffer.concat([Buffer.from(type, 'latin1'), data]), out = Buffer.alloc(body.length + 8);
    out.writeUInt32BE(data.length, 0); body.copy(out, 4); out.writeUInt32BE(zlib.crc32(body), body.length + 4);
    return out;
  };
  const head = Buffer.alloc(13); head.writeUInt32BE(p.w, 0); head.writeUInt32BE(p.h, 4); head.set([8, 2, 0, 0, 0], 8);
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', zlib.deflateSync(raw, { level: 6 })),
    chunk('IEND', Buffer.alloc(0))]));
}
export function crop(p: Pic, x: number, y: number, w: number, h: number): Pic {
  x = Math.max(0, Math.min(p.w - 1, Math.round(x))); y = Math.max(0, Math.min(p.h - 1, Math.round(y)));
  w = Math.max(1, Math.min(p.w - x, Math.round(w))); h = Math.max(1, Math.min(p.h - y, Math.round(h)));
  const o = blank(w, h);
  for (let j = 0; j < h; j++) o.px.set(p.px.subarray(((y + j) * p.w + x) * 3, ((y + j) * p.w + x + w) * 3), j * w * 3);
  return o;
}
/** every pixel becomes n by n pixels: for looking closely at a small part */
export function enlarge(p: Pic, n: number): Pic {
  const o = blank(p.w * n, p.h * n);
  for (let y = 0; y < o.h; y++) for (let x = 0; x < o.w; x++) for (let k = 0; k < 3; k++) o.px[(y * o.w + x) * 3 + k] = p.px[(((y / n) | 0) * p.w + ((x / n) | 0)) * 3 + k];
  return o;
}
export function paste(onto: Pic, p: Pic, x: number, y: number) {
  for (let j = 0; j < p.h && y + j < onto.h; j++) onto.px.set(p.px.subarray(j * p.w * 3, (j * p.w + Math.min(p.w, onto.w - x)) * 3), ((y + j) * onto.w + x) * 3);
}
/** how bright each pixel is, 0 to 1 (Rec. 709 weights on the stored values) */
export function luma(p: Pic): Float32Array {
  const o = new Float32Array(p.w * p.h);
  for (let i = 0; i < o.length; i++) o[i] = (0.2126 * p.px[i * 3] + 0.7152 * p.px[i * 3 + 1] + 0.0722 * p.px[i * 3 + 2]) / 255;
  return o;
}
export function box(p: Pic, x: number, y: number, w: number, h: number, rgb: [number, number, number]) {
  const dot = (i: number, j: number) => { if (i >= 0 && j >= 0 && i < p.w && j < p.h) p.px.set(rgb, (j * p.w + i) * 3); };
  for (let i = x; i < x + w; i++) { dot(i, y); dot(i, y + h - 1); }
  for (let j = y; j < y + h; j++) { dot(x, j); dot(x + w - 1, j); }
}
// A five-by-seven face for the few characters a label needs.
const FACE: Record<string, string> = {
  '0': '01110100011001110101110011000101110', '1': '00100011000010000100001000010001110', '2': '01110100010000100010001000100011111',
  '3': '11110000010000101110000010000111110', '4': '00010001100101010010111110001000010', '5': '11111100001111000001000011000101110',
  '6': '00110010001000011110100011000101110', '7': '11111000010001000100010000100001000', '8': '01110100011000101110100011000101110',
  '9': '01110100011000101111000010001001100', '.': '00000000000000000000000000110001100', 's': '00000000000111110000011100000111110',
  '-': '00000000000000011111000000000000000', ' ': '00000000000000000000000000000000000', 'k': '10000100001001010100110001010010010',
  'H': '10001100011000111111100011000110001', 'z': '00000000001111100010001000100011111', ':': '00000011000110000000011000110000000',
};
export function label(p: Pic, text: string, x: number, y: number, size = 2) {
  const w = text.length * 6 * size + size * 2, h = 9 * size;
  for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) if (x + i < p.w && y + j < p.h) p.px.fill(0, ((y + j) * p.w + x + i) * 3, ((y + j) * p.w + x + i) * 3 + 3);
  [...text].forEach((ch, n) => {
    const f = FACE[ch] ?? FACE[' '];
    for (let j = 0; j < 7; j++) for (let i = 0; i < 5; i++) if (f[j * 5 + i] === '1') for (let b = 0; b < size; b++) for (let a = 0; a < size; a++) {
      const X = x + size + (n * 6 + i) * size + a, Y = y + size + j * size + b;
      if (X < p.w && Y < p.h) p.px.fill(255, (Y * p.w + X) * 3, (Y * p.w + X) * 3 + 3);
    }
  });
}
/** frames side by side, in reading order, each with its label in the corner */
export function sheet(pics: Pic[], cols: number, labels: string[] = []): Pic {
  const w = pics[0].w, h = pics[0].h, gap = 4, rows = Math.ceil(pics.length / cols), o = blank(cols * w + (cols - 1) * gap, rows * h + (rows - 1) * gap, 24);
  pics.forEach((p, i) => {
    const x = (i % cols) * (w + gap), y = ((i / cols) | 0) * (h + gap);
    paste(o, p, x, y); if (labels[i]) label(o, labels[i], x + 4, y + 4);
  });
  return o;
}
