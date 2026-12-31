#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <qqml.h>
#include <QProcess>
#include <QObject>
#include <QStringList>
#include <QQuickWindow>
#include "TAppWindow.h"
class UpdateController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString output READ output NOTIFY outputChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(int exitCode READ exitCode NOTIFY exitCodeChanged)
public:
    explicit UpdateController(QObject *p=nullptr):QObject(p) {
        connect(&m, &QProcess::readyReadStandardOutput, this,[this]{append(QString::fromLocal8Bit(m.readAllStandardOutput()));});
        connect(&m, &QProcess::readyReadStandardError, this,[this]{append(QString::fromLocal8Bit(m.readAllStandardError()));});
        connect(&m,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int code,QProcess::ExitStatus){
            m_running=false; m_exitCode=code; emit runningChanged(); emit exitCodeChanged();
            m_status=code==0?"Command completed successfully.":"Command failed (exit code "+QString::number(code)+"). See output for details.";
            emit statusChanged();
        });
        connect(&m,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){
            m_running=false; m_exitCode=-1; emit runningChanged(); emit exitCodeChanged();
            m_status="Could not start the command: "+m.errorString(); emit statusChanged();
        });
    }
    bool running()const{return m_running;}
    QString output()const{return m_output;}
    QString status()const{return m_status;}
    int exitCode()const{return m_exitCode;}
    Q_INVOKABLE void runCommand(const QStringList &arguments) {
        if(m_running || arguments.isEmpty()) return;
        QStringList args=arguments;
        QString program="techconfig";
        if(args.first()=="update" || args.first()=="reinstall") {
            program="pkexec";
            args.prepend("techconfig");
        }
        execute(program,args,program=="pkexec"?"Requesting administrator authorization...":"Running: techconfig "+arguments.join(" "));
    }
    Q_INVOKABLE void startUpdate(const QString &source,const QString &component="techDE") {
        QStringList args{"update",component};
        if(source=="apt") args<<"-a"<<"official";
        else if(source=="dnf") args<<"-d"<<"official";
        else args<<"-g"<<"official";
        runCommand(args);
    }
    Q_INVOKABLE void clearOutput() { m_output.clear(); emit outputChanged(); }
signals:
    void runningChanged();
    void outputChanged();
    void statusChanged();
    void exitCodeChanged();
private:
    void execute(const QString &program,const QStringList &args,const QString &message) {
        m_output.clear(); emit outputChanged(); m_status=message; emit statusChanged();
        m_exitCode=-1; emit exitCodeChanged(); m_running=true; emit runningChanged();
        m.start(program,args);
    }
    void append(const QString &s) {
        m_output+=s;
        if(m_output.size()>50000) m_output=m_output.right(50000);
        emit outputChanged();
    }
    QProcess m; bool m_running=false; int m_exitCode=-1;
    QString m_output; QString m_status="Your tDE installation is ready.";
};
#include "main.moc"
int main(int argc,char **argv){QGuiApplication app(argc,argv);app.setApplicationName("techconfig");app.setOrganizationName("tDE");
qmlRegisterType<UpdateController>("TDE.Techconfig",1,0,"UpdateController");
#ifdef TDE_BLUR_ENABLED
TechBlurManager blurManager;
TechBlurCompositor blurCompositor;
#endif
QQmlApplicationEngine e;e.loadFromModule("TDE.Techconfig","TechconfigWindow");if(e.rootObjects().isEmpty())return 1;
if(auto *w=qobject_cast<QQuickWindow *>(e.rootObjects().constFirst())) {
#ifdef TDE_BLUR_ENABLED
    configureTAppWindow(w,&blurManager,&blurCompositor,18);
#else
    configureTAppWindow(w,18);
#endif
}
return app.exec();}
