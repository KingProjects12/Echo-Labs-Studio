// Run against a freshly extracted x64 update before running Prepare.cmd.
import {readFileSync, readdirSync} from 'node:fs'
import {join} from 'node:path'
import assert from 'node:assert/strict'
const dir=process.argv[2]
assert(dir,'Pass the extracted update folder')
const exe='Echo Labs Studio.exe'
assert.deepEqual(readdirSync(dir).sort(),[exe,'Prepare.cmd','README.txt','licenses','runtime.txt'].sort())
const notices=readdirSync(join(dir,'licenses'))
assert(notices.every(s=>s.endsWith('.txt')))
for(const f of ['Notices.txt','Whisper-MIT.txt','DejaVu.txt','GPL-3.txt','LGPL-3.txt'])assert(notices.includes(f))
const list=readFileSync(join(dir,'runtime.txt'),'utf8').trim().split(/\r?\n/)
assert.equal(new Set(list).size,list.length)
assert(list.every(s=>!s.includes('..')&&!s.includes(':')&&!/[\s&%]/.test(s)&&
    /^(?:[a-z0-9+_.-]+\.dll|qt\.conf|(?:plugins|qml)\\.+(?:\.dll|\.qml|qmldir)|models\\ggml-[a-z0-9_.-]+\.bin|tools\\(?:ffmpeg|ffprobe)\.exe)$/i.test(s)))
const data=readFileSync(join(dir,exe))
const u16=o=>data.readUInt16LE(o),u32=o=>data.readUInt32LE(o)
const pe=u32(0x3c)
assert.equal(u32(pe),0x4550);assert.equal(u16(pe+4),0x8664)
const section=pe+24+u16(pe+20)
let start,va
for(let i=0;i<u16(pe+6);i++){
    const off=section+40*i
    if(data.toString('ascii',off,off+5)==='.rsrc'){
        start=u32(off+20);va=u32(off+12)
    }
}
assert(start&&va)
const resources=new Map()
function visit(o,keys=[]){
    const n=u16(o+12)+u16(o+14)
    for(let i=0;i<n;i++){
        const pos=o+16+8*i, key=u32(pos), entry=u32(pos+4)
        const addr=start+(entry&0x7fffffff)
        if(entry>>>31)visit(addr,[...keys,key])
        else{
            const offset=start+u32(addr)-va
            const buffer=data.subarray(offset,offset+u32(addr+4))
            if(!resources.has(keys[0]))resources.set(keys[0],new Map())
            resources.get(keys[0]).set(keys[1],buffer)
        }
    }
}
visit(start)
const images=resources.get(3),group=resources.get(14).get(1)
const version=[...resources.get(16).values()][0].toString('utf16le')
for(const [k,v] of Object.entries({OriginalFilename:exe,ProductName:'Echo Labs Studio',FileVersion:'0.9.3',ProductVersion:'0.9.3'})){
    assert(version.includes(k+'\0'+v+'\0')||version.includes(k+'\0\0'+v+'\0'),k)
}
const ico=readFileSync(new URL('../assets/studio.ico',import.meta.url))
const sizes=[16,20,24,28,32,40,48,64,96,128,256]
assert.equal(images.size,sizes.length)
assert.equal(group.readUInt16LE(4),sizes.length)
assert.equal(ico.readUInt16LE(4),sizes.length)
for(const [i,size] of sizes.entries()){
    const p=6+14*i,k=6+16*i
    assert.equal(group[p]||256,size);assert.equal(group[p+1]||256,size)
    const image=images.get(group.readUInt16LE(p+12))
    const offset=ico.readUInt32LE(k+12),length=ico.readUInt32LE(k+8)
    assert.equal(image.length,length)
    assert(image.equals(ico.subarray(offset,offset+length)))
}
console.log(exe,'0.9.3 x64, icon sizes',sizes.join(', '),'and update inventory OK')
