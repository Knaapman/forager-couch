import { spawn } from 'node:child_process';
import { parseArgs } from 'node:util';
import { createInterface } from 'node:readline';
import { start } from './server.mjs';
import { createLive } from './live.mjs';

let host, game, monitor, input, closing, embedded = process.argv.includes('--parent');
function writeLine(line) {
  if (line && !closing && process.stdout.writableLength < 8192) process.stdout.write(line+'\n');
}
async function stop() {
  if (closing) return closing;
  closing = Promise.resolve().then(async () => {
    clearInterval(monitor);
    input?.close();
    process.stdin.pause();
    await host?.close();
    await game?.close?.();
  });
  return closing;
}
function errorText(error) {
  const hint = {
    EADDRINUSE:'Companion port already in use.',
    EADDRNOTAVAIL:'Network address unavailable.',
    EACCES:'Access denied. Check the game folder and network permissions.'
  };
  return hint[error.code] || error.message.replace(/[\r\n]/g,' ').slice(0,125);
}
try {
  const {values} = parseArgs({options:{
    open:{type:'boolean'}, lan:{type:'boolean'}, address:{type:'string'}, port:{type:'string', default:'4173'},
    live:{type:'boolean'}, actions:{type:'boolean'}, parent:{type:'string'}
  }});
  const port = Number(values.port);
  embedded = values.parent !== undefined;
  const parentPid = Number(values.parent);
  if (!Number.isInteger(port) || port < 1 || port > 65535) throw new Error('Port must be 1–65535.');
  if (values.actions && !values.live) throw new Error('Use --actions together with --live.');
  if (embedded && (!values.live || !/^[1-9]\d{0,9}$/.test(values.parent) ||
      parentPid > 0x7fffffff || parentPid === process.pid)) throw new Error('Invalid live game parent.');

  const parentPresent = () => {
    try { process.kill(parentPid,0); return true; }
    catch { return false; }
  };
  if (embedded && !parentPresent()) throw new Error('Game process unavailable.');
  game = values.live ? await createLive({actions:values.actions, parentPid:embedded ? parentPid : undefined})
    : (await import('../public/demo.js')).createDemo();
  host = await start({game, port, lan:values.lan, address:values.address,
    stopSharing:embedded ? stop : null, onChange:embedded ? writeLine : null});
  process.once('SIGINT', stop);
  process.once('SIGTERM', stop);
  if (embedded) {
    monitor = setInterval(() => {
      if (!parentPresent()) void stop();
      else writeLine(host.statusLine());
    }, 1000);
    process.stdin.once('error', stop);
    process.stdout.once('error', stop);
    writeLine('READY ' + host.phoneUrl);
    writeLine(host.statusLine());
    input = createInterface({input:process.stdin, terminal:false, crlfDelay:Infinity});
    let serial = Promise.resolve();
    input.on('line', line => {
      serial = serial.then(() => !closing && host.parentCommand(line)).then(writeLine)
        .catch(() => writeLine(host.statusLine()));
    });
    input.once('close',stop);
  } else {
    console.log('Forager Couch • ' + (values.actions ? 'Live actions enabled · use and craft one at a time' :
      values.live ? 'Live view · read only' : 'Family demo · simulated data'));
    console.log('Pair on this PC at ' + host.url + '/host');
    console.log(values.lan ? 'Phone address: ' + host.phoneUrl : 'PC only. For trusted home Wi-Fi, restart with --lan.');
    console.log('Press Ctrl+C to stop.');
  }
  if (values.open && process.platform === 'win32') {
    const opener = spawn('rundll32.exe',['url.dll,FileProtocolHandler',host.url+'/host'],{windowsHide:true,stdio:'ignore'});
    opener.on('error',()=>{ if (!embedded) console.warn('Open the address above in your browser.'); });
    opener.unref();
  }
} catch (e) {
  await stop();
  if (embedded) console.log('ERROR ' + errorText(e));
  else console.error('Unable to start companion:', errorText(e));
  process.exitCode = 1;
}
