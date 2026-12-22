// PDungeon - Pixel Dungeon for Nokia N8 (Qt 4.7.4, Symbian Anna)
// Based on Pixel Dungeon by Oleg Dolya (watabou), GPLv3.
#include <QApplication>
#include <QtCore/QDateTime>
#ifdef Q_OS_SYMBIAN
#include <QtGui/QDesktopWidget>
#endif
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#include <QtCore/qnativeinterface.h>
#include <functional>
#endif
#include "gameview.h"
#include "rng.h"

Q_DECL_EXPORT int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QDateTime now = QDateTime::currentDateTime();
    Random::seed((unsigned int)
#if QT_VERSION >= 0x050800
        now.toSecsSinceEpoch()
#else
        now.toTime_t()
#endif
        * 1000u + (unsigned int)now.time().msec());

#ifdef Q_OS_ANDROID
    // M7b: allow both portrait and landscape. (The old UI is only tidy in landscape; M7c rebuilds it responsive.)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([]() {
        QJniObject act = QNativeInterface::QAndroidApplication::context();
        if (act.isValid())
            act.callMethod<void>("setRequestedOrientation", "(I)V", 10);  // SCREEN_ORIENTATION_FULL_SENSOR (portrait + landscape)
    });
#endif
    GameView view;
    view.setWindowTitle("PDungeon");
#ifdef Q_OS_SYMBIAN
    // (QDesktopWidget is only needed on Symbian / Qt4)
    view.setAttribute(Qt::WA_LockLandscapeOrientation, true);
    view.setGeometry(QApplication::desktop()->screenGeometry());
    view.showFullScreen();
#else
    view.resize(640, 360);
    view.show();
#endif
    return app.exec();
}
