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
* @file audiobackend.h
* @brief Abstract audio backend interface
*/

#ifndef AUDIOBACKEND_H
#define AUDIOBACKEND_H

#include <QString>
#include <cstdint>
#include <functional>

/**
* @class AudioBackend
* @brief Abstract interface between the Recorder and an audio server (JACK, PipeWire).
*/
class AudioBackend
{
public:
    using AudioCallback = std::function<void(const float *left, const float *right, uint32_t nframes)>;
    using TransportCallback = std::function<bool(bool running)>;
    using ShutdownCallback = std::function<void()>;

    virtual ~AudioBackend() = default;

    /// Short backend identifier ("jack" or "pipewire").
    virtual QString name() const = 0;

    /// Open and activate the connection to the audio server.
    virtual bool start() = 0;
    /// Close the connection to the audio server.
    virtual void stop() = 0;
    /// Sample rate negotiated with the audio server (valid after start()).
    virtual int sampleRate() const = 0;

    virtual void setAudioCallback(AudioCallback callback) = 0;
    virtual void setTransportCallback(TransportCallback callback) = 0;
    virtual void setShutdownCallback(ShutdownCallback callback) = 0;

    /// Get/set the connection string for a channel (0 = left, 1 = right).
    virtual QString getConnection(int channel) const = 0;
    virtual void setConnection(int channel, const QString &connection) = 0;

    virtual void setAutoConnect(bool enabled) = 0;
    virtual bool isAutoConnect() const = 0;
    virtual void setTransportEnabled(bool enabled) = 0;
    virtual bool isTransportEnabled() const = 0;
    /// Whether the backend supports transport synchronization.
    virtual bool isTransportFeature() const = 0;

    /// Process deferred events (called from the Recorder non-RT thread).
    virtual void processEvents() = 0;

    /// Last backend error message (may be empty).
    virtual QString lastError() const { return QString(); }
};

#endif // AUDIOBACKEND_H
