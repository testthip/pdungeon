// DarkEyes - escape the dark maze with a dying torch while red eyes close in.
// Original game, no third-party code. Qt 5/6, touch: hold anywhere to walk toward the finger.
#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QImage>
#include <QMouseEvent>
#include <QTimerEvent>
#include <QElapsedTimer>
#include <QVector>
#include <QPointF>
#include <QRandomGenerator>
#include <QtMath>
#include <QFont>
#include <QSettings>
#include <QQueue>
#include <algorithm>

static const int T = 8;                 // tile size in low-res units
static const int VIEW_W = 104;          // low-res view width (pixels), height follows the screen

struct Eye { QPointF p; float phase; float blink; };
struct Oil { QPointF p; bool taken; };

class Game : public QWidget
{
public:
    Game() : state(0), level(1), best(0), touching(false), px(0), py(0),
             oil(100), distT(0), flicker(0), time(0), msgT(0)
    {
        setAttribute(Qt::WA_AcceptTouchEvents, false);
        QSettings s("testthip", "darkeyes");
        best = s.value("best", 0).toInt();
        clock.start();
        startTimer(33);
    }

protected:
    // ---------------- world
    int mw, mh;                         // maze size in tiles (odd)
    QVector<char> wall;                 // 1 = wall
    QVector<int> dist;                  // BFS distance from the player's tile
    QVector<Eye> eyes;
    QVector<Oil> oils;
    QPointF exitP;
    int state;                          // 0 title, 1 playing, 2 dead, 3 level cleared
    int level, best;
    bool touching;
    QPoint touchPos;
    float px, py;
    float oil;
    float distT, flicker, time, msgT;
    QString msg;
    QElapsedTimer clock;
    int lastMs = 0;

    bool isWall(int tx, int ty) const
    {
        if (tx < 0 || ty < 0 || tx >= mw || ty >= mh) return true;
        return wall[tx + ty * mw] != 0;
    }
    static int rnd(int n) { return (int)QRandomGenerator::global()->bounded(n); }
    static float rndf() { return (float)QRandomGenerator::global()->generateDouble(); }

    void buildLevel()
    {
        int n = 11 + level * 2;
        if (n > 39) n = 39;
        mw = mh = n | 1;
        wall.fill(1, mw * mh);
        // depth-first maze carving
        QVector<QPoint> st;
        wall[1 + 1 * mw] = 0;
        st.push_back(QPoint(1, 1));
        const int dx[4] = { 2, -2, 0, 0 }, dy[4] = { 0, 0, 2, -2 };
        while (!st.isEmpty()) {
            QPoint c = st.last();
            int order[4] = { 0, 1, 2, 3 };
            for (int i = 3; i > 0; i--) std::swap(order[i], order[rnd(i + 1)]);
            bool moved = false;
            for (int k = 0; k < 4 && !moved; k++) {
                int d = order[k];
                int nx = c.x() + dx[d], ny = c.y() + dy[d];
                if (nx < 1 || ny < 1 || nx >= mw - 1 || ny >= mh - 1 || !wall[nx + ny * mw]) continue;
                wall[nx + ny * mw] = 0;
                wall[(c.x() + dx[d] / 2) + (c.y() + dy[d] / 2) * mw] = 0;
                st.push_back(QPoint(nx, ny));
                moved = true;
            }
            if (!moved) st.pop_back();
        }
        // a few loops so the maze is less of a tree
        for (int i = 0; i < mw * mh / 30; i++) {
            int x = 2 + rnd(mw - 4), y = 2 + rnd(mh - 4);
            if (wall[x + y * mw] && ((!wall[x - 1 + y * mw] && !wall[x + 1 + y * mw]) || (!wall[x + (y - 1) * mw] && !wall[x + (y + 1) * mw])))
                wall[x + y * mw] = 0;
        }
        px = 1 * T + T / 2; py = 1 * T + T / 2;
        exitP = QPointF((mw - 2) * T + T / 2, (mh - 2) * T + T / 2);
        // oil and eyes on random floor tiles, away from the start
        oils.clear(); eyes.clear();
        int tries = 0;
        int nOil = 3 + level, nEye = 2 + level;
        while ((oils.size() < nOil || eyes.size() < nEye) && tries++ < 4000) {
            int x = 1 + rnd(mw - 2), y = 1 + rnd(mh - 2);
            if (wall[x + y * mw]) continue;
            if (qAbs(x - 1) + qAbs(y - 1) < 8) continue;
            QPointF p(x * T + T / 2, y * T + T / 2);
            if (oils.size() < nOil && (tries & 1)) { Oil o; o.p = p; o.taken = false; oils.push_back(o); }
            else if (eyes.size() < nEye) { Eye e; e.p = p; e.phase = rndf() * 6.28f; e.blink = 2 + rndf() * 4; eyes.push_back(e); }
        }
        dist.fill(-1, mw * mh);
        distT = 0;
        oil = qMin(100.0f, oil + 35.0f);
        if (level == 1) oil = 100;
    }

    void bfs()
    {
        dist.fill(-1, mw * mh);
        int sx = (int)(px / T), sy = (int)(py / T);
        QQueue<int> q;
        dist[sx + sy * mw] = 0;
        q.enqueue(sx + sy * mw);
        while (!q.isEmpty()) {
            int c = q.dequeue();
            int x = c % mw, y = c / mw;
            const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            for (int d = 0; d < 4; d++) {
                int nx = x + dx[d], ny = y + dy[d];
                if (isWall(nx, ny) || dist[nx + ny * mw] >= 0) continue;
                dist[nx + ny * mw] = dist[c] + 1;
                q.enqueue(nx + ny * mw);
            }
        }
    }

    float lightRadius() const
    {
        if (oil <= 0) return 6.0f;
        float f = 1.0f + 0.04f * qSin(time * 17.0f) + 0.03f * flicker;
        return (14.0f + oil * 0.34f) * f;
    }

    bool blocked(float x, float y) const
    {
        const float r = 2.4f;
        return isWall((int)((x - r) / T), (int)((y - r) / T)) || isWall((int)((x + r) / T), (int)((y - r) / T))
            || isWall((int)((x - r) / T), (int)((y + r) / T)) || isWall((int)((x + r) / T), (int)((y + r) / T));
    }

    void step(float dt)
    {
        time += dt;
        flicker = rndf() * 2 - 1;
        if (msgT > 0) msgT -= dt;
        if (state != 1) return;

        // walk toward the finger
        if (touching) {
            QPointF d(touchPos.x() - width() / 2.0, touchPos.y() - height() / 2.0);
            float len = (float)qSqrt(d.x() * d.x() + d.y() * d.y());
            if (len > 8.0f) {
                float sp = 30.0f * dt;
                float vx = (float)(d.x() / len) * sp, vy = (float)(d.y() / len) * sp;
                if (!blocked(px + vx, py)) px += vx;
                if (!blocked(px, py + vy)) py += vy;
            }
        }
        oil -= (touching ? 2.6f : 1.6f) * dt;
        if (oil < 0) oil = 0;

        for (int i = 0; i < oils.size(); i++) {
            if (oils[i].taken) continue;
            float dx = oils[i].p.x() - px, dy = oils[i].p.y() - py;
            if (dx * dx + dy * dy < 16) { oils[i].taken = true; oil = qMin(100.0f, oil + 30.0f); say(QString::fromUtf8("เติมน้ำมัน")); }
        }
        float ex = (float)exitP.x() - px, ey = (float)exitP.y() - py;
        if (ex * ex + ey * ey < 20) {
            state = 3; msgT = 1.2f;
            return;
        }

        distT -= dt;
        if (distT <= 0) { bfs(); distT = 0.25f; }
        float R = lightRadius();
        float base = 9.0f + level * 1.4f;
        for (int i = 0; i < eyes.size(); i++) {
            Eye &e = eyes[i];
            float dx = (float)e.p.x() - px, dy = (float)e.p.y() - py;
            float d2 = dx * dx + dy * dy;
            float sp = base;
            if (oil > 0 && d2 < R * R * 0.8f) sp *= 0.12f;        // the light holds them back
            int tx = (int)(e.p.x() / T), ty = (int)(e.p.y() / T);
            int best_ = dist[tx + ty * mw] < 0 ? 1 << 30 : dist[tx + ty * mw];
            QPointF target = e.p;
            const int ddx[4] = { 1, -1, 0, 0 }, ddy[4] = { 0, 0, 1, -1 };
            for (int d = 0; d < 4; d++) {
                int nx = tx + ddx[d], ny = ty + ddy[d];
                if (isWall(nx, ny)) continue;
                int dd = dist[nx + ny * mw];
                if (dd >= 0 && dd < best_) { best_ = dd; target = QPointF(nx * T + T / 2, ny * T + T / 2); }
            }
            if (best_ == 0 || d2 < 100) target = QPointF(px, py);
            QPointF dv = target - e.p;
            float l = (float)qSqrt(dv.x() * dv.x() + dv.y() * dv.y());
            if (l > 0.1f) e.p += dv / l * (sp * dt);
            if (d2 < 3.6f * 3.6f) die();
        }
    }

    void say(const QString& s) { msg = s; msgT = 1.0f; }

    void die()
    {
        state = 2;
        if (level > best) {
            best = level;
            QSettings s("testthip", "darkeyes");
            s.setValue("best", best);
        }
    }

    void timerEvent(QTimerEvent*)
    {
        int now = clock.elapsed();
        float dt = (now - lastMs) / 1000.0f;
        lastMs = now;
        if (dt > 0.08f) dt = 0.08f;
        step(dt);
        update();
    }

    // ---------------- input
    void mousePressEvent(QMouseEvent* e)
    {
        if (state == 0 || state == 2) {
            if (state == 2) { level = 1; }
            oil = 100;
            buildLevel();
            state = 1;
            touching = false;
            return;
        }
        if (state == 3) {
            level++;
            buildLevel();
            state = 1;
            return;
        }
        touching = true;
        touchPos = e->pos();
    }
    void mouseMoveEvent(QMouseEvent* e) { if (touching) touchPos = e->pos(); }
    void mouseReleaseEvent(QMouseEvent*) { touching = false; }

    // ---------------- drawing
    void paintEvent(QPaintEvent*)
    {
        QPainter p(this);
        p.fillRect(rect(), Qt::black);
        const int W = width(), H = height();
        if (W < 2 || H < 2) return;
        int scale = qMax(1, W / VIEW_W);
        int vw = (W + scale - 1) / scale, vh = (H + scale - 1) / scale;
        QImage img(vw, vh, QImage::Format_RGB32);
        img.fill(0);

        if (state != 0) {
            float cx = px - vw / 2.0f, cy = py - vh / 2.0f;
            float R = lightRadius();
            // tiles
            int x0 = qMax(0, (int)(cx / T) - 1), x1 = qMin(mw - 1, (int)((cx + vw) / T) + 1);
            int y0 = qMax(0, (int)(cy / T) - 1), y1 = qMin(mh - 1, (int)((cy + vh) / T) + 1);
            for (int y = 0; y < vh; y++) {
                QRgb* line = (QRgb*)img.scanLine(y);
                for (int x = 0; x < vw; x++) {
                    float wx = x + cx, wy = y + cy;
                    float dx = wx - px, dy = wy - py;
                    float d = (float)qSqrt(dx * dx + dy * dy);
                    if (d > R) continue;
                    float lit = 1.0f - d / R;
                    lit = lit * lit * (3 - 2 * lit);              // smooth falloff
                    bool w = isWall((int)qFloor(wx / T), (int)qFloor(wy / T));
                    float r, g, b;
                    if (w) {
                        bool edge = !isWall((int)qFloor(wx / T), (int)qFloor((wy + 3) / T)) ;
                        r = edge ? 150 : 90; g = edge ? 110 : 70; b = edge ? 80 : 60;
                    } else {
                        bool chk = (((int)qFloor(wx / 2)) + ((int)qFloor(wy / 2))) & 1;
                        r = chk ? 62 : 54; g = chk ? 50 : 44; b = chk ? 40 : 36;
                    }
                    float warm = lit;
                    line[x] = qRgb((int)qMin(255.0f, r * warm * 1.25f), (int)(g * warm), (int)(b * warm * 0.8f));
                }
            }
            (void)x0; (void)x1; (void)y0; (void)y1;
            QPainter ip(&img);
            ip.setPen(Qt::NoPen);
            // exit door (a faint green glow so it can be found)
            {
                float dx = (float)exitP.x() - px, dy = (float)exitP.y() - py;
                bool near = dx * dx + dy * dy < R * R * 1.2f;
                ip.setBrush(near ? QColor(60, 200, 90) : QColor(20, 70, 30));
                ip.drawRect(QRectF(exitP.x() - cx - 3, exitP.y() - cy - 3, 6, 6));
            }
            for (int i = 0; i < oils.size(); i++) {
                if (oils[i].taken) continue;
                float dx = (float)oils[i].p.x() - px, dy = (float)oils[i].p.y() - py;
                bool visible = dx * dx + dy * dy < R * R;
                if (!visible) continue;
                ip.setBrush(QColor(240, 190, 60));
                ip.drawRect(QRectF(oils[i].p.x() - cx - 1.5, oils[i].p.y() - cy - 2, 3, 4));
            }
            // eyes: always visible as two red dots, darkness doesn't hide them
            for (int i = 0; i < eyes.size(); i++) {
                const Eye& e = eyes[i];
                float ex = (float)e.p.x() - cx, ey = (float)e.p.y() - cy;
                float dx = (float)e.p.x() - px, dy = (float)e.p.y() - py;
                bool inLight = dx * dx + dy * dy < R * R * 0.9f;
                bool closed = qSin(time * 1.3f + e.phase) > 0.97f;
                if (inLight) { ip.setBrush(QColor(8, 6, 6)); ip.drawRect(QRectF(ex - 3, ey - 3, 6, 6)); }
                if (!closed) {
                    ip.setBrush(QColor(inLight ? 255 : 220, 30, 25));
                    ip.drawRect(QRectF(ex - 2.5, ey - 1, 1.5, 1.5));
                    ip.drawRect(QRectF(ex + 1, ey - 1, 1.5, 1.5));
                }
            }
            // player
            ip.setBrush(QColor(230, 200, 160));
            ip.drawRect(QRectF(vw / 2.0 - 1.5, vh / 2.0 - 2.5, 3, 5));
            ip.setBrush(QColor(255, 180, 60));
            ip.drawRect(QRectF(vw / 2.0 + 1.5, vh / 2.0 - 3.5, 1, 2));
            ip.end();
        }
        p.drawImage(QRect(0, 0, vw * scale, vh * scale), img);

        // HUD
        QFont f = font(); f.setBold(true);
        f.setPixelSize(qMax(14, H / 40));
        p.setFont(f);
        if (state != 0) {
            int bw = W / 3, bh = qMax(8, H / 90);
            p.fillRect(12, 12, bw, bh, QColor(50, 30, 10));
            p.fillRect(12, 12, (int)(bw * oil / 100.0f), bh, oil > 25 ? QColor(240, 170, 40) : QColor(220, 60, 30));
            p.setPen(QColor(230, 220, 190));
            p.drawText(QRect(12, 12 + bh + 4, W - 24, 30), Qt::AlignLeft, QString::fromUtf8("ชั้น %1 · ดีที่สุด %2").arg(level).arg(best));
        }
        QFont big = f; big.setPixelSize(qMax(22, H / 22));
        p.setFont(big);
        if (state == 0) {
            p.setPen(QColor(235, 40, 35));
            p.drawText(rect().adjusted(0, -H / 6, 0, 0), Qt::AlignCenter, QString::fromUtf8("ตาแดงในความมืด"));
            p.setFont(f);
            p.setPen(QColor(200, 190, 170));
            p.drawText(rect().adjusted(20, H / 8, -20, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       QString::fromUtf8("แตะค้างเพื่อเดินไปทางนิ้ว\nเก็บน้ำมันตะเกียงสีเหลือง\nหนีตาแดงไปให้ถึงประตูสีเขียว\n\nแตะเพื่อเริ่ม"));
        } else if (state == 2) {
            p.fillRect(rect(), QColor(0, 0, 0, 170));
            p.setPen(QColor(235, 40, 35));
            p.drawText(rect().adjusted(0, -H / 12, 0, 0), Qt::AlignCenter, QString::fromUtf8("ถูกจับได้"));
            p.setFont(f);
            p.setPen(QColor(220, 210, 190));
            p.drawText(rect().adjusted(0, H / 10, 0, 0), Qt::AlignCenter, QString::fromUtf8("มาถึงชั้น %1 · แตะเพื่อเริ่มใหม่").arg(level));
        } else if (state == 3) {
            p.fillRect(rect(), QColor(0, 0, 0, 140));
            p.setPen(QColor(120, 230, 140));
            p.drawText(rect().adjusted(0, -H / 12, 0, 0), Qt::AlignCenter, QString::fromUtf8("หนีรอดชั้น %1").arg(level));
            p.setFont(f);
            p.setPen(QColor(220, 210, 190));
            p.drawText(rect().adjusted(0, H / 10, 0, 0), Qt::AlignCenter, QString::fromUtf8("แตะเพื่อลงชั้นต่อไป"));
        } else if (msgT > 0) {
            p.setPen(QColor(255, 220, 120));
            p.drawText(QRect(0, H * 3 / 4, W, 40), Qt::AlignCenter, msg);
        }
    }
};

int main(int argc, char** argv)
{
    QApplication a(argc, argv);
    Game g;
#if defined(Q_OS_ANDROID)
    g.showFullScreen();
#else
    g.resize(390, 800);
    g.show();
#endif
    return a.exec();
}
