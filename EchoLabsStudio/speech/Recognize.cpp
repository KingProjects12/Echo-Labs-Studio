#include "speech/Recognize.h"
#include "speech/Worker.h"
#include "whisper.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QCryptographicHash>
#include <QThread>
#include <QSet>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <optional>
#ifdef CLS_ASR_VULKAN_WORKER
#include "ggml-backend.h"
#endif
#include <algorithm>
#include <cmath>
#include <mutex>

namespace cls {
static const QString english="bfdff4894dcb76bbf647d56263ea2a96645423f1669176f4844a1bf8e478ad30";
static const QString base="422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898";
static const QString small="ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb";
static const QString turbo="394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2";
static constexpr qint64 turboSize=574041195;
static const QString vadHash="29940d98d42b91fbd05ce489f3ecf7c72f0a42f027e4875919a28fb4c04ea2cf";
static QString pack(){return QCoreApplication::applicationDirPath()+"/models/";}
static QString primaryModel(){
    if(qEnvironmentVariableIsSet("CLS_MODEL"))return qEnvironmentVariable("CLS_MODEL");
    QString custom=homeDir()+"/model.bin";
    if(QFileInfo::exists(custom))return custom;
    const auto bundled=pack()+"ggml-large-v3-turbo-q5_0.bin";
    if(QFileInfo(bundled).size()==turboSize)return bundled;
    return pack()+"ggml-base-q5_1.bin";
}
QString modelPath(QString language){
    auto primary=primaryModel();
    if(language=="en"&&QFileInfo(primary).fileName()=="ggml-base-q5_1.bin"){
        auto extra=QFileInfo(primary).dir().filePath("ggml-small.en-q5_1.bin");
        if(QFileInfo(extra).size()==190098681)return extra;
    }
    return primary;
}
QString modelName(QString language){
    auto size=QFileInfo(modelPath(language)).size();
    if(size==turboSize)return "Whisper Large-v3 Turbo · CPU";
    if(size==190098681)return "Whisper Small.en · CPU";
    return size==59707625?"Whisper Base · CPU":size==190085487?"Whisper Small · CPU":"Model unavailable";
}
static QString validateModel(const QString &file,const Job &job) {
    if(!QFileInfo(file).isFile())throw Error("Whisper model missing. Import ggml-large-v3-turbo-q5_0.bin or use lyrics or subtitles.");
    auto size=QFileInfo(file).size();
    if(size==turboSize&&digest(file,job)==turbo)return turbo;
    if(size==190098681&&QFileInfo(file).fileName()=="ggml-small.en-q5_1.bin"&&digest(file,job)==english)return english;
    if(size==59707625||size==190085487){
        QString hash=digest(file,job);
        if(hash==base||hash==small)return hash;
    }
    throw Error("Model failed SHA-256 verification. Use the supported Whisper Large-v3 Turbo model or a verified multilingual Base/Small model.");
}
QString installModel(const QString &file,const Job &job){
    job.report("Verifying model",30);
    validateModel(file,job);
    QFile f(file);if(!f.open(QIODevice::ReadOnly))throw Error("Cannot read the model.");
    job.report("Saving model to your profile",75);
    auto b=f.readAll();auto hash=QString::fromLatin1(QCryptographicHash::hash(b,QCryptographicHash::Sha256).toHex());
    if(hash!=base&&hash!=small&&hash!=turbo)throw Error("Model read error. Import it again.");
    job.check();saveAtomic(homeDir()+"/model.bin",b);return modelName();
}
void clearCache() {
    QDir d(cacheDir());
    for(const auto &f:d.entryList({"*.json"},QDir::Files|QDir::NoSymLinks))
        if(!d.remove(f))throw Error("Could not delete a cache file.");
}
static whisper_model_loader loader(QFile &f){
    whisper_model_loader l{};
    l.context=&f;
    l.read=[](void *p,void *out,size_t n){
        auto count=static_cast<QFile*>(p)->read(static_cast<char*>(out),qint64(n));
        return size_t(qMax(qint64(0),count));
    };
    l.eof=[](void *p){return static_cast<QFile*>(p)->atEnd();};
    l.close=[](void *p){static_cast<QFile*>(p)->close();};
    return l;
}
static int threads(){return qBound(1,QThread::idealThreadCount()-1,6);}
// All boundaries are in milliseconds on the source timeline, even for manual clips.
struct Passage { int first=0,last=0; bool uncertain=false; };
struct Map {
    QVector<Passage> spans;
    bool available=false;
    // Keep measured VAD frames separately. Extended decode windows are not
    // evidence of vocals throughout their full length.
    int first=0;
    QVector<float> probabilities;
};
static int vocalSupport(const Map &map,int start,int end){
    int ms=0;
    for(int k=qMax(0,(start-map.first)/32);k<map.probabilities.size();++k){
        int from=map.first+k*32;
        if(from>=end)break;
        if(map.probabilities[k]>=.22f)
            ms+=qMax(0,qMin(end,from+32)-qMax(start,from));
    }
    return ms;
}
static void focusVoice(QVector<float> &data){
    // This copy is only used by the recognizer. Keep consonants while reducing
    // sub-bass that competes with the centre channel of the vocal.
    float low=0,hi=0;double energy=0;
    for(auto &sample:data){
        low+=.053f*(sample-low);
        hi+=.87f*(sample-low-hi);
        sample=hi;energy+=double(hi)*hi;
    }
    float norm=float(qBound(.65, .118/std::sqrt(energy/qMax(1LL,qint64(data.size()))+1.e-9), 4.));
    for(auto &sample:data)sample=qBound(-.97f,norm*sample,.97f);
}
static Map voiceMap(const Project &p,const Job &job,const QString &model) {
    const int start=p.clip.automatic?0:p.clip.start;
    const int stop=p.clip.automatic?p.duration():p.clip.end();
    auto file=QFileInfo(model).dir().filePath("ggml-silero-v5.1.2.bin");
    if(!QFileInfo::exists(file))file=pack()+"ggml-silero-v5.1.2.bin";
    if(!QFileInfo::exists(file)||QFileInfo(file).size()!=885098||digest(file,job)!=vadHash)return {};
    QFile vf(file);if(!vf.open(QIODevice::ReadOnly))return {};
    auto cfg=whisper_vad_default_context_params();cfg.use_gpu=false;cfg.n_threads=1;
    auto source=loader(vf);
    std::unique_ptr<whisper_vad_context,decltype(&whisper_vad_free)> vad(whisper_vad_init_with_params(&source,cfg),whisper_vad_free);
    if(!vad)return {};
    constexpr int hop=32,block=800; // Silero uses 512 samples at 16 kHz.
    QVector<float> probs((stop-start+hop-1)/hop,0);
    for(int k=0;k<probs.size();k+=block){
        job.report("Detecting vocals and pauses",5+int(22LL*k/qMax(qsizetype(1),probs.size())));
        int from=qMax(0,k-24),to=qMin(int(probs.size()),k+block+24);
        int a=start+from*hop;
        auto audio=samples(p.audio,a,qMin(stop-a,(to-from)*hop));
        if(audio.size()<512)break;
        for(int pass=0;pass<2;++pass){
            if(pass)focusVoice(audio);
            job.check();
            if(!whisper_vad_detect_speech(vad.get(),audio.constData(),audio.size()))return {};
            auto v=whisper_vad_probs(vad.get());
            int n=whisper_vad_n_probs(vad.get());
            for(int i=k;i<qMin(k+block,to)&&i-from<n;++i)
                probs[i]=qMax(probs[i],v[i-from]*(pass?.94f:1.f));
        }
    }
    Map result;result.available=true;
    for(int i=0;i<probs.size();){
        if(probs[i]<.40f){++i;continue;}
        int a=i,strong=0;float highest=0;
        for(;i<probs.size()&&probs[i]>.31f;++i){
            if(probs[i]>.68f)++strong;
            highest=qMax(highest,probs[i]);
        }
        if(!((i-a>=4&&strong>=2)||(i-a>=9&&highest>=.50f)||
             (!result.spans.isEmpty()&&i-a>=8&&highest>=.46f)))continue;
        int first=start+a*hop+hop/2;
        int last=qMin(stop,start+i*hop+48);
        if(last-first<90)continue;
        // Bridge short breaks inside a sentence. Longer gaps are never sent to
        // the ASR together with a different verse, even if a 28 s boundary falls in it.
        if(!result.spans.isEmpty()&&first-result.spans.last().last<630){
            auto &previous=result.spans.last();previous.last=last;
            previous.uncertain=previous.uncertain&&highest<.85f;
        }else result.spans.append({first,last,highest<.85f});
    }
    // A heavily mixed sung passage may only have a short strong attack.
    // Use adjacent weak vocal evidence to recover its context. Stop on a long
    // instrumental gap, never extending back into the introduction.
    for(int n=0;n<result.spans.size();++n){
        auto &island=result.spans[n];
        if(!island.uncertain&&island.last-island.first>480)continue;
        int stopAt=n+1<result.spans.size()?result.spans[n+1].first-180:stop;
        int weak=0;
        for(int k=(island.last-start+hop-1)/hop;k<probs.size()&&start+k*hop<stopAt;++k){
            int t=start+k*hop;if(t-island.last>2100)break;
            weak=probs[k]>.13f?weak+1:0;
            if(weak>=4)island.last=qMin(stopAt,t+hop+48);
        }
        if(island.last-island.first<550)island.last=qMin(stopAt,island.first+1400);
    }
    // Silero is trained for speech. In a dense mix it sometimes recognises
    // just the attacks. Bridge nearby weak detections, but keep confident
    // isolated phrases separate so a real break cannot acquire subtitles.
    QVector<Passage> joined;
    for(auto item:result.spans){
        int strong=0;
        for(int k=(item.first-start)/hop;k<probs.size()&&start+k*hop<item.last;++k)
            if(probs[k]>.93f)++strong;
        const bool mixed=strong<12;
        if(mixed){
            int lastSignal=item.last;
            for(int k=(item.last-start)/hop;k<probs.size();++k){
                int t=start+k*hop;
                if(t-lastSignal>3200||t-item.last>24000)break;
                if(probs[k]>.13f)lastSignal=t+hop;
            }
            int end=qMin(stop,lastSignal+1950);
            // Never bridge a sustained near-silent break just because the
            // candidate was faint. Norms are relative to the whole song.
            int quiet=0;
            for(int t=item.last;t<end;t+=hop){
                quiet=p.audio->at(t).energy<.075f?quiet+1:0;
                if(quiet>=8){end=qMax(item.last,t-quiet*hop);break;}
            }
            item.last=end;
            item.uncertain=true;
        }
        if(!joined.isEmpty()&&item.first<=joined.last().last+(mixed?1000:160)){
            joined.last().last=qMax(joined.last().last,item.last);
            joined.last().uncertain|=item.uncertain;
        }else joined.append(item);
    }
    result.spans=joined;result.first=start;result.probabilities=std::move(probs);return result;
}
static QVector<Passage> splitLong(const Project &p,const QVector<Passage> &spans,int start,int stop,int maxWindow=27200){
    QVector<Passage> result;
    for(auto region:spans){
        region.first=qMax(start,region.first);region.last=qMin(stop,region.last);
        if(region.last-region.first<220)continue;
        while(region.last-region.first>maxWindow){
            const int near=region.first+maxWindow-qMin(600,maxWindow/10);
            const int far=region.first+maxWindow-qMin(6500,maxWindow/3);
            double best=2;int cut=(near+far)/2;
            // Prefer a quiet syllable boundary to a fixed cut through a word.
            for(int ms=far;ms<=near;ms+=20){
                double e=p.audio->at(ms).energy+.24*p.audio->at(ms-35).energy+.24*p.audio->at(ms+35).energy;
                if(e<best){cut=ms;best=e;}
            }
            result.append({region.first,cut,region.uncertain});region.first=cut;
        }
        result.append(region);
    }
    return result;
}
static bool badPhrase(QString s) {
    static const QRegularExpression unwanted(
        R"(^\s*[\[\(\{♪♫]|^(music|instrumental|applause|музыка|аплодисменты|тишина|субтитры|thank you for watching|спасибо за просмотр)[\s!.,]*$)",
        QRegularExpression::CaseInsensitiveOption);
    return s.size()>1200||unwanted.match(s).hasMatch()||tokens(s).isEmpty();
}
static QVector<Word> timings(whisper_context *ctx,int seg,int origin,int limit){
    QVector<Word> result;
    QByteArray raw;int start=-1,end=-1,n=0;double sum=0;
    auto flush=[&]{
        auto parts=tokens(QString::fromUtf8(raw));
        if(parts.size()==1&&start>=origin&&end>start)
            result.append(Word{parts[0],start,qMin(end,limit),sum/qMax(1,n),false});
        raw.clear();start=-1;end=-1;n=0;sum=0;
    };
    for(int i=0;i<whisper_full_n_tokens(ctx,seg);++i){
        auto d=whisper_full_get_token_data(ctx,seg,i);
        if(d.id>=whisper_token_eot(ctx))continue;
        QByteArray bytes=whisper_full_get_token_text(ctx,seg,i);
        if(bytes.startsWith(' ')&&!raw.isEmpty())flush();
        if(start<0)start=origin+int(d.t0*10);
        end=qMax(end,origin+int(d.t1*10));raw+=bytes;
        if(std::isfinite(d.p)){sum+=d.p;++n;}
    }
    flush();return result;
}
static QString wordKey(QString text){
    return text.normalized(QString::NormalizationForm_KC).toCaseFolded()
        .remove(QChar(0x2019)).remove('\'');
}

RepairedTiming repairWhisperTiming(QString text,int start,int end,const QVector<Word> &raw){
    const auto wanted=tokens(text);
    const int n=int(wanted.size());
    if(n==0||end-start<n)throw Error("Invalid Whisper timing.");
    QVector<Word> anchors;
    QStringList keys;
    double confidence=0;int measured=0;
    for(auto word:raw){
        if(!std::isfinite(word.probability))continue;
        word.probability=qBound(0.,word.probability,1.);
        confidence+=word.probability;++measured;
        if(word.estimated||word.probability<.2)continue;
        word.begin=qMax(start,word.begin);word.end=qMin(end,word.end);
        if(word.end-word.begin<35||word.end-word.begin>4800)continue;
        if(!anchors.isEmpty()&&word.begin<anchors.last().end)continue;
        anchors.append(word);keys.append(wordKey(word.text));
    }
    confidence=measured?confidence/measured:.38;
    // A word can be missing or malformed even though its neighbors have
    // trustworthy timestamps. Match those neighbors monotonically; don't
    // discard the entire segment's timestamps because of one broken token.
    const int m=int(anchors.size());
    QVector<int> map(n,-1);
    if(m){
        QVector<int> dp(m+1,0),after(m+1,0);
        QByteArray trace(n*m,0);
        for(int i=n-1;i>=0;--i){
            const QString key=wordKey(wanted[i]);
            for(int j=m-1;j>=0;--j){
                if(key==keys[j]){dp[j]=after[j+1]+1;trace[i*m+j]=1;}
                else if(dp[j+1]>after[j]){dp[j]=dp[j+1];trace[i*m+j]=2;}
                else{dp[j]=after[j];trace[i*m+j]=3;}
            }
            dp.swap(after);
        }
        for(int i=0,j=0;i<n&&j<m;){
            switch(trace[i*m+j]){
                case 1:map[i++]=j++;break;
                case 2:++j;break;
                default:++i;break;
            }
        }
    }
    // Leave room for untimed neighbors instead of moving a good anchor.
    // If an anchor makes it physically impossible to time missing words, it
    // cannot be trusted for this pass. A local retry can recover the phrase.
    bool retry=false;int count=0,last=start;
    for(int i=0,previous=-1;i<n;++i)if(map[i]>=0){
        const auto &w=anchors[map[i]];
        if(w.begin-last<i-previous-1||end-w.end<n-i-1){map[i]=-1;retry=true;continue;}
        last=w.end;previous=i;++count;
    }
    if(!count){
        const int cap=qMax(1400,n*900);
        retry|=end-start>cap || end-start<n*75;
        auto line=estimated(text,start,qMin(end,start+cap),"whisper");
        for(auto &w:line.words)w.probability=confidence;
        line.review=true;
        return {line,retry};
    }
    Line line;line.text=text.simplified();line.source="whisper";
    for(int i=0;i<n;){
        if(map[i]>=0){
            auto w=anchors[map[i]];w.text=wanted[i];line.words.append(w);++i;continue;
        }
        int j=i+1;while(j<n&&map[j]<0)++j;
        const int lo=line.words.isEmpty()?start:line.words.last().end;
        const int hi=j==n?end:anchors[map[j]].begin;
        const int cap=qMax(700,(j-i)*750);
        // Keep genuine pauses. Missing leading words belong near the next
        // anchor, not at the start of the entire Whisper window.
        const int a=i==0?qMax(lo,hi-cap):lo;
        const int b=qMin(hi,a+cap);
        if(b-a<j-i){
            auto fallback=estimated(text,start,qMin(end,start+qMax(1400,n*900)),"whisper");
            for(auto &w:fallback.words)w.probability=confidence;
            fallback.review=true;
            return {fallback,true};
        }
        auto part=estimated(wanted.mid(i,j-i).join(" "),a,b,"whisper");
        for(auto w:part.words){w.probability=confidence;line.words.append(w);}
        retry|=hi-lo>cap*3; // an uncertain multi-second hold merits a shorter decode
        i=j;
    }
    line.begin=line.words.first().begin;line.end=line.words.last().end;
    line.review=count!=n||confidence<.64;
    for(const auto &w:line.words)line.review|=w.probability<.55;
    // A group of compressed model tokens can be a hallucination instead
    // of rapid vocals. Re-examine it locally before assigning timestamps.
    retry|=n>=3&&line.end-line.begin<n*75;
    return {line,retry};
}
TimingEvidence speechTimingEvidence(const Track &audio,const Line &line,int supportMs,bool wide,bool leading){
    if(line.locked||line.source!="whisper")return TimingEvidence::Keep;
    const int length=line.end-line.begin;
    if(length<=0||line.words.isEmpty())return TimingEvidence::Reject;
    int measured=0,quiet=0;
    if(audio&&!audio->levels.isEmpty()){
        for(int ms=line.begin;ms<line.end;ms+=20){
            auto v=audio->at(ms);++measured;
            if(v.peak<.0008f||v.energy<.035f)++quiet;
        }
    }
    // Even confident text cannot originate in measured digital silence.
    // Do not mistake relatively quiet singing for silence in a loud mix.
    if(!supportMs&&measured>=4&&quiet*10>=measured*9)return TimingEvidence::Reject;
    if(!wide||supportMs>=length/4)return TimingEvidence::Keep;
    double confidence=0;int exact=0;
    for(const auto &w:line.words){confidence+=w.probability;exact+=!w.estimated;}
    if(confidence/line.words.size()<.62||length<75*line.words.size())
        return TimingEvidence::Reject;
    // Sparse Silero evidence is never a mandatory gate for singing. But
    // the first unsupported phrase (which may set the automatic clip start)
    // and rows with predominantly guessed timestamps need a shorter retry.
    if(leading||exact*2<line.words.size())return TimingEvidence::Retry;
    return TimingEvidence::Keep;
}
struct SegmentBatch { Lines rows; bool retry=false; };
static SegmentBatch segments(whisper_context *ctx,int origin,int limit,int voiceOnset) {
    SegmentBatch batch;auto &rows=batch.rows;int last=origin;
    for(int s=0;s<whisper_full_n_segments(ctx);++s){
        int start=qMax(last,origin+int(whisper_full_get_segment_t0(ctx,s)*10));
        int end=qMin(limit,origin+int(whisper_full_get_segment_t1(ctx,s)*10));
        auto text=QString::fromUtf8(whisper_full_get_segment_text(ctx,s)).simplified();
        const double noSpeech=whisper_full_get_segment_no_speech_prob(ctx,s);
        if(badPhrase(text)||end-start<60||noSpeech>.90f)continue;
        auto words=timings(ctx,s,origin,limit);
        // Snap only an unanchored first phrase toward the measured vocal
        // onset. A reliable model timestamp may precede the VAD attack.
        if(rows.isEmpty()&&words.isEmpty()&&voiceOnset>=0&&voiceOnset<end-140&&voiceOnset>start+80)
            start=voiceOnset;
        if(end-start<tokens(text).size())continue;
        double confidence=0;
        for(auto &w:words)confidence+=w.probability;
        confidence=words.isEmpty()?.38:confidence/words.size();
        if(confidence<.16)continue;
        auto repaired=repairWhisperTiming(text,start,end,words);
        auto l=std::move(repaired.line);batch.retry|=repaired.retry;
        l.review|=noSpeech>.45;
        if(!rows.isEmpty()&&rows.last().text==l.text&&confidence<.35)continue;
        // Break at punctuation and pauses before the character wrapping pass.
        static const QRegularExpression breaks(R"([,;:.!?…]+(?:\s+|$))");
        QSet<int> cuts;int count=0;
        for(const auto &part:text.split(breaks,Qt::SkipEmptyParts)){
            count+=tokens(part).size();cuts.insert(count);
        }
        int first=0;
        for(int k=0;k<l.words.size();++k){
            bool final=k+1==l.words.size();
            int remain=int(l.words.size()-k-1);
            bool pause=!final&&l.words[k+1].begin-l.words[k].end>=350;
            bool separate=cuts.contains(k+1)&&k-first>=1;
            if(!final&&!pause&&!separate&&!(k-first>=3&&remain>=2))continue;
            Line a=l;a.words=l.words.mid(first,k-first+1);
            a.begin=a.words.first().begin;a.end=a.words.last().end;
            QStringList content;
            a.review=noSpeech>.45;
            for(auto &w:a.words){content<<w.text;if(w.estimated||w.probability<.55)a.review=true;}
            if(first||!final)a.text=content.join(" ");
            rows.append(a);first=k+1;
        }
        last=end;
    }
    return batch;
}
#if defined(Q_OS_WIN) && !defined(CLS_ASR_VULKAN_WORKER)
static std::optional<Speech> tryVulkanWorker(const Project &p,const QString &model,const Job &job,bool fresh){
    if(qEnvironmentVariable("CLS_ASR")=="cpu")return std::nullopt;
    const auto program=QCoreApplication::applicationDirPath()+"/EchoSpeech.exe";
    if(!QFileInfo(program).isFile())return std::nullopt;
    QTemporaryDir tmp;if(!tmp.isValid())return std::nullopt;
    const auto requestFile=tmp.filePath("speech.json");auto request=workerRequest(p,model);request["fresh"]=fresh;
    saveAtomic(requestFile,QJsonDocument(request).toJson(QJsonDocument::Compact));
    QProcess process;process.setProgram(program);process.setArguments({"--pcm",requestFile});
    process.setProcessChannelMode(QProcess::SeparateChannels);process.start();
    if(!process.waitForStarted(4000))return std::nullopt;
    QElapsedTimer timer;timer.start();QByteArray pending,errors;std::optional<Speech> result;
    auto collect=[&]{
        pending+=process.readAllStandardOutput();errors+=process.readAllStandardError();
        if(pending.size()>32*1024*1024||errors.size()>4*1024*1024)throw Error("Vulkan worker response exceeds bounds.");
        for(int at;(at=pending.indexOf('\n'))>=0;){
            auto line=pending.left(at);pending.remove(0,at+1);auto doc=QJsonDocument::fromJson(line);
            if(!doc.isObject())throw Error("Invalid Vulkan worker response.");
            auto item=doc.object();if(item["result"].isObject())result=parseWorkerResult(item["result"].toObject(),p.duration());
            else if(item["progress"].isDouble())job.report(item["label"].toString("Vulkan transcription"),item["progress"].toInt());
        }
    };
    try{
        while(process.state()!=QProcess::NotRunning){job.check();process.waitForFinished(75);collect();if(timer.elapsed()>1800000)throw Error("Vulkan worker timed out.");}
        collect();job.check();
    }catch(const Cancelled &){process.kill();process.waitForFinished(3000);throw;}
    catch(const Error &){process.kill();process.waitForFinished(3000);return std::nullopt;}
    if(process.exitStatus()!=QProcess::NormalExit||process.exitCode()!=0||!result)return std::nullopt;
    int origin=p.clip.automatic?result->start:p.clip.start,stop=qMin(p.duration(),origin+p.clip.length);
    for(const auto &row:result->rows)if(row.begin<origin||row.end>stop)return std::nullopt;
    return result;
}
#endif
bool needsTurboCoverage(const Track &audio,int start,int stop,int evidenceMs){
    if(!audio||audio->levels.isEmpty()||start<0||stop>audio->ms||stop<=start)return false;
    int length=stop-start;if(length<2500||evidenceMs>=length*0.50)return false;
    int samples=0,active=0;for(int ms=start;ms<stop;ms+=100){++samples;if(audio->at(ms).energy>.16f)++active;}
    return samples>0&&active>=samples*.65;
}
Lines dropCompressedEchoes(const Lines &rows){
    Lines kept;
    for(int i=0;i<rows.size();){
        int skip=0;
        // Whisper occasionally repeats its last phrase in a few hundred ms.
        // Never deduplicate real repetitions at normal singing/speaking pace.
        for(int n=qMin(4,qMin(i,int(rows.size())-i));n>=1&&!skip;--n){
            if(kept.size()<n)continue;const int old=int(kept.size())-n;
            const int duration=rows[i+n-1].end-rows[i].begin;
            const int original=kept.last().end-kept[old].begin;
            const int gap=rows[i].begin-kept.last().end;
            if(gap<0||gap>250||duration>500||duration*3>original)continue;
            bool equal=true,review=true;double confidence=0;int words=0;
            for(int j=0;j<n;++j){const auto &a=kept[old+j];const auto &b=rows[i+j];
                equal&=a.text.simplified().compare(b.text.simplified(),Qt::CaseInsensitive)==0;
                review&=b.review&&!b.locked&&b.source=="whisper";
                for(const auto &w:b.words){confidence+=w.probability;++words;}
            }
            if(equal&&review&&words>=3&&confidence/words<.76)skip=n;
        }
        if(skip){i+=skip;continue;}kept.append(rows[i++]);
    }
    return kept;
}
Speech recognize(const Project &p,const Job &job,bool fresh){
    if(!p.audio)throw Error("Select a track.");
    static std::once_flag once;
    std::call_once(once,[]{whisper_log_set([](ggml_log_level,const char*,void*){},nullptr);});
    job.report("Verifying the Whisper model",2);
    QElapsedTimer timer;timer.start();
    auto file=modelPath(p.language);QString hash;
    try{hash=validateModel(file,job);}catch(const Error&){
        if(file==primaryModel())throw;
        file=primaryModel();hash=validateModel(file,job);
    }
    auto lang=p.language.toUtf8();
    if(lang.isEmpty())lang="auto";
    if(lang!="auto"&&whisper_lang_id(lang.constData())<0)throw Error("Choose a supported language.");
    QString englishFile;
    if(lang=="auto"&&hash==base){
        auto candidate=modelPath("en");
        if(candidate!=file){
            try{
                if(validateModel(candidate,job)==english)englishFile=candidate;
            }catch(const Error &){note("english model unavailable, using multilingual");}
        }
    }
    auto key=QString("%1|%2|%3|%4|%5|1.8.2-islands-095-word-anchors-r1").arg(p.hash,hash+(englishFile.isEmpty()?QString():english),p.language)
          .arg(p.clip.automatic?-1:p.clip.start).arg(p.clip.length);
    auto cache=cacheDir()+"/"+QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(),QCryptographicHash::Sha256).toHex())+".json";
    QFile saved(cache);
    if(!fresh&&saved.open(QIODevice::ReadOnly)&&saved.size()<16*1024*1024){
        auto obj=QJsonDocument::fromJson(saved.readAll()).object();
        try{
            auto rows=deserializeLines(obj["lines"].toArray(),p.duration());
            int offset=obj["offset"].toInt();
            if(!rows.isEmpty()&&offset>=0&&offset<p.duration())
                return {rows,obj["language"].toString(),offset,true};
        }catch(const Error&){}
    }
    saved.close();
#if defined(Q_OS_WIN) && !defined(CLS_ASR_VULKAN_WORKER)
    job.report("Checking Vulkan support",3);
    try{if(auto result=tryVulkanWorker(p,file,job,fresh)){note("Local transcription completed in Vulkan worker");return *result;}}
    catch(const Error &){note("Vulkan worker unavailable, using CPU");}
#endif
    auto map=voiceMap(p,job,file);
    const int scanStart=p.clip.automatic?0:p.clip.start;
    const int scanStop=p.clip.automatic?p.duration():p.clip.end();
    const auto evidence=map.spans;int evidenceMs=0;
    for(const auto &span:evidence)evidenceMs+=qMax(0,qMin(scanStop,span.last)-qMax(scanStart,span.first));
    // Silero is a speech gate, not a singing detector. On a continuous mix with
    // sparse detections, let Turbo examine the waveform instead of discarding it.
    const bool wide=hash==turbo&&map.available&&needsTurboCoverage(p.audio,scanStart,scanStop,evidenceMs);
    if(map.available&&map.spans.isEmpty()&&!wide)return {};
    int voice=map.available&&!map.spans.isEmpty()?map.spans.constFirst().first:p.clip.start;
    int origin=p.clip.automatic?(wide?scanStart:qMax(0,voice-500)):p.clip.start;
    int stop=wide&&p.clip.automatic?scanStop:qMin(p.duration(),origin+p.clip.length);
    if(!map.available||wide)map.spans={{origin,stop,true}};
    // A whole-track dense mix is a poor candidate for a 27-second
    // decoding window. Independent <= 16 s windows limit timestamp drift
    // and late-segment compression without skipping sparse vocal evidence.
    auto runs=splitLong(p,map.spans,origin,stop,wide?16000:27200);
    if(runs.isEmpty())return {};
    auto cp=whisper_context_default_params();cp.use_gpu=false;
#ifdef CLS_ASR_VULKAN_WORKER
    if(!ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_GPU)&&!ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_IGPU))throw Error("No suitable Vulkan device.");
    cp.use_gpu=true;job.report("Loading Whisper · Vulkan",29);
#else
    job.report("Loading Whisper on the CPU",29);
#endif
    using Context=std::unique_ptr<whisper_context,decltype(&whisper_free)>;
    auto loadModel=[&](const QString &path){
        QFile f(path);if(!f.open(QIODevice::ReadOnly))throw Error("Cannot open the Whisper model.");
        auto src=loader(f);
        Context ctx(whisper_init_with_params(&src,cp),whisper_free);
        if(!ctx)throw Error("Whisper failed to load. Check the model or use SRT.");
        return ctx;
    };
    Context ctx=loadModel(file);
    if(lang=="auto"&&whisper_is_multilingual(ctx.get())){
        // Do not guess the language from the instrumental introduction or
        // a single syllable. Sample up to twelve seconds of likely vocals.
        QVector<float> probe;
        for(const auto &span:runs){
            const int left=12000-int(probe.size()/16);
            if(left<=0)break;
            probe+=samples(p.audio,span.first,qMin(left,span.last-span.first));
        }
        if(probe.size()<16000)probe.resize(16000);
        focusVoice(probe);
        job.check();
        if(whisper_pcm_to_mel(ctx.get(),probe.constData(),int(probe.size()),threads())==0){
            QVector<float> prob(whisper_lang_max_id()+1);
            int id=whisper_lang_auto_detect(ctx.get(),0,threads(),prob.data());
            job.check();
            if(id>=0&&prob[id]>=.50f){
                lang=whisper_lang_str(id);
                if(lang=="en"&&!englishFile.isEmpty()){
                    ctx.reset();ctx=loadModel(englishFile);
                }
            }
        }
    }
    whisper_full_params params=whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH);
    params.beam_search.beam_size=3;params.language=lang.constData();params.n_threads=threads();
    params.print_special=params.print_progress=params.print_realtime=params.print_timestamps=false;
    params.translate=false;params.token_timestamps=true;params.split_on_word=true;params.max_len=0;
    params.no_context=true;params.suppress_nst=true;params.temperature_inc=0;params.greedy.best_of=1;
    params.abort_callback=[](void *data){return static_cast<std::atomic_bool*>(data)->load();};
    params.abort_callback_user_data=job.flag.get();
    struct Progress {const Job *job;int base,span;};
    Progress prog{&job,30,64};
    params.progress_callback=[](whisper_context*,whisper_state*,int n,void *user){
        auto &p=*static_cast<Progress*>(user);
        if(p.job->progress&&!p.job->flag->load())p.job->progress("Transcribing words · Whisper",p.base+n*p.span/100);
    };
    params.progress_callback_user_data=&prog;
    Speech result;int targetStop=stop;
    auto decodeWindow=[&](Passage span,int floor,bool leading){
        int begin=qMax(origin,span.first-230),end=qMin(targetStop,span.last+260);
        auto signal=samples(p.audio,begin,end-begin);
        focusVoice(signal);
        if(signal.size()<16000)signal.resize(16000);
        if(qEnvironmentVariableIsSet("CLS_TRACE"))
            qInfo("ASR %d-%d audio %d-%d model=%s",span.first,span.last,begin,end,whisper_is_multilingual(ctx.get())?"multilingual":"small.en");
        params.audio_ctx=qBound(530,(end-begin+4800)/20,1500);
        if(whisper_full(ctx.get(),params,signal.constData(),signal.size())!=0){
            job.check();throw Error("Whisper could not transcribe the audio. Choose another clip or import lyrics.");
        }
        job.check();
        auto batch=segments(ctx.get(),begin,qMin(span.last,targetStop),wide?-1:span.first);
        if(!batch.rows.isEmpty()&&result.language.isEmpty()){
            int id=whisper_full_lang_id(ctx.get());if(id>=0)result.language=QString::fromLatin1(whisper_lang_str(id));
            if(lang=="auto"&&!result.language.isEmpty()){lang=result.language.toUtf8();params.language=lang.constData();}
        }
        Lines accepted;
        for(auto line:batch.rows){
            if(line.end<=floor||line.begin>=span.last||line.end>targetStop)continue;
            // Keep individual anchors when trimming a padded decode window.
            // Re-estimating the entire line here used to reintroduce drift.
            if(line.begin<floor){
                QVector<Word> words;QStringList text;
                for(auto w:line.words){
                    if(w.end<=floor)continue;
                    w.begin=qMax(floor,w.begin);
                    if(w.end-w.begin<35)continue;
                    words.append(w);text<<w.text;
                }
                if(words.isEmpty())continue;
                line.words=words;line.text=text.join(" ");line.begin=words.first().begin;line.end=words.last().end;
                line.review=true;
            }
            const int support=vocalSupport(map,line.begin,line.end);
            const auto verdict=speechTimingEvidence(p.audio,line,support,wide,leading&&accepted.isEmpty());
            if(verdict==TimingEvidence::Reject)continue;
            if(verdict==TimingEvidence::Retry){batch.retry=true;line.review=true;}
            if(span.uncertain&&support<(line.end-line.begin)/4){
                // An uncertain decode region does not make all accurately
                // timed lyrics uncertain. Flag only the rows lacking support.
                double confidence=0;for(auto &w:line.words)confidence+=w.probability;
                line.review|=confidence/line.words.size()<.75;
            }
            accepted.append(line);
        }
        batch.rows=std::move(accepted);return batch;
    };
    for(int i=0;i<runs.size();++i){
        auto span=runs[i];span.last=qMin(span.last,targetStop);
        if(span.first>=span.last)break;
        prog.base=30+int(64LL*i/runs.size());prog.span=qMax(1,int(64/runs.size()));
        job.report("Transcribing words · Whisper",prog.base);
        // Allow a brief look behind an isolated VAD attack; the true
        // consonant can start before Silero passes its threshold. At a
        // contiguous window cut, don't emit the overlapping pre-roll twice.
        int floor=span.first;
        if(!wide&&(i==0||runs[i-1].last+260<span.first))floor=qMax(origin,span.first-160);
        if(!result.rows.isEmpty())floor=qMax(floor,result.rows.last().end);
        auto batch=decodeWindow(span,floor,result.rows.isEmpty());
        if(batch.retry&&span.last-span.first>8500){
            // Re-decode suspicious timestamps in independent shorter
            // windows. Never shift every word through a long instrumental
            // gap to manufacture an apparent timing match.
            Lines better;
            auto sub=splitLong(p,{span},span.first,span.last,8200);
            for(int k=0;k<sub.size();++k){
                int lo=k==0?floor:sub[k].first;
                if(!better.isEmpty())lo=qMax(lo,better.last().end);
                auto local=decodeWindow(sub[k],lo,result.rows.isEmpty()&&better.isEmpty());
                better+=local.rows;
            }
            if(!better.isEmpty())batch.rows=std::move(better);
            else for(auto &line:batch.rows)line.review=true;
        }
        for(const auto &line:batch.rows){
            if(wide&&p.clip.automatic&&result.rows.isEmpty()){
                voice=line.begin;origin=qMax(0,voice-500);
                targetStop=qMin(p.duration(),origin+p.clip.length);
            }
            if(line.end<=targetStop)result.rows.append(line);
        }
    }
    ctx.reset();
    job.report("Checking word timing",96);
    result.rows=dropCompressedEchoes(result.rows);
    if(result.rows.isEmpty())return {};
    validate(result.rows,p.duration());
    result.start=origin;
    note(QString("asr elapsedMs=%1 rows=%2 onset=%3").arg(timer.elapsed()).arg(result.rows.size()).arg(voice));
    QJsonObject obj{{"offset",result.start},{"language",result.language},{"lines",serializeLines(result.rows)}};
    try{saveAtomic(cache,QJsonDocument(obj).toJson(QJsonDocument::Compact));}catch(const Error&){note("cache write skipped");}
    return result;
}
}
