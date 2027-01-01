#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QJsonObject>
#include <QJsonArray>
#include <QVariantList>
#include <QUrl>
#include <algorithm>
#include <functional>
#include <memory>
#include <QSet>
#include <QTimer>
#include <QElapsedTimer>
#include <QDeadlineTimer>
#include <QDateTime>

class OnlineSources : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString provider READ provider NOTIFY changed)
    Q_PROPERTY(QVariantList sets READ sets NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool importing READ importing NOTIFY changed)
    Q_PROPERTY(int completed READ completed NOTIFY changed)
    Q_PROPERTY(int requested READ requested NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString previewImage READ previewImage NOTIFY previewChanged)
    Q_PROPERTY(QString previewError READ previewError NOTIFY previewChanged)
    Q_PROPERTY(bool previewBusy READ previewBusy NOTIFY previewChanged)
public:
    struct Reference {QString id;QUrl url;QString credit;};
    explicit OnlineSources(QString directory,QObject* parent=nullptr,QNetworkAccessManager* network=nullptr);
    ~OnlineSources() override;
    QString provider()const{return provider_;}
    QVariantList sets()const{return sets_;}
    bool busy()const{return busy_;}
    bool importing()const{return importing_;}
    int completed()const{return completed_;}
    int requested()const{return requested_;}
    QString resumeTime() const {return resumeTime_;}
    QString error()const{return error_;}
    Q_INVOKABLE void selectProvider(const QString& id,bool refresh=false);
    Q_INVOKABLE void importImages(const QString& setId,int count,bool separateCollection=false,const QVariantMap& filters={});
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void openWebsite(const QString& id);
    Q_INVOKABLE QUrl siteUrl(const QString& id)const{return website(id);}
    static QUrl website(const QString& id);
    Q_INVOKABLE void requestPreview(const QString& setId);
    QString previewImage()const{return previewImage_;}
    QString previewError()const{return previewError_;}
    bool previewBusy()const{return previewWorker_&&previewWorker_->busy();}
    void copyCatalogFrom(const OnlineSources& source);
    void setDownloadRoot(const QString& root){downloadRoot_=root;}
    static QVariantMap normalizedFilters(const QString& provider,const QVariantMap& filters);
    static QString quickposesDescriptor(const QString& setId,const QVariantMap& filters);
    static QUrl sketchUrl(const QVariantMap& filters);
    static bool allowedUrl(const QUrl& url);
    static QList<Reference> parseReferences(const QString& provider,const QByteArray& data);
signals:
    void changed();
    void previewChanged();
    void imported(const QString& folder,const QString& name,int count);
private:
    using Callback=std::function<void(QByteArray)>;
    struct Parts {
        QByteArray bytes,validator;
        qint64 total=-1,next=0,received=0;
        bool finished=false;
        QString checkpoint;
        QByteArray identity;
        QHash<qint64,qint64> pending;
        qint64 prefix=0,saved=0;
        void restore(const QString& path,const QByteArray& first);
        void save() const;
    };
    QList<std::weak_ptr<Parts>> activeParts_;
    QSet<QString> segmentedHosts_;
    friend class OnlineTests;
    // Use measured sustained throughput instead of an initial burst. Reduce
    // request frequency on congestion, recover only after a long clean run.
    struct RangeBudget {
        int floorMs=475,clean=0;
        void congested(){clean=0;floorMs=std::min(1600,floorMs*3/2);}
        void accepted(){
            if(++clean>=1024){floorMs=std::max(400,floorMs-25);clean=0;}
        }
    } prokoBudget_;
    int pauseBaseMs_=15*60*1000,denialCount_=0,acceptedSincePause_=0;
    QString resumeTime_;
    QTimer resumeTimer_;
    QElapsedTimer prokoRangeClock_;
    QTimer rangeTimer_;
    QList<std::function<void()>> rangeRequests_;
    void dispatchRange();
    QDeadlineTimer prokoCooldown_;
    int prokoIntervalMs_=250,prokoSuccesses_=0;
    bool prokoPaging_=false;
    QSet<QString> prokoIds_;
    QMultiHash<QString,QString> prokoFiles_;
    void fetchPoseUrls(QJsonArray files,int offset);
    void request(const QUrl& url,Callback done,const QJsonObject* body=nullptr,bool image=false,int attempt=0,bool head=false,std::shared_ptr<Parts> parts={},qint64 start=0,bool scheduled=false);
    void abortRequests();
    void imageDone();
    void cacheSets();
    void fail(const QString& message);
    void finish();
    void downloadNext();
    void fetchSketch();
    void fetchProkoImages(const QString& base,int page=1);
    void acceptReferences(QList<Reference> references);
    void poseRequest(const QString& function,const QJsonObject& body,Callback done);
    bool separateCollection_=false,wholePack_=false;
    QString folder_,downloadRoot_;
    QString directory_,provider_,setId_,setName_,setCredit_,error_,poseBase_,poseKey_,prokoVersion_="41.0.0";
    QVariantList sets_;
    QVariantMap filters_;
    QList<Reference> queue_;
    QJsonArray manifest_;
    QStringList sketchIds_;
    QNetworkAccessManager* network_;
    QSet<QNetworkReply*> replies_;
    QHash<QString,QPair<qint64,QVariantList>> setCache_;
    OnlineSources* previewWorker_=nullptr;
    QString previewImage_,previewError_,previewSet_;
    bool sketchPending_=false;
    int activeImages_=0;
    QTimer catalogDeadline_;
    quint64 generation_=0;
    bool busy_=false,importing_=false;
    int requested_=0,completed_=0,index_=0,failed_=0,attempts_=0;
    qint64 totalBytes_=0;
};
