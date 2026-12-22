// pathfinder.h - breadth-first distance map over the 32 x 32 grid (8 directions)
#ifndef PATHFINDER_H
#define PATHFINDER_H

namespace PathFinder {

// Next cell to step on when walking from 'from' to 'to' through cells where
// allowed[cell] is true ('to' itself is always allowed). -1 = no way.
int getStep(int from, int to, const bool* allowed);

} // namespace PathFinder

#endif
