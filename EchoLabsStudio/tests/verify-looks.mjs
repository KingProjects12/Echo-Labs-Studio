// Check the real Qt preview image and a decoded frame of the corresponding MP4.
// The second optional argument is the *previous* release's full reference MP4.
// Run after tests/check-looks.sh. No Node.js dependency in Echo Labs Studio.
import {readFileSync,readdirSync} from 'node:fs'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'

const root=process.argv[2]
assert(root,'Pass the test output directory')
const read=(...names)=>JSON.parse(readFileSync(join(root,...names),'utf8'))
const base=read('full','auto.clsproj')
const W=720,H=1280

function rgb(file,t){
    const seek=t===undefined?[]:['-ss',String(t)]
    const args=['-v','error','-nostdin',...seek,'-i',file,'-frames:v','1','-an',
        '-vf','scale=720:1280:flags=lanczos,format=rgb24','-f','rawvideo','pipe:1']
    const pixels=execFileSync('ffmpeg',args,{maxBuffer:4*W*H})
    assert.equal(pixels.length,3*W*H)
    return pixels
}
function stream(file,seconds){
    const {streams}=JSON.parse(execFileSync('ffprobe',['-v','error','-show_streams','-of','json',file]))
    const v=streams.find(x=>x.codec_type==='video'),a=streams.find(x=>x.codec_type==='audio')
    assert.deepEqual([v.width,v.height,v.codec_name,v.pix_fmt,v.avg_frame_rate,v.r_frame_rate,v.color_space],
        [1080,1920,'h264','yuv420p','60/1','60/1','bt709'])
    assert.deepEqual([a.codec_name,a.profile,Number(a.sample_rate),a.channels],['aac','LC',48000,2])
    assert.equal(Number(v.nb_frames),Math.round(seconds*60))
    for(const x of [a,v])assert.ok(Math.abs(+x.duration-seconds)<=.05)
    assert.ok(Math.abs(+v.duration-Number(a.duration))<=.05)
    assert.ok(Math.abs(+v.start_time-Number(a.start_time))<=.05)
}
const luma=(b,i)=>(54*b[i]+183*b[i+1]+19*b[i+2])/256
// Mean absolute RGB difference and block SSIM on luma. Compare lyrics and
// waveform separately so that large dark margins cannot mask a missing element.
function region(a,b,y0,y1){
    let err=0,ssim=0,blocks=0,shown=0,bright=0
    for(let y=y0;y<y1;y+=8)for(let x=40;x<W-40;x+=8){
        let m=0,n=0,s=0,t=0,c=0
        for(let dy=0;dy<8;dy++)for(let dx=0;dx<8;dx++){
            const i=((y+dy)*W+x+dx)*3
            const v=luma(a,i),w=luma(b,i)
            err+=Math.abs(a[i]-b[i])+Math.abs(a[i+1]-b[i+1])+Math.abs(a[i+2]-b[i+2])
            m+=v;n+=w;s+=v*v;t+=w*w;c+=v*w
            if(w>70)shown++
            if(w>175)bright++
        }
        m/=64;n/=64
        s=s/64-m*m;t=t/64-n*n;c=c/64-m*n
        ssim+=(2*m*n+6.5025)*(2*c+58.5225)/((m*m+n*n+6.5025)*(s+t+58.5225))
        blocks++
    }
    return {mae:err/(blocks*64*3),ssim:ssim/blocks,shown,bright}
}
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
    const p=JSON.parse(readFileSync(join(dir,'appearance.clsproj'),'utf8'))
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

const fragment=read('fragment','auto.clsproj')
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
const changed=read('revised','checked.clsproj')
assert.equal(changed.lines[0].text,'Тихий сигнал')
assert.equal(changed.lines[0].beginMs,540)
assert.equal(changed.lines[0].locked,true)
assert.equal(changed.output.gainDb,-3)
assert.equal(changed.scene.template,'timeline')
assert.equal(changed.scene.palette,'wine')
console.log('Late interval, absolute timestamps and locked revisions OK')
