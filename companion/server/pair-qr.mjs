// Fixed version 4, level L, byte mode and mask 0. Pairing URLs are ASCII and
// always fit in one data block. No CDN or network requests to display a code.
const side = 33;

function multiply(a, b) {
  let result = 0;
  for (; b; b >>= 1) {
    if (b & 1) result ^= a;
    a = (a << 1) ^ (a & 128 ? 0x11d : 0);
  }
  return result;
}

function encode(url) {
  if (!/^[\x21-\x7e]{1,78}$/.test(url)) throw new Error('Unsupported pairing URL');
  const data = [0x40 | (url.length >> 4)];
  let previous = url.length;
  for (const byte of Buffer.from(url)) {
    data.push(((previous & 15) << 4) | (byte >> 4));
    previous = byte;
  }
  data.push((previous & 15) << 4);
  for (let i = 0; data.length < 80; i++) data.push(i % 2 ? 0x11 : 0xec);

  // Reed-Solomon error correction, 20 symbols.
  const generator = [1];
  for (let i = 0, power = 1; i < 20; i++, power = multiply(power, 2)) {
    generator.push(0);
    for (let j = generator.length - 1; j > 0; j--) generator[j] ^= multiply(generator[j - 1], power);
  }
  const work = [...data, ...Array(20).fill(0)];
  for (let i = 0; i < data.length; i++) {
    const lead = work[i];
    generator.forEach((g, j) => { work[i + j] ^= multiply(g, lead); });
  }
  return [...data, ...work.slice(80)];
}

export function matrix(url) {
  const words = encode(url);
  const cells = Array.from({length: side}, () => Array(side).fill(null));
  for (let i = 0; i < side; i++) cells[i][6] = cells[6][i] = i % 2 === 0;

  // Three finder targets with white borders, one alignment target.
  for (const [x, y, radius] of [[3,3,4], [29,3,4], [3,29,4], [26,26,2]]) {
    for (let j = -radius; j <= radius; j++) for (let i = -radius; i <= radius; i++) {
      if (cells[y + j]?.[x + i] === undefined) continue;
      const d = Math.max(Math.abs(j), Math.abs(i));
      cells[y + j][x + i] = radius === 4 ? d === 3 || d < 2 : d !== 1;
    }
  }

  for (let i = 0; i < 15; i++) {
    const bit = Boolean((0x77c4 >>> i) & 1);
    cells[i < 6 ? i : i < 8 ? i + 1 : side - 15 + i][8] = bit;
    cells[8][i < 8 ? side - 1 - i : i === 8 ? 7 : 14 - i] = bit;
  }
  cells[side - 8][8] = true;

  let k = 0, up = true;
  for (let col = side - 1; col > 0; col -= 2, up = !up) {
    if (col === 6) col--;
    for (let step = 0; step < side; step++) {
      const y = up ? side - 1 - step : step;
      for (let x = col; x >= col - 1; x--) {
        if (cells[y][x] !== null) continue;
        const bit = (words[k >> 3] >>> (7 - (k & 7))) & 1;
        cells[y][x] = Boolean(bit ^ ((x + y) % 2 === 0));
        k++;
      }
    }
  }
  return cells;
}

export function qrSvg(url) {
  const cells = matrix(url);
  let path = '';
  cells.forEach((row, y) => row.forEach((dark, x) => {
    if (dark) path += `M${x} ${y}h1v1h-1Z`;
  }));
  return `<svg role="img" aria-label="Scan to pair" viewBox="-4 -4 41 41" xmlns="http://www.w3.org/2000/svg" shape-rendering="crispEdges"><rect x="-4" y="-4" width="41" height="41" fill="white"/><path d="${path}" fill="black"/></svg>`;
}
