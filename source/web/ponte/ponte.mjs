// Ponte entre o jogo no navegador (WebSocket) e o servidor do AssaultCube (UDP).
// node ponte.mjs --alvo 127.0.0.1:28763 [--porta 3110] [--origens https://ddgl.pro] [--site pasta] [--abrir]

import http from 'node:http';
import dgram from 'node:dgram';
import dns from 'node:dns/promises';
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { exec } from 'node:child_process';
import { parseArgs } from 'node:util';

const { values: op } = parseArgs({ options: {
  alvo: { type: 'string', default: '127.0.0.1:28763' },
  porta: { type: 'string', default: '3110' },
  origens: { type: 'string', default: '' },
  site: { type: 'string' },
  max: { type: 'string', default: '24' },
  porip: { type: 'string', default: '4' },
  abrir: { type: 'boolean', default: false },
} });

const PORTA = Number(op.porta), MAX = Number(op.max), PORIP = Number(op.porip);
const ORIGENS = op.origens.split(',').map(s => s.trim()).filter(Boolean);
const MTU = 4096, INATIVO = 40000, SEM_JOGO = 10000, FILA = 128 * 1024;
const PACOTES = 250, BYTES = 96 * 1024;

const [alvoNome, alvoPorta] = op.alvo.split(':');
const ALVO = { host: (await dns.lookup(alvoNome, { family: 4 })).address, port: Number(alvoPorta) };
const LOCAL = ALVO.host.startsWith('127.');

const ligados = new Set();
const porIp = new Map();
const total = { ligacoes: 0, recusadas: 0 };
const diz = (...a) => console.log(new Date().toISOString().slice(0, 19), ...a);

function ipDe(req) {
  const direto = (req.socket.remoteAddress || '').replace(/^::ffff:/, '');
  if (direto !== '127.0.0.1' && direto !== '::1') return direto;
  return String(req.headers['cf-connecting-ip'] || req.headers['x-real-ip'] || direto).trim();
}

// O servidor trata 127.0.0.1 como bot da casa: cada pessoa recebe um endereço interno próprio e estável.
function enderecoInterno(ip) {
  const d = crypto.createHash('sha256').update('acvita ' + ip).digest();
  return `127.${200 + d[0] % 50}.${d[1]}.${1 + d[2] % 254}`;
}

function origemValida(req) {
  const o = req.headers.origin;
  if (!o) return false;
  if (ORIGENS.length) return ORIGENS.includes(o);
  try { return new URL(o).host === req.headers.host; } catch { return false; }
}

function trama(op, dados) {
  const n = dados.length;
  const cab = n < 126 ? Buffer.from([0x80 | op, n]) : Buffer.from([0x80 | op, 126, n >> 8, n & 255]);
  return Buffer.concat([cab, dados]);
}

class Ligacao {
  constructor(sock, ip) {
    Object.assign(this, { sock, ip, buf: Buffer.alloc(0), partes: null, fim: false, visto: Date.now(), inicio: Date.now(), dela: 0, para: 0, perdidos: 0 });
    this.fichas = { pacotes: PACOTES, bytes: BYTES, t: Date.now() };
    ligados.add(this);
    porIp.set(ip, (porIp.get(ip) || 0) + 1);
    this.udp = dgram.createSocket('udp4');
    this.udp.on('error', () => this.fecha('udp'));
    this.udp.on('message', (m, de) => {
      if (de.address !== ALVO.host || de.port !== ALVO.port) return;
      this.para++;
      if (sock.writableLength > FILA) { this.perdidos++; return; }
      sock.write(trama(2, m));
    });
    this.pronto = false;
    this.espera = [];
    this.udp.bind({ port: 0, address: LOCAL ? enderecoInterno(ip) : undefined }, () => {
      if (this.fim) return;
      this.pronto = true;
      for (const m of this.espera) this.envia(m);
      this.espera = [];
    });
    sock.setNoDelay(true);
    sock.on('data', d => this.recebe(d));
    sock.on('error', () => this.fecha('erro'));
    sock.on('close', () => this.fecha('fechada'));
  }

  recebe(d) {
    if (this.fim) return;
    this.buf = this.buf.length ? Buffer.concat([this.buf, d]) : d;
    while (!this.fim) {
      const b = this.buf;
      if (b.length < 2) return;
      const fin = b[0] & 0x80, op = b[0] & 15;
      let n = b[1] & 127, p = 2;
      if (b[0] & 0x70 || !(b[1] & 0x80) || n === 127) return this.fecha('protocolo', 1002);
      if (n === 126) { if (b.length < 4) return; n = b.readUInt16BE(2); p = 4; }
      if (n > MTU) return this.fecha('mensagem grande', 1009);
      if (b.length < p + 4 + n) return;
      const chave = b.subarray(p, p + 4), dados = Buffer.from(b.subarray(p + 4, p + 4 + n));
      for (let i = 0; i < n; i++) dados[i] ^= chave[i & 3];
      this.buf = b.subarray(p + 4 + n);
      if (op === 8) return this.fecha('saiu', 1000);
      if (op === 9) { if (this.conta(n)) this.sock.write(trama(10, dados)); continue; }
      if (op === 10) continue;
      if (op === 1 || op > 2 || (op === 0) !== (this.partes !== null)) return this.fecha('protocolo', 1003);
      const tudo = this.partes ? Buffer.concat([this.partes, dados]) : dados;
      if (tudo.length > MTU) return this.fecha('mensagem grande', 1009);
      if (!fin) { if (!this.conta(0)) return; this.partes = tudo; continue; }
      this.partes = null;
      if (tudo.length && this.conta(tudo.length)) { if (this.pronto) this.envia(tudo); else if (this.espera.length < 16) this.espera.push(tudo); }
    }
  }

  conta(bytes) {
    const f = this.fichas, t = Date.now(), dt = (t - f.t) / 1000;
    f.t = t;
    f.pacotes = Math.min(PACOTES * 2, f.pacotes + PACOTES * dt) - 1;
    f.bytes = Math.min(BYTES * 2, f.bytes + BYTES * dt) - bytes;
    if (f.pacotes >= 0 && f.bytes >= 0) return true;
    this.perdidos++;
    if (f.pacotes < -PACOTES * 4 || f.bytes < -BYTES * 4) this.fecha('demasiados pacotes', 1008);
    return false;
  }

  envia(m) {
    this.visto = Date.now();
    this.dela++;
    this.udp.send(m, ALVO.port, ALVO.host, () => {});
  }

  fecha(motivo, codigo) {
    if (this.fim) return;
    this.fim = true;
    ligados.delete(this);
    const n = porIp.get(this.ip) - 1;
    if (n > 0) porIp.set(this.ip, n); else porIp.delete(this.ip);
    if (codigo && this.sock.writable) this.sock.end(trama(8, Buffer.from([codigo >> 8, codigo & 255])));
    setTimeout(() => this.sock.destroy(), 500).unref();
    try { this.udp.close(); } catch {}
    diz(`saiu (${motivo}), ${Math.round((Date.now() - this.inicio) / 1000)} s, ${this.dela} enviados, ${this.para} recebidos, ${this.perdidos} perdidos; ligados ${ligados.size}`);
  }
}

setInterval(() => {
  const t = Date.now();
  for (const l of ligados) {
    if (t - l.visto > INATIVO || (!l.para && t - l.inicio > SEM_JOGO)) l.fecha('sem atividade', 1001);
    else l.sock.write(trama(9, Buffer.alloc(0)));
  }
}, 5000);

const TIPOS = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.wasm': 'application/wasm', '.svg': 'image/svg+xml', '.txt': 'text/plain; charset=utf-8' };
const servidor = http.createServer((req, res) => {
  const p = decodeURI(new URL(req.url, 'http://x').pathname);
  if (p === '/estado') { res.setHeader('Content-Type', 'application/json'); return res.end(JSON.stringify({ ligados: ligados.size, ...total })); }
  const nome = p === '/' ? 'index.html' : path.basename(p);
  if (!op.site || !/^[\w.-]+$/.test(nome)) return res.writeHead(404).end();
  const f = path.join(op.site, nome);
  fs.stat(f, (e, st) => {
    if (e || !st.isFile()) return res.writeHead(404).end();
    res.writeHead(200, { 'Content-Type': TIPOS[path.extname(f)] || 'application/octet-stream', 'Content-Length': st.size, 'Cache-Control': 'no-cache' });
    if (req.method === 'HEAD') return res.end();
    fs.createReadStream(f).pipe(res);
  });
});
servidor.headersTimeout = 10000;

servidor.on('upgrade', (req, sock, resto) => {
  sock.on('error', () => {});
  const nega = (c, m) => { total.recusadas++; diz('recusada:', m); sock.end(`HTTP/1.1 ${c} ${m}\r\nConnection: close\r\n\r\n`); };
  const chave = req.headers['sec-websocket-key'], ip = ipDe(req);
  if (!/\/ws$/.test(req.url.split('?')[0]) || !chave || req.headers['sec-websocket-version'] !== '13') return nega(400, 'Bad Request');
  if (!origemValida(req)) return nega(403, 'Forbidden');
  if (ligados.size >= MAX || (porIp.get(ip) || 0) >= PORIP) return nega(503, 'Full');
  const aceita = crypto.createHash('sha1').update(chave + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
  sock.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${aceita}\r\n\r\n`);
  sock.setTimeout(0);
  total.ligacoes++;
  const l = new Ligacao(sock, ip);
  diz(`entrou; ligados ${ligados.size}`);
  if (resto.length) l.recebe(resto);
});

servidor.on('error', e => {
  console.log(e.code === 'EADDRINUSE' ? `A porta ${PORTA} já está ocupada: fecha a outra janela do jogo e volta a abrir.` : e.message);
  process.exit(1);
});
servidor.listen(PORTA, '127.0.0.1', () => {
  diz(`ponte em http://localhost:${PORTA} -> ${op.alvo}`);
  if (op.abrir) exec(`start http://localhost:${PORTA}`);
});
for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => { for (const l of [...ligados]) l.fecha('ponte a parar', 1001); setTimeout(() => process.exit(0), 200); });
