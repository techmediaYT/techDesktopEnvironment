#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <qqml.h>
#include <QProcess>
#include <QObject>
#include <QStringList>
#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif
class UpdateController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString output READ output NOTIFY outputChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
public:
    explicit UpdateController(QObject *p=nullptr):QObject(p) {
        connect(&m, &QProcess::readyReadStandardOutput, this,[this]{append(QString::fromLocal8Bit(m.readAllStandardOutput()));});
        connect(&m, &QProcess::readyReadStandardError, this,[this]{append(QString::fromLocal8Bit(m.readAllStandardError()));});
        connect(&m,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int c,QProcess::ExitStatus){
            m_running=false; emit runningChanged(); m_status=c==0?"Update completed.":"Update failed. Check the log below."; emit statusChanged();});
        connect(&m,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){
            m_running=false; emit runningChanged(); m_status="Could not start pkexec. Check PolicyKit."; emit statusChanged();});
    }
    bool running()const{return m_running;} QString output()const{return m_output;} QString status()const{return m_status;}
    Q_INVOKABLE void startUpdate(const QString &source) {
        if(m_running)return;
        QStringList a{"techconfig","update","techDE"};
        if(source=="apt")a<<"-a"<<"official"; else if(source=="dnf")a<<"-d"<<"official"; else a<<"-g"<<"official";
        m_output.clear();emit outputChanged();m_status="Requesting administrator authorization...";emit statusChanged();
        m_running=true;emit runningChanged();m.start("pkexec",a);
    }
signals:
    void runningChanged();
    void outputChanged();
    void statusChanged();
private:
    void append(const QString&s){m_output+=s;if(m_output.size()>24000)m_output=m_output.right(24000);emit outputChanged();}
    QProcess m; bool m_running=false; QString m_output; QString m_status="Your tDE installation is ready.";
};
#include "main.moc"
int main(int argc,char **argv){QGuiApplication app(argc,argv);app.setApplicationName("techconfig");app.setOrganizationName("tDE");
qmlRegisterType<UpdateController>("TDE.Techconfig",1,0,"UpdateController");
#ifdef TDE_BLUR_ENABLED
TechBlurManager blurManager;
TechBlurCompositor blurCompositor;
#endif
QQmlApplicationEngine e;e.loadFromModule("TDE.Techconfig","TechconfigWindow");if(e.rootObjects().isEmpty())return 1;
#ifdef TDE_BLUR_ENABLED
if(auto *w=qobject_cast<QQuickWindow *>(e.rootObjects().constFirst()))
    applyPanelBlur(w,&blurManager,&blurCompositor,18);
#endif
return app.exec();}
