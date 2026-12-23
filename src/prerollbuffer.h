/***************************************************************************
 Copyright (C) 2011 - Olivier ROUITS <olivier.rouits@free.fr>

 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the
 Free Software Foundation, Inc.,
 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 ***************************************************************************/
/**
* @file prerollbuffer.h
* @brief Non real-time circular stereo history buffer for pre-roll recording
*/

#ifndef PREROLLBUFFER_H
#define PREROLLBUFFER_H

#include <cstddef>
#include <vector>

/**
* @class PreRollBuffer
* @brief Circular stereo buffer keeping the most recent frames for pre-roll.
*
* All methods are expected to be called from the Recorder thread only.
* Frames are stored interleaved as left/right float pairs.
*/
class PreRollBuffer
{
public:
    explicit PreRollBuffer(size_t maxFrames = 0);

    void setCapacity(size_t maxFrames);
    size_t capacityFrames() const { return frameCapacity; }
    void clear();

    void append(const float *interleavedStereo, size_t frames);
    size_t availableFrames() const { return storedFrames; }

    /// Copy up to frames starting at offset from the oldest stored frame.
    size_t copyChronological(float *dest, size_t offsetFrames, size_t frames) const;

private:
    std::vector<float> buffer;
    size_t frameCapacity;
    size_t writeFrame;
    size_t storedFrames;
};

#endif // PREROLLBUFFER_H
