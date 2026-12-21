// Optional end-to-end check. No Node.js dependency in the application.
import {readFileSync,readdirSync} from 'node:fs'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import {createHash} from 'node:crypto'

const root=process.argv[2]
assert(root,'Pass the test output directory')
const run=(tool,args)=>execFileSync(tool,args,{maxBuffer:32*1024*1024})
const ff=(...args)=>run('ffmpeg',['-nostdin','-v','error',...args])
const p=JSON.parse(readFileSync(join(root,'full','auto.clsproj'),'utf8'))
assert.equal(p.clip.startMs,0)
assert.equal(p.clip.durationMs,36700)
assert.equal(p.clip.autoStart,false)
assert.equal(p.output.gainDb,0)
const reference=[
    [3450,5370,'the lights are shining in the city'],
    [8200,9833,'we can hear the falling rain'],
    [27800,29334,'wait for the morning train'],
    [32700,34587,'now we are ready to go home']
]
const words=p.lines.flatMap(line=>line.words)
const err=reference.map(([begin,end,expected])=>{
    const group=words.filter(w=>w.beginMs>=begin-50&&w.beginMs<end)
    assert(group.length>0)
    const transcript=group.map(w=>w.text.toLowerCase()).join(' ')
    assert.equal(transcript,expected)
    assert.ok(group[0].beginMs>=begin&&group[0].beginMs-begin<=160,'early or late onset')
    assert.ok(Math.abs(group.at(-1).endMs-end)<240,'tail overrun or cut')
    return group[0].beginMs-begin
})
assert.equal(words.length,25)
for(const t of [200,1800,3430,6000,7500,11000,19100,26700,27750,31000,32690,35400]){
    assert.ok(!p.lines.some(l=>l.beginMs<=t&&t<l.endMs),'lyric in break at '+t)
}
console.log('English words',words.length,'onset error ms',err.join(', '))
function media(name,expectedSec){
    const folder=join(root,name)
    const files=readdirSync(folder).filter(f=>f.toLowerCase().endsWith('.mp4'))
    assert.equal(files.length,1,'Run with an empty output directory')
    const file=join(folder,files[0])
    const log=readFileSync(join(folder,'check.log'),'utf8')
    assert(log.includes('EXIT 0'))
    if(name!=='full')assert(!log.includes('recognized rows='))
    const info=JSON.parse(run('ffprobe',['-v','error','-show_streams','-of','json',file]))
    const v=info.streams.find(x=>x.codec_type==='video'),a=info.streams.find(x=>x.codec_type==='audio')
    assert.deepEqual([v.width,v.height,v.codec_name,v.pix_fmt,v.r_frame_rate,v.avg_frame_rate,v.color_space],[1080,1920,'h264','yuv420p','60/1','60/1','bt709'])
    assert.deepEqual([a.codec_name,a.profile,Number(a.sample_rate),a.channels],['aac','LC',48000,2])
    assert.equal(Number(v.nb_frames),Math.round(expectedSec*60))
    assert.ok(Math.abs(+v.duration-expectedSec)<=.05&&Math.abs(+v.duration-Number(a.duration))<=.05)
    assert.ok(Math.abs(+v.start_time-Number(a.start_time))<=.05)
    const pcm=ff('-i',file,'-map','0:a:0','-f','f32le','pipe:1')
    let energy=0
    const samples=Math.min(expectedSec*96000,pcm.length/4)
    for(let i=0;i<samples;i++){const s=pcm.readFloatLE(4*i);energy+=s*s}
    const db=10*Math.log10(energy/samples)
    assert.ok(db>-62&&db<0)
    console.log(name,v.nb_frames,'frames, video',v.duration,'AAC',a.duration,'s, RMS',db.toFixed(4),'dBFS')
    return {db,file,v,a}
}
function glyphs(file,seconds){
    const raw=ff('-ss',String(seconds),'-i',file,'-frames:v','1','-vf','crop=798:170:140:866,format=rgb24','-f','rawvideo','pipe:1')
    assert.equal(raw.length,798*170*3)
    // A warm palette can have many bright particles, each up to 20 px high.
    // Count only connected marks taller than a spark (glyphs or the cursor).
    const width=798,height=170,mask=new Uint8Array(width*height)
    for(let i=0;i<mask.length;i++)mask[i]=raw[3*i]>165&&raw[3*i+1]>100&&raw[3*i+2]>100
    let pixels=0
    for(let n=0;n<mask.length;n++)if(mask[n]){
        const todo=[n]
        mask[n]=0
        let low=height,high=0,count=0
        while(todo.length){
            const pos=todo.pop(),x=pos%width,y=Math.floor(pos/width)
            low=Math.min(low,y);high=Math.max(high,y);count++
            for(const i of [pos-width,pos+width,x?pos-1:-1,x+1<width?pos+1:-1]){
                if(mask[i]){mask[i]=0;todo.push(i)}
            }
        }
        if(high-low+1>=24)pixels+=count
    }
    return pixels
}
function inspect(video,quiet,vocal){
    const gaps=quiet.map(t=>glyphs(video.file,t)),lines=vocal.map(t=>glyphs(video.file,t))
    console.log('central glyph pixels, pauses',gaps.join(','),'vocals',lines.join(','))
    assert.equal(Math.max(...gaps),0)
    assert.ok(Math.min(...lines)>100)
}
const full=media('full',36.7),unity=media('short',9.6),quiet=media('minus3',9.6)
inspect(full,[1,3.4,6,15,24,27.7,30.6,36],[4.3,8.9,28.5,33.7])
inspect(unity,[.3,1.4,4.2,9.3],[2.3,6.9])
const videoHash=file=>createHash('sha256').update(ff('-i',file,'-map','0:v:0','-c:v','copy','-f','h264','pipe:1')).digest('hex')
assert.equal(videoHash(unity.file),videoHash(quiet.file),'video changed when adjusting audio')
assert.equal(unity.v.duration,quiet.v.duration)
assert.equal(unity.a.duration,quiet.a.duration)
const delta=quiet.db-unity.db
console.log('unchanged H.264, audio difference',delta.toFixed(4),'dB')
assert(Math.abs(delta+3)<.12)
