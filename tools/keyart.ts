// Retakes the launcher's picture from the running game.   node tools/keyart.ts   (then build.ps1)
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { Lab, root } from './driver.ts';

const png = path.join(root, 'build', 'keyart.png'), jpg = path.join(root, 'assets', 'keyart.jpg'), g = await Lab.open({ size: '2400x1450', draw: true });
for (const c of ['set quality ultra', 'start free', 'set hour 16.5', 'cam 14.5 16.2 -4.6 -90 8 74']) g.send(c);
await g.step(300); await g.shot(png); await g.close();
const ps = `Add-Type -AssemblyName System.Drawing; $i = [Drawing.Image]::FromFile('${png}')
$c = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg';
$p = New-Object Drawing.Imaging.EncoderParameters 1
$p.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), ([long]90)
$i.Save('${jpg}', $c, $p); $i.Dispose()`;
const r = spawnSync('powershell', ['-NoProfile', '-Command', ps], { encoding: 'utf8' }); fs.rmSync(png, { force: true }); if (r.status) throw new Error(r.stderr); console.log(jpg);
