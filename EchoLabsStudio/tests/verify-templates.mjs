// Ten representative exports. The CTest appearance test exercises all 100 pairs.
import {readFileSync, readdirSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {join, resolve} from 'node:path'
import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
import {rgb, stream, region, H} from './frame-checks.mjs'

const root=process.argv[2]
assert(root,'Pass the directory containing the ten template exports')
const pairs=[["terminal","coal"],
    ["highlight","violet"],
    ["timeline","graphite"],
    ["orbit","lagoon"],
    ["stack","rose"],
    ["pulse","ember"],
    ["split","blood"],
    ["ribbon","lime"],
    ["echo","cobalt"],
    ["meter","wine"]]
const hash=b=>createHash('sha256').update(b).digest('hex')
function samples(file,start){
    return execFileSync('ffmpeg',['-v','error','-nostdin','-i',file,'-ss',String(start),
        '-t','1.5','-vn','-ac','1','-ar','48000','-f','s16le','pipe:1'])
}
function similarity(x,y){
    let xx=0,yy=0,xy=0
    assert(x.length>=143900&&y.length>=143900)
    for(let i=0;i+1<Math.min(x.length,y.length);i+=2){
        const a=x.readInt16LE(i),b=y.readInt16LE(i)
        xx+=a*a;yy+=b*b;xy+=a*b
    }
    return xy/Math.sqrt(xx*yy)
}
let first
const frames=new Set()
for(const [mode,color] of pairs){
    const dir=join(root,mode)
    const p=JSON.parse(readFileSync(join(dir,'appearance.studio'),'utf8'))
    const log=readFileSync(join(dir,'check.log'),'utf8')
    assert(log.includes('round trip 1')&&log.includes('EXIT 0')&&log.includes('preview at 800 ms'))
    assert.equal(p.scene.template,mode);assert.equal(p.scene.palette,color)
    assert.deepEqual([p.clip.startMs,p.clip.durationMs,p.clip.autoStart],[3200,1500,false])
    assert(p.lines.some(l=>l.beginMs<=4000&&l.endMs>4000),'sample during a vocal line')
    const original=resolve(dir,p.source)
    assert.equal(hash(readFileSync(original)),p.sha256)
    if(!first)first=p
    assert.deepEqual(p.lines,first.lines);assert.equal(p.sha256,first.sha256)
    const files=readdirSync(dir).filter(n=>n.endsWith('.mp4'))
    assert.equal(files.length,1)
    const file=join(dir,files[0])
    stream(file,1.5)
    const a=rgb(join(dir,'preview.png')),b=rgb(file,.8)
    frames.add(hash(b))
    const frame=region(a,b,0,H),focus=region(a,b,352,960)
    const correlation=similarity(samples(original,3.2),samples(file,0))
    console.log(mode,color,'SSIM',frame.ssim.toFixed(4),'center',focus.ssim.toFixed(4),
        'bright pixels',focus.bright,'audio',correlation.toFixed(5))
    assert(frame.ssim>.92&&focus.ssim>.84&&frame.mae<5&&focus.bright>300,'picture mismatch')
    assert(correlation>.98,'wrong audio interval or silent clip')
}
assert.equal(frames.size,10)
console.log('10 unique 1080 x 1920 MP4s at 60 fps, 90 frames each, matching audio and preview')
