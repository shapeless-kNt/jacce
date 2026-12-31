// Opaque test frames with a complete text envelope. No user data or PIN.
export function sampleBackup() {
  const header = Buffer.concat([Buffer.from('JBK\x05MAX\x01'),Buffer.alloc(24)]);
  const record = bytes => bytes.length.toString(16).padStart(3,'0') + ':' + bytes.toString('base64') + '\n';
  const frames = Buffer.alloc(4 + 256 + 16 + 4 + 16);
  frames.writeUInt32LE(256);
  return new Blob(['jacceOS encrypted backup JBK5\n',record(header),'[ciphertext]\n',record(frames),'[end]\n']);
}
