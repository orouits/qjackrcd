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
* @file audioringbuffer.h
* @brief Single producer / single consumer stereo audio ring buffer
*/

#ifndef AUDIORINGBUFFER_H
#define AUDIORINGBUFFER_H

#include <atomic>
#include <cstddef>
#include <vector>

/**
* @class AudioRingBuffer
* @brief Lock-free SPSC ring buffer used to transfer audio from the RT callback to the Recorder thread.
*/
class AudioRingBuffer
{
public:
    /// @param capacity number of float values (must be a power of two)
    explicit AudioRingBuffer(size_t capacity)
        : buffer(capacity), mask(capacity - 1), writePos(0), readPos(0)
    {
    }

    size_t readSpace() const
    {
        size_t w = writePos.load(std::memory_order_acquire);
        size_t r = readPos.load(std::memory_order_acquire);
        return w - r;
    }

    size_t writeSpace() const
    {
        return buffer.size() - readSpace();
    }

    bool writeStereo(const float *left, const float *right, size_t frames)
    {
        size_t count = frames * 2;
        if (count > writeSpace())
            return false;

        size_t w = writePos.load(std::memory_order_relaxed);
        for (size_t i = 0; i < frames; i++) {
            buffer[(w++) & mask] = left[i];
            buffer[(w++) & mask] = right[i];
        }
        writePos.store(w, std::memory_order_release);
        return true;
    }

    bool read(float *data, size_t count)
    {
        if (count > readSpace())
            return false;

        size_t r = readPos.load(std::memory_order_relaxed);
        for (size_t i = 0; i < count; i++)
            data[i] = buffer[(r++) & mask];
        readPos.store(r, std::memory_order_release);
        return true;
    }

private:
    std::vector<float> buffer;
    size_t mask;
    std::atomic<size_t> writePos;
    std::atomic<size_t> readPos;
};

#endif // AUDIORINGBUFFER_H
