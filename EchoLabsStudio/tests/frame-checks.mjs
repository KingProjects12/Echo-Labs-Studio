// Decode MP4 streams and compare them with a frame from the preview widget.
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'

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

export { rgb, stream, region, H }
