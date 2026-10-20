// NightBlock adapter for the MIT Valdrada standalone geometry modules.
// Run: node Scripts/export_street_buildings.mjs
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const base = path.join(root, 'ThirdParty/Valdrada');
const imp = p => import(pathToFileURL(path.join(base,p)).href);
const THREE = await imp('node_modules/three/build/three.module.js');
const {GLTFExporter} = await imp('node_modules/three/examples/jsm/exporters/GLTFExporter.js');
const {Batcher} = await imp('src/batcher.js');
const {mergeGeoms, ensureColor, tmat} = await imp('src/geo.js');
const {makeKit} = await imp('src/kit.js');
const {makeRng} = await imp('src/rng.js');
const {createCanvas}=await imp('node_modules/@napi-rs/canvas/index.js');
globalThis.document={createElement:()=>createCanvas(1,1)};
const {signAtlas,awningAtlas}=await imp('src/textures.js');
const modules = {};
for (const s of ['tenement','loft','mixeduse']) modules[s] = await imp(`src/buildings/${s}.js`);
// GLTFExporter only needs the Blob/FileReader binary path; no DOM or browser.
globalThis.FileReader = class {
  readAsArrayBuffer(blob) { blob.arrayBuffer().then(b => {this.result=b; this.onloadend?.();}); }
};
const output = path.join(root, 'SourceArt/Street/Buildings');
fs.mkdirSync(output, {recursive:true});
const pbr = JSON.parse(fs.readFileSync(path.join(root,'SourceArt/Street/materials.json'),'utf8'));
const defs = {};
function description(name, original) {
  let set=null, color=[.65,.65,.62], rough=.8, metal=0, glow=0;
  if (/brick/i.test(name)) { set=/Tan|Orange|Buff/i.test(name)?'brown_brick_02':'red_brick'; color=[1,1,1]; }
  else if (/brownstone|limestone|terracotta|granite|stone/i.test(name)) {set='large_sandstone_blocks'; color=[.78,.72,.6];}
  else if (/stucco|concrete/i.test(name)) {set='white_stucco';color=[.68,.68,.64];}
  else if (/roof|rollGate/i.test(name)) {set='metal_plate_02';color=[.22,.24,.25];rough=.68;metal=.45;}
  else if (/glass|void|shadow/i.test(name)) {color=[.025,.045,.055];rough=.22;metal=.35;}
  else if (/iron|steel|sash|cornice/i.test(name)) {color=[.10,.11,.12];rough=.53;metal=.4;}
  else if (/aluminum/i.test(name)) {color=[.45,.48,.5];rough=.35;metal=.8;}
  else if (/litWindow|roomFill|shopFill|lampGlow/i.test(name)) {color=[.62,.39,.16];glow=1.2;rough=.5;}
  else if (/awning/i.test(name)) {color=[.10,.23,.22];rough=.9;}
  else if (/sign|ad$/i.test(name)) {color=[.075,.11,.12];rough=.75;}
  else if (/wood/i.test(name)) {color=[.22,.12,.06];rough=.85;}
  if (original && name.includes(':') && original.color) {
    // The generator uses vertex tints for most detail colors; keep its PBR values.
    rough=original.roughness ?? rough;metal=original.metalness ?? metal;
  }
  return {name, set, color, rough, metal, glow};
}
class Materials extends Map {
  get(name) {
    if (!super.has(name)) {
      const d=description(name), m=new THREE.MeshStandardMaterial({color:new THREE.Color(...d.color),roughness:d.rough,metalness:d.metal,vertexColors:true});
      m.name=name;
      if (d.set) {m.map=new THREE.Texture();m.userData.tileMeters=pbr[d.set].size_m[0];}
      super.set(name,m);
    }
    return super.get(name);
  }
}
const signs=signAtlas(), awnings=awningAtlas();
const extra={signCount:signs.count,awningCount:awnings.count,signUvFor:signs.uvFor,awningUvFor:awnings.uvFor};
function batcher() {
  const M=new Materials();
  M.get('signs').map=signs.map;M.get('awning').map=awnings.map;
  return new Batcher(M);
}
const variants=[
  ['Tenement_A','tenement',10,15,5,3101],['Tenement_B','tenement',12,16,4,3102],
  ['Tenement_C','tenement',11,15,6,3103],['Loft_A','loft',17,18,5,4101],
  ['Loft_B','loft',15,16,4,4102],['Store_A','mixeduse',12,16,4,5101],
  ['Store_B','mixeduse',14,18,5,5102],['Store_C','mixeduse',10,14,3,5103],
];
const manifest=[];
async function exportBatch(name, B, meta={}) {
  // Expand instances once at authoring time, merge by material into ONE mesh.
  // Runtime reuses these building meshes with instancing in Unreal.
  for (const [id, bin] of B.instances) {
    const part=B.parts.get(id);
    if (part.opts.visible===false) continue;
    for (let i=0;i<bin.matrices.length;i++) B.addMerged(part.matName,part.geom,bin.matrices[i],{tint:bin.colors[i],worldUV:false});
  }
  const geoms=[],mats=[],sections=[];
  let offset=0;
  for (const [matName, pieces] of B.mergeBins) {
    // Textureless alpha decals become opaque rectangles after export: omit them.
    // Actual weathering remains in vertex colors and the scanned PBR textures.
    if (/grime|Stain|stain|soot|lightPool|decal/i.test(matName)) continue;
    const g=mergeGeoms(pieces), m=B.material(matName).clone();
    m.name=matName.replace(/[^A-Za-z0-9_]/g,'_');
    const d=description(matName,m);
    if (!d.set && m.map?.image?.toBuffer) {
      const atlasName=m.name+'.png';
      fs.writeFileSync(path.join(output,atlasName),m.map.image.toBuffer('image/png'));
      d.atlas=atlasName;d.color=[1,1,1];d.masked=m.transparent;
    }
    defs[m.name]=d;
    m.map=null;m.bumpMap=null;m.normalMap=null;m.emissiveMap=null;
    m.transparent=false;m.opacity=1;
    m.vertexColors=true;
    geoms.push(g);mats.push(m);sections.push([offset,g.index.count,mats.length-1]);offset+=g.index.count;
  }
  const geometry=mergeGeoms(geoms);geometry.clearGroups();
  for (const s of sections) geometry.addGroup(...s);
  const mesh=new THREE.Mesh(geometry,mats);mesh.name='SM_'+name;
  geometry.computeBoundingBox();
  for (const [k,a] of Object.entries(geometry.attributes)) {
    for (const v of a.array) if (!Number.isFinite(v)) throw Error(`${name} invalid ${k}`);
  }
  // Preserve vertex AO but clamp above-white tints for the glTF color contract.
  const c=geometry.attributes.color;for(let i=0;i<c.array.length;i++) c.array[i]=Math.min(1,Math.max(0,c.array[i]));
  const data=await new GLTFExporter().parseAsync(mesh,{binary:true,onlyVisible:true});
  fs.writeFileSync(path.join(output, name+'.glb'),Buffer.from(data));
  manifest.push({name,...meta,triangles:geometry.index.count/3,materials:mats.length,bounds:geometry.boundingBox});
  console.log('EXPORTED',name,geometry.index.count/3,'triangles',mats.length,'materials');
}
for (const [name,type,width,depth,stories,seed] of variants) {
  const B=batcher(),K=makeKit(B,extra);
  const lot={frame:new THREE.Matrix4(),width,depth,stories,commercial:true,corner:0,mirror:seed%2===0,district:'nightblock'};
  modules[type].generate({batcher:B,kit:K,extra},lot,makeRng(seed));
  await exportBatch(name,B,{type,width,depth,stories,seed});
}
for (const [name,method,args] of [
  ['Hydrant','hydrant',{}],['Streetlight','streetlight',{kind:'cobra'}],
  ['Mailbox','mailbox',{}],['BikeRack','bikeRack',{}],['TrashCan','trashCan',{}]
]) {
  const B=batcher(),K=makeKit(B,extra);
  K[method](new THREE.Matrix4(),args);
  await exportBatch(name,B,{type:'prop'});
}
fs.writeFileSync(path.join(output,'manifest.json'),JSON.stringify(manifest,null,2));
fs.writeFileSync(path.join(output,'material_defs.json'),JSON.stringify(defs,null,2));
