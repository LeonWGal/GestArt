#include "archives.h"
#include <QCache>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QScopeGuard>
#include <QLibrary>
#include <QCoreApplication>
#include <QMutex>
#include <memory>

namespace Archives {
namespace {
// libarchive's public reader API. No writer or filesystem extraction operations.
struct Archive;
struct Entry;
struct Api {
    QLibrary lib;
    Archive* (*create)() = nullptr;
    int (*zip)(Archive*) = nullptr;
    int (*rar)(Archive*) = nullptr;
    int (*rar5)(Archive*) = nullptr;
    using Read = qintptr (*)(Archive*,void*,const void**);
    using Seek = qint64 (*)(Archive*,void*,qint64,int);
    using Skip = qint64 (*)(Archive*,void*,qint64);
    using Hook = int (*)(Archive*,void*);
    int (*setSeek)(Archive*,Seek) = nullptr;
    int (*open)(Archive*,void*,Hook,Read,Skip,Hook) = nullptr;
    int (*next)(Archive*,Entry**) = nullptr;
    const wchar_t* (*name)(Entry*) = nullptr;
    qint64 (*size)(Entry*) = nullptr;
    int (*encrypted)(Entry*) = nullptr;
    int (*type)(Entry*) = nullptr;
    qintptr (*data)(Archive*,void*,size_t) = nullptr;
    int (*release)(Archive*) = nullptr;
    bool ready = false;
    Api() {
#ifdef Q_OS_WIN
        lib.setFileName(QCoreApplication::applicationDirPath()+"/archive.dll");
        if (!lib.load()) lib.setFileName(qEnvironmentVariable("SystemRoot")+"/System32/archiveint.dll");
#else
        lib.setFileName("archive");
#endif
        if (!lib.load()) return;
#define BIND(field, symbol) field = reinterpret_cast<decltype(field)>(lib.resolve("archive_" #symbol)); if (!field) return
        BIND(create,read_new);
        BIND(zip,read_support_format_zip_seekable);
        BIND(rar,read_support_format_rar);
        BIND(rar5,read_support_format_rar5);
        BIND(setSeek,read_set_seek_callback);
        BIND(open,read_open2);
        BIND(next,read_next_header);
        BIND(name,entry_pathname_w);
        BIND(size,entry_size);
        BIND(encrypted,entry_is_encrypted);
        BIND(type,entry_filetype);
        BIND(data,read_data);
        BIND(release,read_free);
#undef BIND
        ready = true;
    }
};
const Api& api() { static const Api instance; return instance; }
constexpr qint64 maxBytes = 128 * 1024 * 1024;
constexpr int maxEntries = 250000;

class Reader {
    const Api& a = api();
    Archive* handle = nullptr;
    Entry* entry = nullptr;
    QFile source;
    QByteArray block{65536,Qt::Uninitialized};
    qint64 position = 0;
    static qintptr readBlock(Archive*,void* client,const void** data) {
        auto& self=*static_cast<Reader*>(client);
        *data=self.block.data();
        return self.source.read(self.block.data(),self.block.size());
    }
    static qint64 seek(Archive*,void* client,qint64 offset,int origin) {
        auto& file=static_cast<Reader*>(client)->source;
        const auto size=file.size();
        const qint64 base=origin==SEEK_SET ? 0 : origin==SEEK_CUR ? file.pos() : size;
        if (offset < -base || offset > size-base || !file.seek(base+offset)) return -1;
        return file.pos();
    }
    static qint64 skip(Archive* a,void* client,qint64 length) {
        return seek(a,client,length,SEEK_CUR)<0 ? 0 : length;
    }
public:
    int index = -1;
    explicit Reader(const QString& file) : source(file) {
        if (!a.ready || !resume() || !(handle=a.create())) return;
        if (file.endsWith(".zip",Qt::CaseInsensitive)) a.zip(handle);
        else { a.rar(handle); a.rar5(handle); }
        if (a.setSeek(handle,seek)!=0 || a.open(handle,this,nullptr,readBlock,skip,nullptr)!=0) {
            a.release(handle);
            handle = nullptr;
        }
    }
    // Retain libarchive's position and buffers without locking the user's file.
    void suspend() {
        position=source.pos();
        source.close();
    }
    bool resume() {
        return source.open(QIODevice::ReadOnly | QIODevice::Unbuffered) && source.seek(position);
    }
    Reader(const Reader&) = delete;
    ~Reader() { if (handle) a.release(handle); }
    int advance() {
        if (!handle || ++index>=maxEntries) return -1;
        return a.next(handle,&entry);
    }
    qint64 size() const { return a.size(entry); }
    QString name() const {
        if (!entry || a.type(entry)!=0100000 || a.encrypted(entry) || size()<=0 || size()>maxBytes) return {};
        auto path=QString::fromWCharArray(a.name(entry)).replace('\\','/');
        if (path.size()>4096 || path.startsWith('/') || path.contains(':') || path.contains('\n')
            || path.contains('\r') || path.split('/').contains("..")) return {};
        return path;
    }
    QByteArray bytes() {
        QByteArray result(size(),Qt::Uninitialized);
        for (qsizetype offset=0;offset<result.size();) {
            const auto count=a.data(handle,result.data()+offset,size_t(result.size()-offset));
            if (count<=0) return {};
            offset+=count;
        }
        char extra;
        return a.data(handle,&extra,1)==0 ? result : QByteArray{};
    }
};
}

bool isContainer(const QString& path) {
    return path.endsWith(".zip",Qt::CaseInsensitive) || path.endsWith(".rar",Qt::CaseInsensitive);
}
QString container(const QString& path) {
    if (!isMember(path)) return path;
    return QString::fromUtf8(QByteArray::fromBase64(path.section('/',0,0).mid(8).toLatin1(),QByteArray::Base64UrlEncoding));
}

bool scan(const QString& file,const std::atomic_bool& cancelled,const Visitor& visit) {
    Reader reader(file);
    const auto prefix="archive:"+QString::fromLatin1(file.toUtf8().toBase64(QByteArray::Base64UrlEncoding))+"/";
    while (!cancelled.load()) {
        const int status=reader.advance();
        if (status==1) return true; // ARCHIVE_EOF
        if (status!=0 && status!=-20) return false;
        const QString name=reader.name();
        if (!name.isEmpty()) visit(prefix+QString::number(reader.index)+"/"+name,name,reader.size());
    }
    return true;
}

QByteArray read(const QString& member) {
    const QString file=container(member);
    bool ok=false;
    const int index=member.section('/',1,1).toInt(&ok);
    if (!ok || index<0 || index>=maxEntries || !isContainer(file) || !QDir::isAbsolutePath(file)) return {};
    const QFileInfo info(file);
    if (!info.isFile() || info.isSymLink()) return {};
    const QString stamp=file+'\n'+QString::number(info.size())+':'+QString::number(info.lastModified().toMSecsSinceEpoch());
    const QString key=stamp+'\n'+member;
    // Share the last few compressed images between metadata and decode workers.
    // The cursor only advances for sequential reads; backwards seeks reopen it.
    if (!api().ready) return {};
    static QMutex mutex;
    static QCache<QString,QByteArray> cache(48*1024*1024);
    static QString current;
    static std::unique_ptr<Reader> cursor;
    QMutexLocker lock(&mutex);
    if (auto* hit=cache.object(key)) return *hit;
    if (!cursor || current!=stamp || cursor->index>=index) {
        cursor=std::make_unique<Reader>(file);
        current=stamp;
    }
    else if (!cursor->resume()) { cursor.reset(); return {}; }
    const auto releaseFile=qScopeGuard([]{ if (cursor) cursor->suspend(); });
    while (cursor->index<index) {
        const int status=cursor->advance();
        if (status!=0 && status!=-20) { cursor.reset(); return {}; }
    }
    if (cursor->name()!=member.section('/',2)) return {};
    auto bytes=cursor->bytes();
    if (!bytes.isEmpty()) cache.insert(key,new QByteArray(bytes),bytes.size());
    return bytes;
}
}
