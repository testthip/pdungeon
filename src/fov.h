// fov.h - field of view, port of mechanics/ShadowCaster.java
#ifndef FOV_H
#define FOV_H

namespace Fov {

enum { MAX_DISTANCE = 8 };

// losBlocking / fieldOfView: Level::LENGTH arrays (32 x 32)
void castShadow(int x, int y, const bool* losBlocking, bool* fieldOfView, int distance);

} // namespace Fov

#endif
