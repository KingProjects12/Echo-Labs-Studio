// Check the real Qt preview image and a decoded frame of the corresponding MP4.
// The second optional argument is the *previous* release's full reference MP4.
// Run after tests/check-looks.sh. No Node.js dependency in Echo Labs Studio.
import {readFileSync,readdirSync} from 'node:fs'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import { rgb, stream, region, H } from './frame-checks.mjs'

const root=process.argv[2]
assert(root,'Pass the test output directory')
const read=(...names)=>JSON.parse(readFileSync(join(root,...names),'utf8'))
const base=read('full','auto.studio')
function compare(label,mode,dir,file,time){
    const a=rgb(join(dir,'preview.png')),b=rgb(file,time)
    const frame=region(a,b,0,H)
    const lyric=mode==='timeline'?region(a,b,368,552):region(a,b,512,728)
    const wave=mode==='timeline'?region(a,b,688,944):region(a,b,952,1064)
    console.log(label,'RGB MAE',frame.mae.toFixed(2),'SSIM frame/lyrics/wave',
        ...[frame,lyric,wave].map(x=>x.ssim.toFixed(4)),'text and wave pixels',lyric.bright,wave.shown)
    assert.ok(lyric.bright>300&&wave.shown>800,'visible lyrics and waveform')
    assert.ok(frame.mae<5&&frame.ssim>.92,'frame mismatch')
    assert.ok(lyric.ssim>.84&&wave.ssim>.84,'lyric or waveform mismatch')
}
const names={'terminal-coal':'short','highlight-violet':'highlight','timeline-graphite':'timeline'}
const combinations=new Set()
for(const mode of ['terminal','highlight','timeline'])for(const palette of ['coal','graphite','wine','violet','blood']){
    const id=mode+'-'+palette,dir=join(root,names[id]||id)
    const p=JSON.parse(readFileSync(join(dir,'appearance.studio'),'utf8'))
    const log=readFileSync(join(dir,'check.log'),'utf8')
    assert.ok(log.includes('EXIT 0')&&log.includes('round trip 1')&&!log.includes('recognized rows='))
    assert.equal(p.scene.template,mode);assert.equal(p.scene.palette,palette)
    assert.equal(p.sha256,base.sha256);assert.deepEqual(p.lines,base.lines)
    const ms=Number(log.match(/preview at (\d+) ms from widget 720x1280/)[1])
    assert.equal(p.clip.startMs+ms,4300)
    const files=readdirSync(dir).filter(f=>f.endsWith('.mp4'))
    assert.equal(files.length,1)
    const file=join(dir,files[0])
    stream(file,p.clip.durationMs/1000)
    compare(id,mode,dir,file,ms/1000)
    combinations.add(id)
}
assert.equal(combinations.size,15)
if(process.argv[3])compare('legacy','terminal',join(root,'legacy'),process.argv[3],4.3)

const fragment=read('fragment','auto.studio')
assert.equal(fragment.detected,'en')
assert.equal(fragment.clip.startMs,26500)
assert.equal(fragment.clip.durationMs,9600)
const later=fragment.lines.flatMap(line=>line.words)
assert.equal(later.map(w=>w.text.toLowerCase()).join(' '),'wait for the morning train now we are ready to go home')
for(const [word,ms] of [[0,27800],[5,32700]]){
    const onset=later[word].beginMs
    assert(onset>=ms&&onset-ms<=160,'Incorrect offset in late fragment')
}
for(const ms of [26600,27700,30900,32600,35700])assert(!fragment.lines.some(l=>l.beginMs<=ms&&l.endMs>ms))
stream(join(root,'fragment','Morning Train.mp4'),9.6)
const changed=read('revised','checked.studio')
assert.equal(changed.lines[0].text,'Тихий сигнал')
assert.equal(changed.lines[0].beginMs,540)
assert.equal(changed.lines[0].locked,true)
assert.equal(changed.output.gainDb,-3)
assert.equal(changed.scene.template,'timeline')
assert.equal(changed.scene.palette,'wine')
console.log('Late interval, absolute timestamps and locked revisions OK')
