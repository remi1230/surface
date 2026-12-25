#!/usr/bin/env node
// Extrait de la version web (../js) les données reprises telles quelles par le portage C++ :
//   - src/core/TranspilerRules.inc  : la cascade de regex `glo.regs` (js/glo.js)
//   - shaders/utils.glsl            : la bibliothèque GLSL de getUtilityFunctionsGLSL (js/GPUShaderMesh.js)
//   - data/forms.json               : le catalogue des surfaces `formsToselect` (js/forms.js)
//   - tests/transpiler_cases.json   : sorties du transpileur JS original, référence des tests C++
//   - data/fragment_shaders.json    : les shaders de couleur `fragmentShaders` (js/shaders-frags.js)
//   - data/normal_shaders.json      : les shaders de déformation `normalShaders`
//   - data/geometry_shaders.json    : les maillages GLSL `geometryShaders`
//   - shaders/fragment_utils.glsl   : prototypes de l'équation + getFragmentUtilsGLSL
//   - shaders/fragment_footer.glsl  : fragmentShaderFooter (inversion, teinte, contraste, éclairage)
//   - data/normal_editor.json       : en-tête et pied de l'éditeur de déformation
//   - data/examples/                : les scènes d'exemple (json/import-exemples)
//
// Usage : node tools/extract_web_data.mjs   (depuis surface-cpp/)

import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '..');
const web = path.resolve(root, '..');
const read = (p) => fs.readFileSync(path.join(web, p), 'utf8');
const write = (p, s) => {
	const full = path.join(root, p);
	fs.mkdirSync(path.dirname(full), { recursive: true });
	fs.writeFileSync(full, s);
	console.log(`écrit ${p}`);
};

/** Renvoie le texte du bloc `{...}` qui suit `header` dans `src` (accolades équilibrées). */
function extractBlock(src, header) {
	const start = src.indexOf(header);
	if (start < 0) throw new Error(`introuvable : ${header}`);
	let i = src.indexOf('{', start + header.length - 1);
	let depth = 0;
	for (let j = i; j < src.length; j++) {
		if (src[j] === '{') depth++;
		else if (src[j] === '}' && --depth === 0) return src.slice(start, j + 1);
	}
	throw new Error(`bloc non fermé : ${header}`);
}

// ---------------------------------------------------------------- glo.regs
const gloSrc = read('js/glo.js');
const regsStart = gloSrc.indexOf('regs: [');
const regsEnd = gloSrc.indexOf('\n\t],', regsStart);
const regs = vm.runInNewContext('[' + gloSrc.slice(regsStart + 'regs: ['.length, regsEnd) + ']');

for (const r of regs) {
	if (r.exp.flags !== 'g') throw new Error(`drapeaux inattendus : /${r.exp.source}/${r.exp.flags}`);
	if (typeof r.upd !== 'string') throw new Error(`remplacement non textuel pour /${r.exp.source}/`);
}

const delim = 'RE';
const rulesInc = [
	'// Généré par tools/extract_web_data.mjs depuis js/glo.js (glo.regs) — ne pas éditer à la main.',
	'// Motifs en syntaxe JavaScript, interprétés par PCRE2 (même sémantique, lookbehind compris).',
	...regs.map((r) => {
		for (const s of [r.exp.source, r.upd]) {
			if (s.includes(`)${delim}"`)) throw new Error('délimiteur de chaîne brute présent dans une règle');
		}
		return `{R"${delim}(${r.exp.source})${delim}", R"${delim}(${r.upd})${delim}"},`;
	}),
	'',
].join('\n');
write('src/core/TranspilerRules.inc', rulesInc);

// ---------------------------------------------------------------- bibliothèque GLSL
const meshSrc = read('js/GPUShaderMesh.js');
const utilBlock = extractBlock(meshSrc, 'getUtilityFunctionsGLSL() {');
const utilGlsl = utilBlock.slice(utilBlock.indexOf('`') + 1, utilBlock.lastIndexOf('`'));
if (utilGlsl.includes('${')) throw new Error('la bibliothèque GLSL contient une interpolation JS');
write('shaders/utils.glsl',
	'// Généré par tools/extract_web_data.mjs depuis getUtilityFunctionsGLSL (js/GPUShaderMesh.js).\n' +
	'// Ne pas éditer à la main : modifier la version web puis relancer le script.\n' + utilGlsl);

// ---------------------------------------------------------------- catalogue des formes
const formsCtx = { Math };
vm.runInNewContext(read('js/forms.js') + '\nthis.__forms = formsToselect;', formsCtx);
write('data/forms.json', JSON.stringify(formsCtx.__forms, null, '\t') + '\n');

// ---------------------------------------------------------------- cas de test du transpileur
const uiSrc = read('js/ui.js');
const sandbox = {
	glo: { regs, params: { textInputEvalX: 'u', textInputEvalY: 'v' } },
};
vm.runInNewContext(
	extractBlock(uiSrc, 'function replaceCpow(str) {') + '\n' +
	extractBlock(uiSrc, 'function isBalancedWrap(s) {') + '\n' +
	'this.computer = {\n' +
	extractBlock(meshSrc, 'transformExpressionToGLSL(expr) {') + ',\n' +
	extractBlock(meshSrc, 'replacePow(expr) {') + '\n};',
	sandbox,
);

const inputs = new Set();
for (const f of formsCtx.__forms) {
	for (const k of ['fx', 'fy', 'fz', 'alpha', 'beta', 'theta']) if (f[k]) inputs.add(f[k]);
}
const examplesDir = path.join(web, 'json/import-exemples');
for (const file of fs.readdirSync(examplesDir).filter((f) => f.endsWith('.json'))) {
	const scene = JSON.parse(fs.readFileSync(path.join(examplesDir, file), 'utf8'));
	for (const [k, v] of Object.entries(scene)) {
		if (/^textInput(X|Y|Z|Alpha|Beta|Theta|NormalAlpha|NormalBeta)$/.test(k) && typeof v === 'string' && v.trim()) inputs.add(v);
	}
}
// Cas tirés de la documentation (README) et quelques formes limites.
for (const s of ['2cucv', 'cu', '2u', 'u**2', 'u***2', '(u+v)***(1/3)', 'u²+v³', 'm()', 'X+Y', 'ce(2)', 'h(u,v)', 'pi*e', 'ùu']) inputs.add(s);

const cases = [...inputs].map((input) => ({ input, glsl: sandbox.computer.transformExpressionToGLSL(input) }));
write('tests/transpiler_cases.json', JSON.stringify(cases, null, '\t') + '\n');
// ---------------------------------------------------------------- shaders de couleur
const fragCtx = {
	glo: { numShaderSelect: 0, numNormalShaderSelect: 0, numShaderMove: function* () {} },
};
vm.runInNewContext(read('js/shaders-frags.js') + `
this.__out = {
	fragmentShaders, normalShaders, geometryShaders, fragmentShaderFooter, normalShaderHeader, normalShaderFooter,
	prototypes: getEquationPrototypesGLSL(), utils: getFragmentUtilsGLSL(),
	split: splitShaderUserFunctions,
};`, fragCtx);
const frag = fragCtx.__out;

// Même règle que ShaderCRUD.getShaderName (js/shaders-crud.js) : premier commentaire `//` du corps.
const shaderName = (entry, index) => {
	const m = frag.split(entry).body.trim().match(/\/\/\s*(.+)/);
	return m && m[1] ? m[1].trim() : `Shader ${index}`;
};
write('data/fragment_shaders.json', JSON.stringify(
	frag.fragmentShaders.map((entry, i) => ({ name: shaderName(entry, i), entry })), null, '\t') + '\n');
write('data/geometry_shaders.json', JSON.stringify(
	frag.geometryShaders.map((entry, i) => ({ name: shaderName(entry, i), entry })), null, '\t') + '\n');
write('data/normal_shaders.json', JSON.stringify(
	frag.normalShaders.map((entry, i) => ({ name: shaderName(entry, i), entry })), null, '\t') + '\n');

const generated = '// Généré par tools/extract_web_data.mjs depuis js/shaders-frags.js — ne pas éditer à la main.\n';
write('shaders/fragment_utils.glsl', generated + frag.prototypes + frag.utils);
write('shaders/fragment_footer.glsl', generated + frag.fragmentShaderFooter);
// En-tête et pied affichés autour du code dans l'éditeur de déformation (comme Monaco).
write('data/normal_editor.json', JSON.stringify({ header: frag.normalShaderHeader, footer: frag.normalShaderFooter }, null, '\t') + '\n');
console.log(`${frag.fragmentShaders.length} shaders de couleur, ${frag.normalShaders.length} shaders de déformation`);

// ---------------------------------------------------------------- scènes d'exemple
const examples = JSON.parse(fs.readFileSync(path.join(examplesDir, 'manifest.json'), 'utf8'));
for (const file of examples) {
	write(`data/examples/${file}`, fs.readFileSync(path.join(examplesDir, file), 'utf8'));
}
write('data/examples/manifest.json', JSON.stringify(examples) + '\n');

console.log(`${regs.length} règles, ${formsCtx.__forms.length} formes, ${cases.length} cas de test`);
