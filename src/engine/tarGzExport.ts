import { NativeSourceFile } from '../types/browser';

function writeOctal(target: Uint8Array, offset: number, length: number, value: number) {
  const str = value.toString(8).padStart(length - 1, '0');
  for (let i = 0; i < str.length && i < length - 1; i++) {
    target[offset + i] = str.charCodeAt(i);
  }
  target[offset + length - 1] = 0;
}

function writeString(target: Uint8Array, offset: number, length: number, value: string) {
  for (let i = 0; i < value.length && i < length; i++) {
    target[offset + i] = value.charCodeAt(i) & 0x7f;
  }
}

function createUstarHeader(filename: string, size: number, mode: number, mtime: number): Uint8Array {
  const header = new Uint8Array(512);
  writeString(header, 0, 100, filename);
  writeOctal(header, 100, 8, mode);
  writeOctal(header, 108, 8, 1000); // uid
  writeOctal(header, 116, 8, 1000); // gid
  writeOctal(header, 124, 12, size);
  writeOctal(header, 136, 12, mtime);
  // Checksum field filled with spaces before calculation
  for (let i = 148; i < 156; i++) header[i] = 32;
  header[156] = 48; // '0' regular file
  writeString(header, 257, 6, 'ustar');
  writeString(header, 263, 2, '00');
  writeString(header, 265, 32, 'geckgo');
  writeString(header, 297, 32, 'geckgo');

  let checksum = 0;
  for (let i = 0; i < 512; i++) checksum += header[i];
  writeOctal(header, 148, 7, checksum);
  header[155] = 32;
  return header;
}

export function buildTarBuffer(files: NativeSourceFile[], rootDir = 'geckgo-0.1.0'): Uint8Array<ArrayBuffer> {
  const encoder = new TextEncoder();
  const chunks: Uint8Array[] = [];
  const mtime = Math.floor(Date.now() / 1000);

  for (const file of files) {
    const contentBytes = encoder.encode(file.content);
    const isExecutable = file.path.endsWith('.sh');
    const fullPath = `${rootDir}/${file.path}`;
    const header = createUstarHeader(fullPath, contentBytes.length, isExecutable ? 0o755 : 0o644, mtime);
    chunks.push(header);
    chunks.push(contentBytes);

    const remainder = contentBytes.length % 512;
    if (remainder !== 0) {
      chunks.push(new Uint8Array(512 - remainder));
    }
  }

  // Two 512-byte zero blocks terminate a POSIX tar archive
  chunks.push(new Uint8Array(1024));

  const totalSize = chunks.reduce((acc, c) => acc + c.length, 0);
  const combined = new Uint8Array(new ArrayBuffer(totalSize));
  let offset = 0;
  for (const chunk of chunks) {
    combined.set(chunk, offset);
    offset += chunk.length;
  }
  return combined;
}

export async function downloadSourceTarGz(files: NativeSourceFile[]): Promise<string> {
  const tarBytes = buildTarBuffer(files, 'geckgo-0.1.0');
  let blob: Blob;
  let filename = 'geckgo-0.1.0-fedora44.tar.gz';

  if (typeof CompressionStream !== 'undefined') {
    const stream = new Blob([tarBytes]).stream().pipeThrough(new CompressionStream('gzip'));
    const compressedBuffer = await new Response(stream).arrayBuffer();
    blob = new Blob([compressedBuffer], { type: 'application/gzip' });
  } else {
    blob = new Blob([tarBytes], { type: 'application/x-tar' });
    filename = 'geckgo-0.1.0-fedora44.tar';
  }

  const url = URL.createObjectURL(blob);
  const anchor = document.createElement('a');
  anchor.href = url;
  anchor.download = filename;
  document.body.appendChild(anchor);
  anchor.click();
  document.body.removeChild(anchor);
  setTimeout(() => URL.revokeObjectURL(url), 1000);
  return filename;
}
