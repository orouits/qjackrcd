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
* @file prerollbuffer.cpp
* @brief Implementation of PreRollBuffer class
*/

#include "prerollbuffer.h"
#include <algorithm>

PreRollBuffer::PreRollBuffer(size_t maxFrames)
    : frameCapacity(0), writeFrame(0), storedFrames(0)
{
    setCapacity(maxFrames);
}

void PreRollBuffer::setCapacity(size_t maxFrames)
{
    if (maxFrames == frameCapacity)
        return;

    frameCapacity = maxFrames;
    buffer.assign(frameCapacity * 2, 0.0f);
    writeFrame = 0;
    storedFrames = 0;
}

void PreRollBuffer::clear()
{
    writeFrame = 0;
    storedFrames = 0;
}

void PreRollBuffer::append(const float *interleavedStereo, size_t frames)
{
    if (interleavedStereo == nullptr || frames == 0 || frameCapacity == 0)
        return;

    if (frames >= frameCapacity) {
        const float *src = interleavedStereo + (frames - frameCapacity) * 2;
        std::copy(src, src + frameCapacity * 2, buffer.begin());
        writeFrame = 0;
        storedFrames = frameCapacity;
        return;
    }

    for (size_t i = 0; i < frames; i++) {
        const size_t index = writeFrame * 2;
        buffer[index] = interleavedStereo[i * 2];
        buffer[index + 1] = interleavedStereo[i * 2 + 1];
        writeFrame++;
        if (writeFrame == frameCapacity)
            writeFrame = 0;
    }

    storedFrames += frames;
    if (storedFrames > frameCapacity)
        storedFrames = frameCapacity;
}

size_t PreRollBuffer::copyChronological(float *dest, size_t offsetFrames, size_t frames) const
{
    if (dest == nullptr || frameCapacity == 0 || offsetFrames >= storedFrames)
        return 0;

    const size_t available = storedFrames - offsetFrames;
    const size_t count = std::min(frames, available);
    const size_t oldest = (writeFrame + frameCapacity - storedFrames) % frameCapacity;
    const size_t start = (oldest + offsetFrames) % frameCapacity;

    for (size_t i = 0; i < count; i++) {
        const size_t index = ((start + i) % frameCapacity) * 2;
        dest[i * 2] = buffer[index];
        dest[i * 2 + 1] = buffer[index + 1];
    }
    return count;
}
