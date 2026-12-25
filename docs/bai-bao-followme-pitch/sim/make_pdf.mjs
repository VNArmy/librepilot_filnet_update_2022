// bai-bao.md -> HTML hai cot. Dung: node make_pdf.mjs <thu muc co node_modules/{katex,marked}> <ket_qua.html>
import { createRequire } from 'module';
import { readFileSync, writeFileSync } from 'fs';
import { dirname, resolve } from 'path';
import { fileURLToPath, pathToFileURL } from 'url';
const [mods, out] = process.argv.slice(2), req = createRequire(resolve(mods, 'x.js'));
const katex = req('katex'), { marked } = await import(pathToFileURL(resolve(mods, 'node_modules/marked/lib/marked.esm.js')));
const doc = resolve(dirname(fileURLToPath(import.meta.url)), '..');
let md = readFileSync(resolve(doc, 'bai-bao.md'), 'utf8'); const eq = [];
const keep = (t, d) => { eq.push(katex.renderToString(t, { displayMode: d, throwOnError: true, output: 'html', strict: false })); return `@@${eq.length - 1}@@`; };
md = md.replace(/\$\$([\s\S]+?)\$\$/g, (_, t) => keep(t, true)).replace(/\$([^$\n]+?)\$/g, (_, t) => keep(t.replace(/(?<=\d),(?=\d)/g, '{,}'), false));
let h = marked.parse(md);
h = h.replace(/<p>\s*<img src="([^"]+)" alt="([^"]*)"(?: title="(\w+)")?>\s*<\/p>/g, (_, s, a, w) => {
  const cap = a.replace(/^(Hình \d+\.)/, '<b>$1</b>').replace(/θc/g, 'θ<sub>c</sub>').replace(/\brc\b/g, '<i>r<sub>c</sub></i>').replace(/Tf/g, '<i>T<sub>f</sub></i>').replace(/τq/g, '<i>τ<sub>q</sub></i>');
  return `<figure class="${w || ''}"><img src="${pathToFileURL(resolve(doc, s))}"><figcaption>${cap}</figcaption></figure>`; });
h = h.replace(/<p>(<strong>Bảng \d+\.[\s\S]*?)<\/p>\s*(<table>[\s\S]*?<\/table>)/g, '<div class="tb"><p class="cap">$1</p>$2</div>');
h = h.replace(/\(?@@(\d+)@@[.,;:)]*/g, (m, i) => eq[i].length < 2600 && !eq[i].includes('katex-display') ? `<span style="white-space:nowrap">${m}</span>` : m);
h = h.replace(/@@(\d+)@@/g, (_, i) => eq[i]);
const i = h.indexOf('<h2>1.'); // tieu de + tom tat mot cot
h = `<header>${h.slice(0, i)}</header><main>${h.slice(i)}</main>`.replace(/<h2>(Tài liệu tham khảo)<\/h2>([\s\S]*)<\/main>/, '<h2>$1</h2><div class="ref">$2</div></main>');
writeFileSync(out, `<!doctype html><html lang="vi"><meta charset="utf-8"><title>FollowMe-Pitch</title>
<link rel="stylesheet" href="${pathToFileURL(resolve(mods, 'node_modules/katex/dist/katex.min.css'))}"><style>
@page{size:A4;margin:15mm 15mm 16mm;@bottom-center{content:counter(page);font:9pt "Times New Roman"}}
body{font:10pt/1.22 "Times New Roman",serif;margin:0;color:#000}
header{margin:0 0 5mm}h1{font-size:17pt;line-height:1.2;text-align:center;margin:0 6mm 4mm}header>p:nth-of-type(-n+2){text-align:center;margin:1mm}
header h2{font-size:10pt;margin:3mm 12mm 1mm}header p{margin:1mm 12mm;text-align:justify;font-size:9.3pt}
main{columns:2;column-gap:7mm;text-align:justify;hyphens:none}h2{font-size:11.5pt;margin:4mm 0 1.5mm;break-after:avoid;text-align:left}h3{font-size:10pt;font-style:italic;margin:3mm 0 1mm;break-after:avoid;text-align:left}
p{margin:0 0 1.6mm;orphans:2;widows:2}ol,ul{margin:0 0 2mm;padding-left:5mm}li{margin-bottom:.8mm}li p{margin:0}
figure{margin:2mm 0 3mm;break-inside:avoid;text-align:center}figure img{width:100%}figure.wide{column-span:all;margin:3mm 0 4mm}figure.wide img{width:88%}
figcaption{font-size:8.6pt;line-height:1.2;text-align:left;margin-top:1mm}.wide figcaption{text-align:center}
.tb{break-inside:avoid;margin:2mm 0 3mm}.cap{font-size:8.6pt;text-align:left;margin-bottom:1mm}table{width:100%;border-collapse:collapse;font-size:8.5pt;line-height:1.2;border-top:1pt solid;border-bottom:1pt solid;text-align:left}
th{border-bottom:.5pt solid;font-weight:bold}td,th{padding:.7mm 1mm;vertical-align:top}td:first-child{white-space:nowrap}
.katex{font-size:1.04em}.katex-display{margin:1.6mm 0}.katex-display>.katex{font-size:.98em}code{font:8.6pt Consolas,monospace}.ref{font-size:8.3pt;line-height:1.15}.ref p{padding-left:5mm;text-indent:-5mm;margin-bottom:.5mm}
</style>${h}</html>`);
