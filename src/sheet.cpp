// sheet.cpp
#include "sheet.h"
#include <QImage>
#include <QPainter>

Sheet::Sheet() : fw(16), fh(16), sc(1), cols(1)
{
}

bool Sheet::load(const QString& path, int fw_, int fh_, int scale, const QRect& crop)
{
    QImage img(path);
    if (img.isNull())
        return false;
    if (!crop.isEmpty())
        img = img.copy(crop);
    img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);

    fw = fw_;
    fh = fh_;
    sc = scale < 1 ? 1 : scale;
    cols = img.width() / fw;
    if (cols < 1)
        cols = 1;

    if (sc > 1)
        img = img.scaled(img.width() * sc, img.height() * sc,
                         Qt::IgnoreAspectRatio, Qt::FastTransformation);
    pix = QPixmap::fromImage(img);
    return !pix.isNull();
}

QRect Sheet::frame(int index) const
{
    if (index < 0)
        index = 0;
    int cx = index % cols;
    int cy = index / cols;
    return QRect(cx * fw * sc, cy * fh * sc, fw * sc, fh * sc);
}

void Sheet::draw(QPainter& p, int x, int y, int index, bool flip) const
{
    QRect src = frame(index);
    if (!flip) {
        p.drawPixmap(x, y, pix, src.x(), src.y(), src.width(), src.height());
    } else {
        p.save();
        p.translate(x + src.width(), y);
        p.scale(-1.0, 1.0);
        p.drawPixmap(0, 0, pix, src.x(), src.y(), src.width(), src.height());
        p.restore();
    }
}

void AnimPlayer::update(float dt)
{
    if (!anim || done)
        return;
    t += dt;
    float len = anim->count / anim->fps;
    if (t >= len) {
        if (anim->loop) {
            while (t >= len)
                t -= len;
        } else {
            t = len;
            done = true;
        }
    }
}

int AnimPlayer::frame() const
{
    if (!anim || anim->count <= 0)
        return 0;
    int i = (int)(t * anim->fps);
    if (i >= anim->count)
        i = anim->count - 1;
    if (i < 0)
        i = 0;
    return anim->frames[i];
}
