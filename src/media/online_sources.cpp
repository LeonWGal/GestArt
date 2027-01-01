#include "online_sources.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QRandomGenerator>
#include <QDesktopServices>
#include <QCryptographicHash>
#include <QImageReader>
#include <QBuffer>
#include <QSaveFile>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <QUrlQuery>
#include <QNetworkCookieJar>
#include <QNetworkCookie>
#include <algorithm>
#include <QSet>
#include <memory>

namespace {
constexpr qint64 MetadataLimit=8*1024*1024,ImageLimit=24*1024*1024,JobLimit=256*1024*1024;
QJsonObject object(const QByteArray& data){return QJsonDocument::fromJson(data).object();}
QString nameFor(const QString& id){return id=="quickposes"?"Quickposes":id=="proko"?"Proko":id=="poselibrary"?"Pose Library":"SketchDaily";}
QString referenceHash(const QString& provider,const QString& id){
    return QString::fromLatin1(QCryptographicHash::hash((provider+":"+id).toUtf8(),QCryptographicHash::Sha256).toHex());
}
QString identifier(const QJsonValue& v){return v.isString()?v.toString():v.isDouble()?QString::number(v.toInteger()):QString();}
}
OnlineSources::OnlineSources(QString directory,QObject* parent,QNetworkAccessManager* network):QObject(parent),directory_(std::move(directory)),network_(network?network:new QNetworkAccessManager(this)){
    resumeTimer_.setSingleShot(true);
    resumeTimer_.setTimerType(Qt::PreciseTimer);
    connect(&resumeTimer_,&QTimer::timeout,this,[this]{
        resumeTime_.clear();
        if(importing_)emit changed();
    });
    rangeTimer_.setSingleShot(true);
    rangeTimer_.setTimerType(Qt::PreciseTimer);
    connect(&rangeTimer_,&QTimer::timeout,this,&OnlineSources::dispatchRange);
    catalogDeadline_.setSingleShot(true);catalogDeadline_.setInterval(45000);
    connect(&catalogDeadline_,&QTimer::timeout,this,[this]{fail("The source took too long to respond. Retry or open its website.");});
}
OnlineSources::~OnlineSources(){abortRequests();}
// Cache only contiguous bytes. A new signed URL must independently confirm
// the strong entity tag, size and first chunk before any saved bytes are used.
void OnlineSources::Parts::restore(const QString& path,const QByteArray& first){
    if(!validator.startsWith('"')||!validator.endsWith('"')||validator.size()<3)return;
    checkpoint=path;
    identity=QCryptographicHash::hash(validator+":"+QByteArray::number(total)+":"+first,QCryptographicHash::Sha256);
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)||file.size()>=total+64||file.size()<=64+first.size())return;
    const auto header=file.read(64);
    const auto payload=file.read(total);
    if(header.left(32)!=identity||header.mid(32)!=QCryptographicHash::hash(payload,QCryptographicHash::Sha256)||
       payload.size()>=total||payload.size()%first.size()!=0||!payload.startsWith(first))return;
    std::copy(payload.begin(),payload.end(),bytes.begin());
    prefix=saved=next=payload.size();
    received=prefix-first.size();
    qInfo()<<"Proko resumed bytes"<<prefix<<"of"<<total;
}
void OnlineSources::Parts::save() const{
    if(checkpoint.isEmpty()||finished||prefix<=saved||prefix>=total)return;
    const QByteArrayView data(bytes.constData(),prefix);
    const auto header=identity+QCryptographicHash::hash(data,QCryptographicHash::Sha256);
    QSaveFile out(checkpoint);
    if(out.open(QIODevice::WriteOnly)&&out.write(header)==header.size()&&out.write(data.data(),prefix)==prefix&&out.commit())
        qInfo()<<"Proko checkpoint bytes"<<prefix;
}
void OnlineSources::abortRequests(){
    for(const auto& item:activeParts_)if(auto part=item.lock())part->save();
    resumeTimer_.stop();resumeTime_.clear();
    activeParts_.clear();rangeTimer_.stop();rangeRequests_.clear();
    ++generation_;catalogDeadline_.stop();
    const auto pending=replies_;replies_.clear();
    for(auto* reply:pending){reply->disconnect(this);reply->abort();reply->deleteLater();}
    activeImages_=0;sketchPending_=false;prokoPaging_=false;
}
void OnlineSources::copyCatalogFrom(const OnlineSources& source){
    if(source.busy_||source.sets_.isEmpty())return;
    const auto cached=source.setCache_.value(source.provider_);
    if(cached.second.isEmpty())return;
    setCache_[source.provider_]=cached;
    if(source.provider_=="poselibrary"){poseBase_=source.poseBase_;poseKey_=source.poseKey_;}
    if(source.provider_=="proko"){
        prokoVersion_=source.prokoVersion_;
        for(const auto& url:QList<QUrl>{website("proko"),QUrl("https://www.proko.com/api/")})
            network_->cookieJar()->setCookiesFromUrl(source.network_->cookieJar()->cookiesForUrl(url),url);
    }
}
void OnlineSources::cacheSets(){
    catalogDeadline_.stop();
    if(!sets_.isEmpty())setCache_[provider_]={QDateTime::currentMSecsSinceEpoch(),sets_};
}
QUrl OnlineSources::website(const QString& id){
    if(id=="quickposes")return QUrl("https://quickposes.com/en/gestures/timed");
    if(id=="proko")return QUrl("https://www.proko.com/timer");
    if(id=="poselibrary")return QUrl("https://poselibrary.com/");
    if(id=="sketchdaily")return QUrl("https://www.sketchdaily.net/en");
    if(id=="youtube")return QUrl("https://www.youtube.com/");
    if(id=="youtube-gesdrawparty")return QUrl("https://www.youtube.com/@GESDRAWPARTY");
    if(id=="youtube-playlist-1")return QUrl("https://www.youtube.com/playlist?list=PL7EWYwaF6E-FZ8JiBlz2tF1DQUCw-GCmn");
    if(id=="youtube-playlist-2")return QUrl("https://www.youtube.com/playlist?list=PL7EWYwaF6E-Exv72kVT4yYJM2lX-Xf66I");
    return {};
}
bool OnlineSources::allowedUrl(const QUrl& url){
    if(!url.isValid()||url.scheme()!="https"||!url.userInfo().isEmpty()||(url.port()!=-1&&url.port()!=443))return false;
    const auto host=url.host().toLower();
    for(const auto& domain:QStringList{"quickposes.com","proko.com","sketchdaily.net","poselibrary.com","sajypjdlmwfemphcaqvi.supabase.co"})
        if(host==domain||host.endsWith("."+domain))return true;
    return false;
}
void OnlineSources::requestPreview(const QString& setId){
    if(busy_)return;
    QVariantMap selected;for(const auto& value:sets_)if(value.toMap().value("id")==setId)selected=value.toMap();
    if(selected.isEmpty())return;
    if(!previewWorker_){
        previewWorker_=new OnlineSources(directory_,this);
        previewWorker_->setDownloadRoot(directory_+"/cache/online-previews");
        connect(previewWorker_,&OnlineSources::changed,this,[this]{previewError_=previewWorker_->error();emit previewChanged();});
        connect(previewWorker_,&OnlineSources::imported,this,[this](const QString& folder,const QString&,int){
            for(const auto& file:QDir(folder).entryList(QDir::Files)){QImageReader reader(folder+"/"+file);if(reader.canRead()){
                previewImage_=QUrl::fromLocalFile(folder+"/"+file).toString();
                for(auto& value:sets_){auto set=value.toMap();if(set.value("id")==previewSet_){set["preview"]=previewImage_;value=set;}}
                QFile previous(directory_+"/cache/online-previews/index.json");QJsonObject index;
                if(previous.open(QIODevice::ReadOnly))index=object(previous.readAll());
                previous.close();
                index[provider_+":"+previewSet_]=folder+"/"+file;
                QSaveFile cache(directory_+"/cache/online-previews/index.json");
                if(cache.open(QIODevice::WriteOnly)){cache.write(QJsonDocument(index).toJson());cache.commit();}
                if(setCache_.contains(provider_))setCache_[provider_].second=sets_;
                emit changed();emit previewChanged();break;
            }}
        });
    }
    previewWorker_->cancel();previewSet_=setId;previewImage_=selected.value("preview").toString();previewError_.clear();
    if(previewImage_.isEmpty()){
        QFile cache(directory_+"/cache/online-previews/index.json");
        if(cache.open(QIODevice::ReadOnly)){
            const auto path=object(cache.readAll()).value(provider_+":"+setId).toString();
            if(path.startsWith(directory_+"/cache/online-previews/")&&QImageReader(path).canRead())previewImage_=QUrl::fromLocalFile(path).toString();
        }
    }
    if(!previewImage_.isEmpty()){emit previewChanged();return;}
    previewWorker_->provider_=provider_;previewWorker_->sets_={selected};previewWorker_->poseBase_=poseBase_;previewWorker_->poseKey_=poseKey_;previewWorker_->prokoVersion_=prokoVersion_;
    previewWorker_->importImages(setId,1,true);
}
void OnlineSources::openWebsite(const QString& id){const auto url=website(id);if(!url.isEmpty())QDesktopServices::openUrl(url);}
// Single FIFO scheduler: a later range must never repeatedly overtake an
// earlier one, otherwise an interruption would discard most received bytes.
static int activeProkoRanges(const QSet<QNetworkReply*>& replies){
    return int(std::count_if(replies.cbegin(),replies.cend(),[](const auto* reply){
        return reply->request().url().host()=="files.proko.com" && reply->request().hasRawHeader("Range");
    }));
}
static bool measureRanges(){
    static const bool enabled=qEnvironmentVariableIsSet("GESTART_MEASURE_RANGES");
    return enabled;
}
void OnlineSources::dispatchRange(){
    if(rangeRequests_.isEmpty()||rangeTimer_.isActive())return;
    const auto elapsed=prokoRangeClock_.isValid()?prokoRangeClock_.elapsed():0;
    // Stagger range requests and return to one on congestion.
    const int concurrency=(prokoBudget_.floorMs>475 || prokoIntervalMs_>475)?1:
                          (prokoBudget_.clean<32?2:3);
    if(activeProkoRanges(replies_)>=concurrency)return; // finished() wakes the queue
    const auto interval=std::max(185,(std::max(prokoIntervalMs_,prokoBudget_.floorMs)+concurrency-1)/concurrency);
    const auto wait=std::max<qint64>(prokoCooldown_.remainingTime(),prokoRangeClock_.isValid()?interval-elapsed:0);
    if(wait>0){rangeTimer_.start(int(wait));return;}
    prokoRangeClock_.start();
    auto requestNext=rangeRequests_.takeFirst();
    requestNext();
    if(!rangeRequests_.isEmpty())rangeTimer_.start(0);
}
void OnlineSources::request(const QUrl& url,Callback done,const QJsonObject* body,bool image,int attempt,bool head,std::shared_ptr<Parts> parts,qint64 start,bool scheduled){
    if(parts && parts->finished)return;
    if(!allowedUrl(url)){fail("The source returned an unsupported link.");return;}
    const bool slowBackend=url.host()=="sajypjdlmwfemphcaqvi.supabase.co"&&!image;
    const bool prokoApi=url.host()=="www.proko.com";
    if((prokoApi || url.host()=="files.proko.com") && !prokoCooldown_.hasExpired()){
        const auto generation=generation_;
        const auto payload=body?*body:QJsonObject{};
        QTimer::singleShot(int(prokoCooldown_.remainingTime()),this,[this,generation,url,done,payload,hasBody=body!=nullptr,image,attempt,head,parts,start]{
            if(generation==generation_)request(url,done,hasBody?&payload:nullptr,image,attempt,head,parts,start);
        });
        return;
    }
    QNetworkRequest req(url);
    if(prokoApi)req.setRawHeader("Connection","close");
    if(prokoApi || slowBackend || image)req.setAttribute(QNetworkRequest::Http2AllowedAttribute,false);
    req.setTransferTimeout(prokoApi?35000:slowBackend?25000:10000);req.setMaximumRedirectsAllowed(5);
    if(image && !parts && segmentedHosts_.contains(url.host())) parts=std::make_shared<Parts>();
    const bool prokoFile=image && url.host()=="files.proko.com";
    const int chunk=prokoFile?14336:12288;
    // A single large JPEG can require hundreds of requests on a stalled connection.
    // Share the pacing clock across the entire job, including retries.
    if(prokoFile && parts && !scheduled){
        rangeRequests_.append([this,generation=generation_,url,done=std::move(done),attempt,parts,start]{
            if(generation==generation_)request(url,done,nullptr,true,attempt,false,parts,start,true);
        });
        dispatchRange();
        return;
    }
    // Fast fallback only on the initial attempt. Allow slow retries their full timeout.
    if(prokoFile && attempt==0)req.setTransferTimeout(parts?6000:5000);
    if(parts){
        req.setRawHeader("Connection","close");
        req.setRawHeader("Range","bytes="+QByteArray::number(start)+"-"+QByteArray::number(start+chunk-1));
        req.setRawHeader("Accept-Encoding","identity");
        if(!parts->validator.isEmpty())req.setRawHeader("If-Range",parts->validator);
    }
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::UserVerifiedRedirectPolicy);
    req.setRawHeader("User-Agent","Mozilla/5.0 (compatible; GestArtUltimate/2.1.3; desktop reference importer)");
    req.setRawHeader("Referer",website(provider_).toEncoded());
    req.setRawHeader("Accept",image?"image/*":"application/json,text/html,*/*");
    if(url.host()=="www.proko.com")req.setRawHeader("api-client-version",prokoVersion_.toUtf8());
    if(url.host()==QUrl(poseBase_).host()&&!poseKey_.isEmpty())req.setRawHeader("apikey",poseKey_.toUtf8());
    const bool hasBody=body!=nullptr;const QJsonObject payload=hasBody?*body:QJsonObject{};
    QNetworkReply* response;
    if(hasBody){req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");response=network_->post(req,(url.path().endsWith("/Next")?QJsonDocument(payload.value("_excludedIds").toArray()):QJsonDocument(payload)).toJson(QJsonDocument::Compact));}
    else response=head?network_->head(req):network_->get(req);
    replies_.insert(response);const auto generation=generation_;const auto limit=image?ImageLimit:MetadataLimit;
    auto exceeded=std::make_shared<bool>(false);
    auto blockedRedirect=std::make_shared<bool>(false);
    auto* deadline=new QTimer(response);deadline->setSingleShot(true);deadline->start(prokoApi?45000:slowBackend?35000:image?20000:15000);
    connect(deadline,&QTimer::timeout,response,&QNetworkReply::abort);
    connect(response,&QNetworkReply::redirected,this,[response,blockedRedirect](const QUrl& next){if(allowedUrl(next))response->redirectAllowed();else{*blockedRedirect=true;response->abort();}});
    connect(response,&QIODevice::readyRead,this,[response,limit,exceeded]{if(response->bytesAvailable()>limit){*exceeded=true;response->abort();}});
    connect(response,&QNetworkReply::finished,this,[this,response,generation,url,done=std::move(done),image,exceeded,blockedRedirect,payload,hasBody,attempt,head,parts,start,chunk,prokoFile,prokoApi]{
        replies_.remove(response);
        if(prokoFile && parts && !rangeRequests_.isEmpty() && !rangeTimer_.isActive())
            rangeTimer_.start(0);
        const auto status=response->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto networkError=response->error();const auto data=response->isOpen()?response->readAll():QByteArray{};response->deleteLater();
        if(generation!=generation_ || (parts && parts->finished))return;
        if(url.host()=="www.proko.com" && status==200){
            const auto v=response->rawHeader("api-server-version");
            if(QRegularExpression(R"(^[0-9]+\.[0-9]+\.[0-9]+$)").match(QString::fromLatin1(v)).hasMatch())
                prokoVersion_=QString::fromLatin1(v);
        }
        // A server can close a response after sending HTTP 200 and a JPEG prefix.
        // Restart in bounded ranges. Never append a full 200 response to a prefix.
        const bool interrupted=networkError==QNetworkReply::OperationCanceledError ||
            networkError==QNetworkReply::RemoteHostClosedError || networkError==QNetworkReply::TimeoutError;
        if(image && !parts && !*exceeded && !*blockedRedirect && interrupted && (status==0 || status==200)){
            request(url,std::move(done),nullptr,true,0,false,std::make_shared<Parts>());
            return;
        }
        const auto retryAfter=response->rawHeader("Retry-After").trimmed();
        bool seconds=false;
        const auto value=retryAfter.toLongLong(&seconds);
        const auto until=QDateTime::fromString(QString::fromLatin1(retryAfter),Qt::RFC2822Date);
        const qint64 wait=seconds?std::clamp<qint64>(value,0,86400)*1000:
            until.isValid()?std::clamp<qint64>(QDateTime::currentDateTimeUtc().msecsTo(until),0,86400000):0;
        if(prokoFile && status==403){
            prokoSuccesses_=0;
            prokoIntervalMs_=1600;
            // Never log a signed URL, raw error page or authorization headers.
            const auto body=data.left(8192).toLower();
            const auto category=body.contains("expired")?"expired":
                body.contains("invalidkey")||body.contains("missingkey")||body.contains("signaturedoesnotmatch")?"signature":
                body.contains("rate limit")||body.contains("too many requests")?"rate":
                body.contains("request blocked")?"blocked":body.contains("accessdenied")?"access-denied":"unspecified";
            qWarning()<<"Proko HTTP 403"<<category<<response->rawHeader("Content-Type")<<response->rawHeader("X-Amz-Cf-Pop")
                      <<"data bytes"<<data.size()<<response->rawHeader("Server")<<response->rawHeader("X-Cache")
                      <<"Retry-After"<<response->rawHeader("Retry-After")<<"offset"<<start;
            // Retry only temporary CDN refusals on a previously working guest
            // transfer. Never retry a rejected signature, login or purchase.
            const bool temporary=body.contains("rate limit")||body.contains("too many requests")||
                (wait>0 && !body.contains("accessdenied"))||
                (body.contains("request blocked") && response->rawHeader("Server")=="CloudFront"
                 && (acceptedSincePause_>0 || denialCount_>0));
            if(importing_ && !*blockedRedirect && !*exceeded && temporary &&
               !body.contains("expired") && !body.contains("signature") &&
               !body.contains("invalidkey") && !body.contains("missingkey") &&
               !body.contains("accessdenied") && !body.contains("geographic")){
                const bool newPause=resumeTime_.isEmpty();
                if(newPause && denialCount_>=3){
                    fail("Proko denied the file request (HTTP 403). Wait and resume the download later.");
                    return;
                }
                if(newPause){
                    ++denialCount_;acceptedSincePause_=0;
                    prokoBudget_.congested();
                    for(const auto& item:activeParts_)if(auto part=item.lock())part->save();
                }
                const int pause=std::max({int(wait),int(prokoCooldown_.remainingTime()),
                    newPause?pauseBaseMs_*(1<<(denialCount_-1)):1});
                prokoCooldown_.setRemainingTime(pause,Qt::PreciseTimer);
                resumeTimer_.start(pause);
                resumeTime_=QDateTime::currentDateTime().addMSecs(pause).toString("HH:mm:ss");
                qInfo()<<"Proko paused until"<<resumeTime_<<"interval ms"<<prokoBudget_.floorMs;
                emit changed();
                if(generation==generation_)request(url,done,nullptr,true,attempt,false,parts,start);
                return;
            }
            fail("Proko denied the file request (HTTP 403). Wait and resume the download later.");
            return;
        }
        if(*exceeded||data.size()>(image?ImageLimit:MetadataLimit)||networkError!=QNetworkReply::NoError||status<200||status>=300){
            if(prokoApi)qWarning()<<"Proko API"<<url.path().section('/',-1)<<status<<networkError<<"attempt"<<attempt;
            const bool transient=((parts || prokoApi) && interrupted)||status==408||status==429||status>=500||(status==0&&networkError!=QNetworkReply::ContentAccessDenied);
            // Creating a Proko timer/session is a mutation; retry only reads and read-only RPCs.
            const bool retryable=!hasBody||url.path().contains("/functions/v1/")||url.path().endsWith("/Next");
            // Preserve verified bytes during a short outage without retrying a rejected range.
            const bool stalledRange=parts && interrupted && (status==0 || status==206);
            // Do not keep opening connections through a sustained outage.
            // Retain already verified chunks while the server is unreachable.
            static constexpr int prokoDelays[]={2000,10000,30000,90000,180000,300000};
            const int retries=stalledRange?(prokoFile?int(std::size(prokoDelays)):4):1;
            if(prokoFile && transient){
                prokoSuccesses_=0;
                prokoIntervalMs_=std::clamp(prokoIntervalMs_*2,600,1600);
                if(status==429||status==503)prokoBudget_.congested();
                if(stalledRange){
                    prokoBudget_.clean=0;
                    // During an outage let one request test recovery before the rest.
                    const int backoff=prokoDelays[std::min(attempt,retries-1)];
                    if(backoff>prokoCooldown_.remainingTime())prokoCooldown_.setRemainingTime(backoff);
                }
            }
            if(prokoFile)qWarning()<<"Proko transfer"<<status<<networkError<<"offset"<<start<<"attempt"<<attempt;
            if((prokoApi||prokoFile) && (status==429||(status==503&&wait>0))){
                // Pause both image slots and page reads, not just the failed request.
                const int pause=std::max(int(wait),status==429?15000:750);
                if(pause>prokoCooldown_.remainingTime())prokoCooldown_.setRemainingTime(pause);
                if(status==429 && attempt>=retries){fail("Proko rate limit reached. Resume the download later.");return;}
            }
            if(transient&&retryable&&!*exceeded&&!*blockedRedirect&&attempt<retries){
                int delay=wait?int(wait):(750<<attempt);
                if(prokoFile && stalledRange){
                    delay=std::max(delay,prokoDelays[attempt]);
                }
                QTimer::singleShot(delay,this,[this,generation,url,done,image,payload,hasBody,attempt,head,parts,start]{if(generation==generation_)request(url,done,hasBody?&payload:nullptr,image,attempt+1,head,parts,start);});return;
            }
            if(prokoFile && stalledRange){
                fail("Could not connect. Check your connection and try again.");
                return;
            }
            if(image){if(parts)parts->finished=true;++failed_;imageDone();return;}
            fail(status==401||status==403?"This source requires access on its website.":"Could not connect. Check your connection and try again.");return;
        }
        if(image && status==206){
            static const QRegularExpression range(R"(^bytes (\d+)-(\d+)/(\d+)$)");
            const auto match=range.match(QString::fromLatin1(response->rawHeader("Content-Range")));
            const auto first=match.captured(1).toLongLong(),end=match.captured(2).toLongLong(),total=match.captured(3).toLongLong();
            auto validator=response->rawHeader("ETag");
            if(validator.isEmpty() || validator.startsWith("W/"))validator=response->rawHeader("Last-Modified");
            if(!parts || !match.hasMatch() || start!=first || end<start ||
               end>=total || total>ImageLimit || end-start+1!=data.size() ||
               data.size()!=std::min<qint64>(chunk,total-start) ||
               (parts->total>=0 && (parts->total!=total || parts->validator!=validator))){
                if(prokoFile)qWarning()<<"Proko inconsistent range"<<start<<first<<end<<total;
                if(parts)parts->finished=true;
                ++failed_;imageDone();return;
            }
            // Recover gradually after a stall. Only validated partial replies count.
            if(prokoFile && resumeTime_.isEmpty()){
                if(measureRanges())qInfo()<<"Range sample"<<QDateTime::currentMSecsSinceEpoch()
                    <<data.size()<<activeProkoRanges(replies_)+1<<acceptedSincePause_;
                prokoBudget_.accepted();
                if(++acceptedSincePause_>=512)denialCount_=0;
            }
            if(prokoFile && ++prokoSuccesses_>=8){
                prokoIntervalMs_=std::max(100,prokoIntervalMs_*3/4);
                prokoSuccesses_=0;
            }
            if(start==0){
                parts->total=total;
                parts->validator=validator;
                parts->bytes.resize(total);
                parts->next=data.size();
                if(prokoFile && total>data.size() && !folder_.isEmpty()){
                    const auto key=QCryptographicHash::hash(url.path(QUrl::FullyEncoded).toUtf8(),QCryptographicHash::Sha256).toHex();
                    parts->restore(folder_+"/.proko-"+QString::fromLatin1(key)+".part",data);
                    activeParts_.removeIf([](const auto& entry){return entry.expired();});
                    activeParts_.append(std::weak_ptr<Parts>(parts));
                }
            }
            std::copy(data.begin(),data.end(),parts->bytes.begin()+start);
            parts->received+=data.size();
            if(!parts->checkpoint.isEmpty()&&start>=parts->prefix){
                parts->pending.insert(start,data.size());
                while(parts->pending.contains(parts->prefix)){
                    const auto length=parts->pending.take(parts->prefix);
                    parts->prefix+=length;
                }
                if(parts->prefix-parts->saved>=512*1024){
                    parts->save();
                    parts->saved=parts->prefix;
                }
            }
            if(parts->received<total){
                // Bound concurrency per image, even for very large packs.
                const int parallelism=start==0?std::clamp((prokoFile?4:6)/std::max(1,activeImages_),1,4):1;
                for(int i=0;i<parallelism && parts->next<total;++i){
                    const auto offset=parts->next;
                    parts->next+=chunk;
                    request(url,done,nullptr,true,0,false,parts,offset);
                }
                return;
            }
            parts->finished=true;
            segmentedHosts_.insert(url.host());
            done(std::move(parts->bytes));
            if(!parts->checkpoint.isEmpty())QFile::remove(parts->checkpoint);
            return;
        }
        if(prokoFile && resumeTime_.isEmpty() && ++acceptedSincePause_>=8)denialCount_=0;
        if(parts)parts->finished=true;
        done(data);
    });
}
void OnlineSources::fail(const QString& message){
    error_=message;abortRequests();
    if(importing_&&completed_>0){finish();return;}
    busy_=false;importing_=false;emit changed();
}
void OnlineSources::cancel(){
    abortRequests();
    if(importing_&&completed_>0){error_="Download stopped. Completed images were kept.";finish();return;}
    busy_=false;importing_=false;emit changed();
}
void OnlineSources::poseRequest(const QString& function,const QJsonObject& body,Callback done){request(QUrl(poseBase_+"/functions/v1/"+function),std::move(done),&body);}
void OnlineSources::selectProvider(const QString& id,bool refresh){
    if(busy_||website(id).isEmpty())return;
    if(previewWorker_)previewWorker_->cancel();previewImage_.clear();previewError_.clear();emit previewChanged();
    ++generation_;provider_=id;sets_.clear();error_.clear();completed_=0;requested_=0;busy_=true;emit changed();
    const auto cached=setCache_.value(id);
    if(!refresh&&!cached.second.isEmpty()&&QDateTime::currentMSecsSinceEpoch()-cached.first<600000){sets_=cached.second;busy_=false;emit changed();return;}
    catalogDeadline_.start();
    if(id=="quickposes"){
        for(const auto& pair:QList<QPair<QString,QString>>{{"pose_all_all","Full body"},{"face_all","Faces"},{"hands_all","Hands"},{"feet_all","Feet"},{"animals","Animals"},{"landscapes","Landscapes"},{"urban","Urban"}})
            sets_.append(QVariantMap{{"id",pair.first},{"name",pair.second},{"translate",true}});
        busy_=false;cacheSets();emit changed();return;
    }
    if(id=="sketchdaily"){sets_.append(QVariantMap{{"id","FullBodies"},{"name","Full body"},{"translate",true}});busy_=false;cacheSets();emit changed();return;}
    if(id=="proko"){
        // The timer establishes the anonymous cookie jar. Avoid downloading the full HTML.
        request(website(id),[this](const QByteArray&){
        // Proko lists guest packs first. Continue across full guest pages.
        const auto loadPage=[this](auto next,int page)->void{
            request(QUrl("https://www.proko.com/api/reference_packs?per_page=10&page="+QString::number(page)),
                    [this,next,page](const QByteArray& data){
                const auto doc=object(data);
                const auto items=doc.value("data").toArray();
                const auto paging=doc.value("meta").toObject().value("paging").toObject();
                const auto offset=paging.value("offset_value").toInt();
                if(offset!=(page-1)*10){fail("The source repeated a page. Refresh it and try again.");return;}
                const auto previous=sets_.size();
                for(const auto& pack:items){
                    const auto p=pack.toObject();if(!p.value("free").toBool())continue;
                    const auto owner=p.value("owner").toObject();
                    const auto credit=owner.value("name").toString().isEmpty()?owner.value("username").toString():owner.value("name").toString();
                    sets_.append(QVariantMap{{"id",p.value("id").toString()},{"name",p.value("title").toString()},{"credit",credit},{"imageCount",p.value("images_count").toInt()},
                        {"preview",QString("https://img-resizer.proko.com/resize/reference_pack/cover_image/380x214x1/")+p.value("cover_image").toObject().value("signature").toString()+(p.value("has_mature_content").toBool()?"/blur/250bp":"")}});
                }
                if(items.size()==10 && sets_.size()-previous==10 &&
                   offset+10<paging.value("total_count").toInt() && page<100){
                    next(next,page+1);return;
                }
                busy_=false;cacheSets();
                if(sets_.isEmpty())error_="No accessible images were returned. Open the source website.";
                emit changed();
            });
        };
        loadPage(loadPage,1);
        },nullptr,false,0,true);return;
    }
    request(website(id),[this](const QByteArray& data){
        const auto match=QRegularExpression("<script[^>]*src=\"([^\"]*/assets/(?:index|main)-[^\"]+\\.js)\"").match(QString::fromUtf8(data));
        const auto script=website(provider_).resolved(QUrl(match.captured(1)));
        if(!match.hasMatch()){fail("The source changed its format. Open its website.");return;}
        request(script,[this](const QByteArray& source){
            const auto text=QString::fromUtf8(source);
            const auto base=QRegularExpression(R"rx(["'`](https://sajypjdlmwfemphcaqvi\.supabase\.co)["'`])rx").match(text);
            const auto key=QRegularExpression(R"rx(["'`](eyJ[A-Za-z0-9_.-]{100,})["'`])rx").match(text);
            if(!base.hasMatch()||!key.hasMatch()){fail("The source changed its format. Open its website.");return;}
            poseBase_=base.captured(1);poseKey_=key.captured(1);
            poseRequest("list-accessible-galleries",{{"signedUrlTtl",3600},{"previewOnly",false}},[this](const QByteArray& result){
                for(const auto& value:object(result).value("galleries").toArray()){
                    const auto g=value.toObject();if(!g.value("isFreeAccess").toBool())continue;
                    for(const auto& folder:QStringList{"sfw","nsfw"}){
                        if(!g.value(folder=="sfw"?"hasSfw":"hasNsfw").toBool())continue;
                        sets_.append(QVariantMap{{"id",g.value("id").toString()+"|"+folder},{"name",g.value("name").toString()+" · "+folder.toUpper()},{"imageCount",g.value(folder=="sfw"?"sfwCount":"nsfwCount").toInt()},
                            {"preview",allowedUrl(QUrl(g.value(folder=="sfw"?"coverUrlSfw":"coverUrlNsfw").toString()))?g.value(folder=="sfw"?"coverUrlSfw":"coverUrlNsfw").toString():QString{}}});
                    }
                }
                busy_=false;cacheSets();if(sets_.isEmpty())error_="No accessible images were returned. Open the source website.";emit changed();
            });
        });
    });
}
QList<OnlineSources::Reference> OnlineSources::parseReferences(const QString& provider,const QByteArray& data){
    const auto doc=QJsonDocument::fromJson(data);QJsonArray values;
    if(provider=="quickposes")values=doc.array();
    else if(provider=="proko")values=doc.object().value("data").toArray();
    else if(provider=="poselibrary")values=doc.object().value("images").toArray();
    else if(provider=="sketchdaily"&&!doc.object().isEmpty())values.append(doc.object());
    QList<Reference> result;QSet<QString> ids;
    for(const auto& value:values){const auto p=value.toObject();Reference ref;
        if(provider=="quickposes"){
            ref.id=identifier(p.value("id"));const auto path=p.value("src").toString();
            if(path.isEmpty()||path.contains("..")||path.contains(":")||path.startsWith('/'))continue;
            ref.url=QUrl("https://quickposes.com/assets/poses/"+path);ref.credit=p.value("contributor").toString();
        }else if(provider=="proko"){
            const auto image=p.value("image").toObject();if(image.value("is_invalid").toBool())continue;
            ref.id=image.value("filename").toString();ref.url=QUrl(image.value("download_url").toString());ref.credit=p.value("pack_title").toString();
        }else if(provider=="poselibrary"){
            ref.id=p.value("poseId").toString();ref.url=QUrl(p.value("src").toString());ref.credit=p.value("filePath").toString();
        }else if(provider=="sketchdaily"){
            ref.id=p.value("id").toString();const auto path=p.value("file").toString();
            if(path.contains("..")||!path.startsWith('/'))continue;
            ref.url=QUrl("https://files.sketchdaily.net/references"+path);ref.credit=p.value("photographer").toObject().value("name").toString();
        }
        if(ref.id.isEmpty()||ids.contains(ref.id)||!allowedUrl(ref.url))continue;
        ids.insert(ref.id);result.append(ref);
    }
    return result;
}
QVariantMap OnlineSources::normalizedFilters(const QString& provider,const QVariantMap& filters){
    QVariantMap result;
    if(provider!="quickposes"&&provider!="sketchdaily")return result;
    const auto accept=[&](const QString& key,const QStringList& allowed){const auto value=filters.value(key).toString();if(allowed.contains(value)&&value!="all")result[key]=value;};
    accept("gender",{"all","male","female"});accept("clothing",{"all","clothed","nude"});
    if(provider=="sketchdaily"){accept("pose",{"all","action","stationary"});accept("angle",{"all","front","side","back","above"});}
    return result;
}
QString OnlineSources::quickposesDescriptor(const QString& setId,const QVariantMap& filters){
    const auto type=setId.section('_',0,0);
    if(!QStringList{"pose","face","hands","feet"}.contains(type))return setId;
    const auto values=normalizedFilters("quickposes",filters);
    QString result=type+"_"+values.value("gender","all").toString();
    if(type=="pose"||type=="feet")result+="_"+(values.value("clothing")=="clothed"?QString("non-nude"):values.value("clothing")=="nude"?QString("nude & semi-nude"):QString("all"));
    return result;
}
QUrl OnlineSources::sketchUrl(const QVariantMap& filters){
    QUrl url("https://api-test.sketchdaily.net/ReferenceSite/FullBodies/Next");QUrlQuery query;
    const auto values=normalizedFilters("sketchdaily",filters);
    if(values.contains("gender"))query.addQueryItem("Gender",values.value("gender")=="male"?"Male":"Female");
    if(values.contains("clothing"))query.addQueryItem("Clothing",values.value("clothing")=="clothed"?"true":"false");
    if(values.contains("pose"))query.addQueryItem("PoseType",values.value("pose")=="action"?"Action":"Stationary");
    if(values.contains("angle")){const QMap<QString,QString> angles{{"front","Front"},{"side","Side"},{"back","Back"},{"above","AboveOrBelow"}};query.addQueryItem("ViewAngle",angles.value(values.value("angle").toString()));}
    url.setQuery(query);return url;
}
void OnlineSources::importImages(const QString& setId,int count,bool separateCollection,const QVariantMap& filters){
    if(busy_)return;
    QVariantMap selected;for(const auto& value:sets_)if(value.toMap().value("id").toString()==setId){selected=value.toMap();break;}
    if(selected.isEmpty())return;
    wholePack_=count==0;
    if(wholePack_&&provider_=="sketchdaily"){error_="This source offers random references, not a complete pack. Choose an image count.";emit changed();return;}
    if(wholePack_&&provider_=="proko"&&selected.value("imageCount").toInt()<=0){error_="The source did not report the pack size. Refresh the source or choose an image count.";emit changed();return;}
    separateCollection_=separateCollection;filters_=normalizedFilters(provider_,filters);
    if(provider_=="quickposes"){const auto type=setId.section('_',0,0);if(!QStringList{"pose","feet","hands","face"}.contains(type))filters_.clear();else if(type=="hands"||type=="face")filters_.remove("clothing");}
    const auto base=downloadRoot_.isEmpty()?directory_+"/online-references":downloadRoot_;
    auto label=selected.value("name").toString();label.replace(QRegularExpression("[^\\p{L}\\p{N} _.-]"),"_");label=label.left(48).trimmed();while(label.endsWith('.'))label.chop(1);
    const auto hash=QString::fromLatin1(QCryptographicHash::hash(setId.toUtf8()+(filters_.isEmpty()?QByteArray{}:QJsonDocument::fromVariant(filters_).toJson(QJsonDocument::Compact)),QCryptographicHash::Sha256).toHex().left(12));
    folder_=separateCollection?base+"/sets/"+provider_+"/"+label+"-"+hash:base+"/"+provider_;
    ++generation_;setId_=setId;setName_=selected.value("name").toString();setCredit_=selected.value("credit").toString();error_.clear();queue_.clear();manifest_=QJsonArray{};sketchIds_.clear();
    requested_=wholePack_?std::max(0,selected.value("imageCount").toInt()):std::clamp(count,1,100);completed_=index_=failed_=attempts_=0;totalBytes_=0;busy_=true;importing_=true;emit changed();
    if(provider_=="quickposes")request(QUrl("https://quickposes.com/ajax/getPosesForSlider/"+quickposesDescriptor(setId,filters_)),[this](const QByteArray& data){acceptReferences(parseReferences(provider_,data));});
    else if(provider_=="sketchdaily")fetchSketch();
    else if(provider_=="poselibrary"){
        poseRequest("get-gallery-poses",{{"galleryId",setId.section('|',0,0)},{"contentFolder",setId.section('|',1,1)},
            {"signedUrlTtl",3600},{"metadataOnly",true},{"includeFullSize",false}},[this](const QByteArray& data){
            QList<QJsonValue> rows;
            QSet<QString> paths;
            for(const auto& item:object(data).value("images").toArray()){
                const auto row=item.toObject();
                const auto path=row.value("filePath").toString();
                if(row.value("isActive").toBool(true) && !path.isEmpty() && !paths.contains(path)){
                    rows.append(item);
                    paths.insert(path);
                }
            }
            std::shuffle(rows.begin(),rows.end(),*QRandomGenerator::global());
            QJsonArray selected;
            for(const auto& row:rows){
                if(!wholePack_ && selected.size()>=requested_)break;
                selected.append(row);
            }
            fetchPoseUrls(selected,0);
        });
    }
    else if(provider_=="proko"){
        prokoIds_.clear();
        prokoFiles_.clear();
        for(const auto& name:QDir(folder_).entryList(QDir::Files|QDir::NoSymLinks)){
            const auto key=name.section('.',0,0);
            if(key.size()==64)prokoFiles_.insert(key,name);
        }
        const QJsonObject create{{"timer_tool",QJsonObject{{"images_count",requested_},{"seconds_per_image",30},{"reference_pack_ids",QJsonArray{setId}}}}};
        request(QUrl("https://www.proko.com/api/timer_tools"),[this](const QByteArray& data){
            const auto id=object(data).value("data").toObject().value("id").toString();
            if(!QRegularExpression("^[a-zA-Z0-9-]+$").match(id).hasMatch()){fail("The source changed its format. Open its website.");return;}
            const auto base="https://www.proko.com/api/timer_tools/"+id;
            const QJsonObject start{{"refresh",true}};
            request(QUrl(base+"/sessions"),[this,base](const QByteArray&){fetchProkoImages(base);},&start);
        },&create);
    }
}
void OnlineSources::fetchPoseUrls(QJsonArray files,int offset){
    if(offset>=files.size()){
        acceptReferences(queue_);
        return;
    }
    QJsonArray batch;
    QSet<QString> ids;
    while(offset<files.size() && batch.size()<8){
        const auto row=files.at(offset++).toObject();
        batch.append(row.value("filePath"));
        ids.insert(row.value("poseId").toString());
    }
    poseRequest("get-pose-metadata",{{"action","sign-images"},{"rendition","src"},{"filePaths",batch},
        {"galleryIds",QJsonArray{setId_.section('|',0,0)}},{"contentFolder",setId_.section('|',1,1)},{"signedUrlTtl",3600}},
        [this,files,offset,ids](const QByteArray& data){
            for(const auto& ref:parseReferences("poselibrary",data))
                if(ids.contains(ref.id))queue_.append(ref);
            fetchPoseUrls(files,offset);
        });
}
void OnlineSources::fetchProkoImages(const QString& base,int page){
    const auto pageSize=std::min(8,requested_);
    request(QUrl(base+"/images?per_page="+QString::number(pageSize)+"&page="+QString::number(page)+"&with=image,pack_title"),[this,base,page](const QByteArray& data){
        const auto pageData=object(data).value("data");
        if(!pageData.isArray()){fail("The source changed its format. Open its website.");return;}
        const auto values=pageData.toArray();
        const int previous=queue_.size();
        for(const auto& ref:parseReferences("proko",data)){
            if(queue_.size()>=requested_)break;
            if(prokoIds_.contains(ref.id))continue;
            prokoIds_.insert(ref.id);
            queue_.append(ref);
        }
        const bool last=queue_.size()>=requested_||values.isEmpty();
        if(!last && queue_.size()==previous){fail("The source repeated a page. Refresh it and try again.");return;}
        if(last && queue_.isEmpty()){fail("No accessible images were returned. Open the source website.");return;}
        // On resume, collect every cached entry first, even when the timer shuffled the pack.
        if(!prokoFiles_.isEmpty()){
            if(last){
                if(wholePack_&&queue_.size()<requested_)error_="Some images in this pack are not accessible.";
                acceptReferences(queue_);return;
            }
        }else{
            // A fresh pack can start immediately while later pages are in flight.
            prokoPaging_=!last;
            const auto generation=generation_;
            downloadNext();
            if(last||generation!=generation_||!importing_)return;
        }
        fetchProkoImages(base,page+1);
    });
}
void OnlineSources::fetchSketch(){
    if(!busy_||!importing_||sketchPending_)return;
    sketchPending_=true;++attempts_;
    // /Next accepts an exclusion array; use the shared bounded request path.
    const QJsonObject body{{"_excludedIds",QJsonArray::fromStringList(sketchIds_)}};
    request(sketchUrl(filters_),[this](const QByteArray& data){
        sketchPending_=false;
        const auto refs=parseReferences("sketchdaily",data);
        for(const auto& ref:refs)if(!sketchIds_.contains(ref.id)){sketchIds_.append(ref.id);queue_.append(ref);}
        downloadNext();
    },&body);
}
void OnlineSources::acceptReferences(QList<Reference> references){
    if(references.isEmpty()){fail("No accessible images were returned. Open the source website.");return;}
    std::shuffle(references.begin(),references.end(),*QRandomGenerator::global());
    if(wholePack_ && provider_=="proko"){
        // Count completed images first when resuming a shuffled timer session.
        const auto missing=std::stable_partition(references.begin(),references.end(),[&](const Reference& ref){
            return prokoFiles_.contains(referenceHash(provider_,ref.id));
        });
        const auto partial=QDir(folder_).entryList({".proko-*.part"},QDir::Files|QDir::Hidden|QDir::NoSymLinks);
        if(!partial.isEmpty())std::stable_partition(missing,references.end(),[&](const Reference& ref){
            const auto key=QCryptographicHash::hash(ref.url.path(QUrl::FullyEncoded).toUtf8(),QCryptographicHash::Sha256).toHex();
            return partial.contains(".proko-"+QString::fromLatin1(key)+".part");
        });
    }
    queue_=wholePack_?references:references.mid(0,requested_);
    requested_=queue_.size();emit changed();downloadNext();
}
void OnlineSources::imageDone(){
    --activeImages_;const auto generation=generation_;emit changed();
    QTimer::singleShot(0,this,[this,generation]{if(generation==generation_)downloadNext();});
}
void OnlineSources::downloadNext(){
    if(!busy_||!importing_)return;
    if(!QDir().mkpath(folder_)){fail("Cannot save images. Check free space and folder access.");return;}
    while(busy_&&importing_&&activeImages_<(provider_=="proko"?2:4)&&index_<queue_.size()){
        const auto reference=queue_[index_++];++activeImages_;
        const auto hash=referenceHash(provider_,reference.id);
        const auto file=folder_+"/"+hash;
        auto record=[this,reference](const QString& filename){
            manifest_.append(QJsonObject{{"file",filename},{"provider",provider_},{"referenceId",reference.id},{"credit",setCredit_.isEmpty()?reference.credit:setCredit_+" · "+reference.credit},{"set",setName_},{"setId",setId_},{"filters",QJsonObject::fromVariantMap(filters_)},{"website",website(provider_).toString()}});
            ++completed_;imageDone();
        };
        bool cached=false;
        const auto candidates=provider_=="proko"?prokoFiles_.values(hash):QDir(folder_).entryList({hash+".*"},QDir::Files);
        for(const auto& name:candidates){
            QImageReader reader(folder_+"/"+name);if(reader.canRead()){record(name);cached=true;break;}
        }
        if(cached)continue;
        request(reference.url,[this,file,record](const QByteArray& data){
            if(!wholePack_&&totalBytes_+data.size()>JobLimit){fail("The download is too large. Choose fewer images.");return;}
            QBuffer buffer;buffer.setData(data);buffer.open(QIODevice::ReadOnly);QImageReader reader(&buffer);const auto size=reader.size();
            if(!reader.canRead()||size.isEmpty()||qint64(size.width())*size.height()>64000000){++failed_;imageDone();return;}
            const auto format=reader.format();
            if(!QList<QByteArray>{"jpeg","png","webp","avif","gif","bmp"}.contains(format)||reader.read().isNull()){++failed_;imageDone();return;}
            const auto filename=file+"."+(format=="jpeg"?QString("jpg"):QString::fromLatin1(format));
            QSaveFile out(filename);if(!out.open(QIODevice::WriteOnly)||out.write(data)!=data.size()||!out.commit()){fail("Cannot save images. Check free space and folder access.");return;}
            totalBytes_+=data.size();record(QFileInfo(filename).fileName());
        },nullptr,true);
    }
    if(provider_=="sketchdaily"&&queue_.size()<requested_&&attempts_<requested_+8){fetchSketch();return;}
    if(activeImages_==0&&index_>=queue_.size()&&!sketchPending_&&!prokoPaging_)finish();
}
void OnlineSources::finish(){
    if(!importing_)return;
    if(completed_==0){busy_=false;importing_=false;if(error_.isEmpty())error_="No images could be downloaded. Try again or open the source website.";emit changed();return;}
    const auto folder=folder_;
    // Keep attribution for earlier imports when extending an existing collection.
    QFile previous(folder+"/sources.json");QJsonObject records;
    if(previous.open(QIODevice::ReadOnly))records=object(previous.readAll());
    previous.close();
    for(const auto& value:manifest_){const auto entry=value.toObject();records[entry.value("file").toString()]=entry;}
    const auto sourceData=QJsonDocument(records).toJson();QSaveFile provenance(folder+"/sources.json");
    if(!provenance.open(QIODevice::WriteOnly)||provenance.write(sourceData)!=sourceData.size()||!provenance.commit())
        error_="Images were saved, but the source index could not be updated. Check folder access.";
    busy_=false;importing_=false;if((failed_>0||completed_<requested_)&&error_.isEmpty())error_="Some images could not be downloaded.";
    emit changed();emit imported(folder,separateCollection_?nameFor(provider_)+" · "+setName_:nameFor(provider_),completed_);
}
