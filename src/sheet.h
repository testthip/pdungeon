// sheet.h - sprite sheets (pre-scaled with nearest-neighbour) and simple animations
#ifndef SHEET_H
#define SHEET_H

#include <QPixmap>
#include <QtCore/QRect>
#include <QtCore/QString>

class QPainter;

// One sprite sheet cut into equal frames of fw x fh (original pixels).
// The pixmap is scaled up by 'scale' once at load time, so drawing is 1:1
// (no smoothing, works the same on raster and OpenVG graphics systems).
class Sheet
{
public:
    Sheet();
    // crop: part of the image to use (empty = whole image), in original pixels
    bool load(const QString& path, int fw, int fh, int scale, const QRect& crop = QRect());

    bool isNull() const { return pix.isNull(); }
    int frameW() const { return fw * sc; }   // on-screen size
    int frameH() const { return fh * sc; }
    QRect frame(int index) const;            // source rect inside pix

    // draw frame at screen x,y (top-left). flip = mirror horizontally
    void draw(QPainter& p, int x, int y, int index, bool flip = false) const;

    QPixmap pix;
private:
    int fw, fh, sc, cols;
};

// Animation = list of frame indexes played at fps
struct Anim
{
    const int* frames;
    int count;
    float fps;
    bool loop;
};

class AnimPlayer
{
public:
    AnimPlayer() : anim(0), t(0.0f), done(false) {}
    void play(const Anim* a) { if (a != anim) { anim = a; t = 0.0f; done = false; } }
    void restart(const Anim* a) { anim = a; t = 0.0f; done = false; }
    void update(float dt);
    int frame() const;
    bool finished() const { return done; }
    const Anim* current() const { return anim; }
private:
    const Anim* anim;
    float t;
    bool done;
};

#endif
