#include "core/Update.h"
#include "contrib/minizip/unzip.h"
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QRegularExpression>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QEventLoop>
#include <QTimer>
#include <QElapsedTimer>
#include <QCryptographicHash>
#include <QStringDecoder>
#include <limits>
#include <memory>
namespace cls {
QString safeUpdateEntry(const QString &name,const QString &version){
    const QString prefix="Echo Labs Studio "+version+"/";
    static const QRegularExpression ver(R"(\A\d{1,6}\.\d{1,6}\.\d{1,6}\z)");
    if(!ver.match(version).hasMatch()||!name.startsWith(prefix)||name.size()>512||name.contains('\\'))throw Error("Unsafe update archive path.");
    auto relative=name.mid(prefix.size());if(relative.isEmpty())return {};
    if(relative.endsWith('/'))relative.chop(1);
    if(relative.isEmpty())throw Error("Unsafe update archive path.");
    static const QRegularExpression reserved(R"(\A(con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\.|\z))",QRegularExpression::CaseInsensitiveOption);
    for(const auto &part:relative.split('/')){
        if(part.isEmpty()||part=="."||part==".."||part.endsWith('.')||part.endsWith(' ')||part.size()>255||reserved.match(part).hasMatch())throw Error("Unsafe update archive path.");
        for(auto c:part)if(c.unicode()<32||QStringLiteral("<>:\"|?*").contains(c))throw Error("Unsafe update archive path.");
    }
    return relative;
}
static zlib_filefunc64_def qtZip(){
    zlib_filefunc64_def f{};
    f.zopen64_file=[](voidpf,const void *path,int mode)->voidpf{
        if((mode&ZLIB_FILEFUNC_MODE_READWRITEFILTER)!=ZLIB_FILEFUNC_MODE_READ)return nullptr;
        auto file=new QFile(*static_cast<const QString*>(path));if(!file->open(QIODevice::ReadOnly)){delete file;return nullptr;}return file;};
    f.zread_file=[](voidpf,voidpf stream,void *buf,uLong size)->uLong{return uLong(qMax(qint64(0),static_cast<QFile*>(stream)->read(static_cast<char*>(buf),size)));};
    f.zwrite_file=[](voidpf,voidpf,const void*,uLong)->uLong{return 0;};
    f.ztell64_file=[](voidpf,voidpf stream)->ZPOS64_T{return ZPOS64_T(static_cast<QFile*>(stream)->pos());};
    f.zseek64_file=[](voidpf,voidpf stream,ZPOS64_T offset,int whence)->long{
        auto file=static_cast<QFile*>(stream);qint64 base=whence==ZLIB_FILEFUNC_SEEK_END?file->size():whence==ZLIB_FILEFUNC_SEEK_CUR?file->pos():0;
        if(whence!=ZLIB_FILEFUNC_SEEK_SET&&whence!=ZLIB_FILEFUNC_SEEK_CUR&&whence!=ZLIB_FILEFUNC_SEEK_END)return -1;
        if(offset>ZPOS64_T(std::numeric_limits<qint64>::max()-base))return -1;return file->seek(base+qint64(offset))?0:-1;};
    f.zclose_file=[](voidpf,voidpf stream)->int{delete static_cast<QFile*>(stream);return 0;};
    f.zerror_file=[](voidpf,voidpf stream)->int{return static_cast<QFile*>(stream)->error()!=QFile::NoError;};
    return f;
}
QString extractUpdate(const QString &archive,const QString &target,const QString &version,const Job &job){
    // target must be an empty, fresh directory owned by the updater.
    QDir root(target);if(!root.exists()||QFileInfo(target).isSymLink()||!root.entryList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden|QDir::System).isEmpty())throw Error("Update staging directory is not empty.");
    auto io=qtZip();auto zip=unzOpen2_64(&archive,&io);if(!zip)throw Error("The update is damaged or incomplete.");
    auto close=[](void *z){unzClose(z);};std::unique_ptr<void,decltype(close)> guard(zip,close);
    unz_global_info64 global{};if(unzGetGlobalInfo64(zip,&global)!=UNZ_OK||global.number_entry<1||global.number_entry>10000||unzGoToFirstFile(zip)!=UNZ_OK)throw Error("Invalid update ZIP.");
    QSet<QString> seen;quint64 total=0;
    for(quint64 i=0;i<global.number_entry;++i){
        job.report("Extracting the verified update",80+int(15*i/global.number_entry));
        unz_file_info64 info{};if(unzGetCurrentFileInfo64(zip,&info,nullptr,0,nullptr,0,nullptr,0)!=UNZ_OK||info.size_filename<1||info.size_filename>2048||(info.flag&1))throw Error("Invalid update entry.");
        QByteArray bytes(int(info.size_filename)+1,0);if(unzGetCurrentFileInfo64(zip,&info,bytes.data(),bytes.size(),nullptr,0,nullptr,0)!=UNZ_OK)throw Error("Invalid update filename.");
        bytes.chop(1);QStringDecoder utf8(QStringDecoder::Utf8);QString name=utf8.decode(bytes);if(utf8.hasError()||name.contains(QChar(0)))throw Error("Invalid update filename.");
        const bool folder=name.endsWith('/');const auto relative=safeUpdateEntry(name,version);const auto key=relative.toCaseFolded();
        if(seen.contains(key)||(!folder&&relative.isEmpty()))throw Error("Duplicate update entry.");seen.insert(key);
        const auto mode=(info.external_fa>>16)&0170000;if(mode&&mode!=0100000&&mode!=0040000)throw Error("Unsupported update entry type.");
        if(info.uncompressed_size>4ULL*1024*1024*1024||total+info.uncompressed_size>8ULL*1024*1024*1024)throw Error("Update archive exceeds size limits.");total+=info.uncompressed_size;
        if(!relative.isEmpty()){
            auto dest=root.filePath(relative);
            if(folder){if(!QDir().mkpath(dest))throw Error("Cannot create update folder.");}
            else{
                if(QFileInfo::exists(dest)||!QDir().mkpath(QFileInfo(dest).absolutePath()))throw Error("Cannot create update file.");
                checkSpace(target,qint64(info.uncompressed_size));QSaveFile out(dest);out.setDirectWriteFallback(false);if(!out.open(QIODevice::WriteOnly)||unzOpenCurrentFile(zip)!=UNZ_OK)throw Error("Cannot extract update file.");
                quint64 written=0;QByteArray chunk(128*1024,0);
                try{for(;;){job.check();int n=unzReadCurrentFile(zip,chunk.data(),chunk.size());if(n<0)throw Error("Invalid compressed update data.");if(n==0)break;written+=n;if(written>info.uncompressed_size||out.write(chunk.constData(),n)!=n)throw Error("Cannot write update file.");}}catch(...){unzCloseCurrentFile(zip);throw;}
                if(unzCloseCurrentFile(zip)!=UNZ_OK||written!=info.uncompressed_size||!out.commit())throw Error("Update file checksum or write failed.");
            }
        }
        if(i+1<global.number_entry&&unzGoToNextFile(zip)!=UNZ_OK)throw Error("Incomplete update archive.");
    }
    QFile versionFile(root.filePath("build-version.txt"));if(!versionFile.open(QIODevice::ReadOnly)||QString::fromUtf8(versionFile.readAll()).trimmed()!=version)throw Error("The update contains a different version.");
    for(const auto *path:{"Echo Labs Studio.exe","EchoSpeech.exe","Qt6Core.dll","models/ggml-large-v3-turbo-q5_0.bin","models/ggml-silero-v5.1.2.bin","tools/ffmpeg.exe","tools/ffprobe.exe"})if(!QFileInfo(root.filePath(path)).isFile()||QFileInfo(root.filePath(path)).size()==0)throw Error("The update is incomplete.");
    return root.filePath("Echo Labs Studio.exe");
}
static bool downloadHost(const QUrl &u){const auto host=u.host().toLower();return u.isValid()&&u.scheme()=="https"&&u.userInfo().isEmpty()&&u.port(-1)==-1&&!u.hasFragment()&&(host=="github.com"||host=="release-assets.githubusercontent.com"||host=="objects.githubusercontent.com");}
QString downloadUpdate(const ReleaseInfo &release,const QString &directory,const Job &job){
    static const QRegularExpression sha("^[a-f0-9]{64}$");
    if(release.status!=ReleaseInfo::Available||release.archive.host()!="github.com"||!downloadHost(release.archive)||release.size<1||release.size>4LL*1024*1024*1024||!sha.match(release.sha256).hasMatch())throw Error("Invalid update metadata. Check for updates again.");
    checkSpace(directory,release.size*2);const auto path=QDir(directory).filePath("studio.zip");if(QFileInfo::exists(path))throw Error("Update staging file already exists.");
    QUrl url=release.archive;QElapsedTimer total;total.start();
    for(int redirects=0;redirects<6;++redirects){
        job.check();if(!downloadHost(url))throw Error("The update could not be downloaded securely.");
        QSaveFile file(path);file.setDirectWriteFallback(false);if(!file.open(QIODevice::WriteOnly))throw Error("Cannot save update archive.");
        QNetworkAccessManager manager;QNetworkRequest req(url);req.setTransferTimeout(30000);req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setRawHeader("User-Agent","EchoLabsStudio");
        auto reply=manager.get(req);QEventLoop loop;QTimer poll;bool bad=false,canceled=false;qint64 count=0;QCryptographicHash hash(QCryptographicHash::Sha256);
        auto drain=[&]{int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto b=reply->readAll();if(status!=200)return;count+=b.size();if(count>release.size||file.write(b)!=b.size()){bad=true;reply->abort();return;}hash.addData(b);};
        QObject::connect(reply,&QNetworkReply::readyRead,&loop,drain);QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
        QObject::connect(&poll,&QTimer::timeout,&loop,[&]{if(job.flag->load()||total.elapsed()>1800000){canceled=job.flag->load();bad=true;reply->abort();}else if(job.progress)job.progress("Downloading the update",int(70*double(count)/release.size));});poll.start(100);if(!reply->isFinished())loop.exec();poll.stop();drain();
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto redirect=reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();auto error=reply->error();reply->deleteLater();
        if(canceled)job.check();if(bad)throw Error("The update could not be downloaded securely.");
        if(status>=300&&status<400&&!redirect.isEmpty()){file.cancelWriting();url=url.resolved(redirect);continue;}
        if(error!=QNetworkReply::NoError||status!=200||count!=release.size)throw Error("The update is damaged or incomplete.");job.report("Verifying GitHub SHA-256",75);
        if(QString::fromLatin1(hash.result().toHex())!=release.sha256||!file.commit())throw Error("The update does not match the official release checksum. Nothing was installed.");return path;
    }
    throw Error("Too many update redirects.");
}
}
