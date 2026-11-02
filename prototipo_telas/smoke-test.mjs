// Captura as telas e exercita o fluxo HTML sem dependências de npm.
// Executar da raiz: node prototipo_telas/smoke-test.mjs
import { spawn } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, '..');
const output = join(root, '.impeccable', 'review');
const chrome = process.env.INTERLAGOS_CHROME || [
  'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
  'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe',
  '/usr/bin/google-chrome',
].find(existsSync);
if (!chrome) throw new Error('Chrome/Edge não encontrado; defina INTERLAGOS_CHROME.');

const profile = mkdtempSync(join(tmpdir(), 'interlagos-html-check-'));
const browser = spawn(chrome, [
  '--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
  '--remote-debugging-port=0', '--remote-allow-origins=*', `--user-data-dir=${profile}`,
  'about:blank',
], { stdio: 'ignore' });

const sleep = ms => new Promise(resolvePromise => setTimeout(resolvePromise, ms));
async function waitForPort() {
  const portFile = join(profile, 'DevToolsActivePort');
  for (let attempt = 0; attempt < 100; attempt += 1) {
    if (existsSync(portFile)) return Number(readFileSync(portFile, 'utf8').split('\n')[0]);
    if (browser.exitCode !== null) throw new Error('O navegador terminou antes de abrir o depurador.');
    await sleep(100);
  }
  throw new Error('Tempo esgotado ao abrir o navegador.');
}

let socket;
try {
  const port = await waitForPort();
  const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
  const page = targets.find(target => target.type === 'page');
  if (!page) throw new Error('Aba de teste não encontrada.');
  socket = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((resolvePromise, reject) => {
    socket.onopen = resolvePromise;
    socket.onerror = reject;
  });
  let nextId = 1;
  const pending = new Map();
  socket.onmessage = event => {
    const packet = JSON.parse(event.data);
    if (!packet.id) return;
    const waiter = pending.get(packet.id);
    if (!waiter) return;
    pending.delete(packet.id);
    if (packet.error) waiter.reject(new Error(packet.error.message));
    else waiter.resolve(packet.result);
  };
  const command = (method, params = {}) => new Promise((resolvePromise, reject) => {
    const id = nextId++;
    pending.set(id, { resolve: resolvePromise, reject });
    socket.send(JSON.stringify({ id, method, params }));
  });
  const evaluate = async expression => {
    const reply = await command('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
    if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description || reply.exceptionDetails.text);
    return reply.result.value;
  };
  const base = pathToFileURL(join(here, 'index.html')).href;
  async function open(screen, width, height) {
    await command('Emulation.setDeviceMetricsOverride', { width, height, screenWidth: width, screenHeight: height, deviceScaleFactor: 1, mobile: width < 600 });
    await command('Page.navigate', { url: `${base}#${screen}` });
    await sleep(650);
    const current = await evaluate('({screen: location.hash, viewport: innerWidth, document: document.documentElement.scrollWidth, frame: document.getElementById("display-frame").getBoundingClientRect().right, ready: !!document.querySelector(".screen")})');
    if (!current.ready || current.screen !== `#${screen}`) throw new Error(`Tela ${screen} não abriu: ${JSON.stringify(current)}`);
    if (current.document > width + 2 || current.frame > width + 2) throw new Error(`Overflow horizontal em ${screen}: ${JSON.stringify(current)}`);
    return current;
  }
  async function capture(name) {
    const shot = await command('Page.captureScreenshot', { format: 'png', captureBeyondViewport: false });
    writeFileSync(join(output, name), Buffer.from(shot.data, 'base64'));
  }
  mkdirSync(output, { recursive: true });
  for (const [screen, file] of [
    ['inicio', 'desktop.png'], ['modos', 'modes.png'], ['circuitos', 'circuits.png'],
    ['carros', 'car.png'], ['opcoes', 'options.png'], ['confirmar', 'confirm.png'],
  ]) {
    const check = await open(screen, 1280, 900);
    await capture(file);
    console.log(`${screen}: ${check.viewport}px, sem overflow`);
  }
  const mobile = await open('modos', 390, 844);
  await capture('mobile.png');
  console.log(`mobile: ${mobile.viewport}px, sem overflow`);

  await open('inicio', 390, 844);
  await evaluate('document.querySelector(".home-action:first-child").click()');
  await sleep(700);
  if (await evaluate('location.hash') !== '#modos') throw new Error('Jogar não abriu Modos.');
  await evaluate('document.querySelector("[data-action=advance]").click()');
  if (await evaluate('location.hash') !== '#circuitos') throw new Error('Modo não avançou para Circuitos.');
  await evaluate('document.querySelector("[data-action=advance]").click()');
  if (await evaluate('location.hash') !== '#carros') throw new Error('Circuitos não avançou para Carros.');
  await evaluate('document.querySelector("[data-action=advance]").click()');
  if (await evaluate('location.hash') !== '#confirmar') throw new Error('Carros não avançou para Confirmar.');
  await evaluate('document.querySelector("[data-action=back]").click()');
  await sleep(150);
  if (await evaluate('location.hash') !== '#carros') throw new Error('Voltar não retornou para Carros.');
  await evaluate('history.back()');
  await sleep(150);
  if (await evaluate('location.hash') !== '#circuitos') throw new Error('Voltar do navegador não retornou para Circuitos.');
  await evaluate('document.querySelector("[data-jump=opcoes]").click()');
  await evaluate('document.querySelector(".option-row:first-child").click()');
  if (!await evaluate('document.querySelector(".option-value").textContent.includes("05")')) throw new Error('Opções não atualizaram o número de voltas.');
  await evaluate('document.querySelector("[data-jump=modos]").click()');
  if (!await evaluate('document.querySelector(".detail-copy").textContent.includes("5 voltas")')) throw new Error('Modos não refletiu as voltas escolhidas.');
  console.log('fluxo de cliques e histórico: início → modos → circuitos → carros → confirmar → carros → circuitos OK');
  console.log('opções: alteração de voltas refletida em Modos OK');
} finally {
  socket?.close();
  browser.kill();
  // Perfil criado exclusivamente por este teste, dentro do diretório temporário do sistema.
  rmSync(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 100 });
}
