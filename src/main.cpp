// PDungeon - Pixel Dungeon for Nokia N8 (Qt 4.7.4, Symbian Anna)
// Based on Pixel Dungeon by Oleg Dolya (watabou), GPLv3.
#include <QApplication>
#include <QtCore/QDateTime>
#ifdef Q_OS_SYMBIAN
#include <QtGui/QDesktopWidget>
#endif
#include "gameview.h"
#include "rng.h"

Q_DECL_EXPORT int main(int argc, char* argv[])
{
#ifdef Q_OS_ANDROID
    Q_INIT_RESOURCE(pdungeon);
#endif
    QApplication app(argc, argv);
    QDateTime now = QDateTime::currentDateTime();
    Random::seed((unsigned int)
#if QT_VERSION >= 0x050800
        now.toSecsSinceEpoch()
#else
        now.toTime_t()
#endif
        * 1000u + (unsigned int)now.time().msec());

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
