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
* @file pipewirebackend.h
* @brief PipeWire native implementation of AudioBackend
*/

#ifndef PIPEWIREBACKEND_H
#define PIPEWIREBACKEND_H

#include "audiobackend.h"
#include <pipewire/pipewire.h>
#include <atomic>
#include <condition_variable>
#include <mutex>

class PipeWireBackend : public AudioBackend
{
public:
    explicit PipeWireBackend(const QString &clientName);
    ~PipeWireBackend() override;

    QString name() const override { return QStringLiteral("pipewire"); }
    bool start() override;
    void stop() override;
    int sampleRate() const override;

    void setAudioCallback(AudioCallback callback) override { audioCallback = std::move(callback); }
    void setTransportCallback(TransportCallback callback) override { transportCallback = std::move(callback); }
    void setShutdownCallback(ShutdownCallback callback) override { shutdownCallback = std::move(callback); }

    QString getConnection(int channel) const override;
    void setConnection(int channel, const QString &connection) override;

    void setAutoConnect(bool enabled) override { autoConnect = enabled; }
    bool isAutoConnect() const override { return autoConnect; }
    void setTransportEnabled(bool) override {}
    bool isTransportEnabled() const override { return false; }
    bool isTransportFeature() const override { return false; }

    void processEvents() override {}
    QString lastError() const override;

private:
    static void onStateChanged(void *data, pw_stream_state oldState, pw_stream_state state, const char *error);
    static void onParamChanged(void *data, uint32_t id, const struct spa_pod *param);
    static void onProcess(void *data);

    void stateChanged(pw_stream_state oldState, pw_stream_state state, const char *error);
    void paramChanged(uint32_t id, const struct spa_pod *param);
    void process();
    void setError(const QString &message);
    void cleanup();

    QString clientName;
    QString errorString;
    QString pendingConnections[2];

    pw_thread_loop *threadLoop;
    pw_context *context;
    pw_core *core;
    pw_stream *stream;
    struct spa_hook streamListener = {};
    bool loopStarted;

    std::atomic<uint32_t> negotiatedSampleRate;
    std::atomic<uint32_t> negotiatedChannels;
    std::atomic<bool> failed;
    mutable std::mutex stateMutex;
    std::condition_variable stateCv;
    std::atomic<bool> started;
    bool initialized;

    bool autoConnect;

    AudioCallback audioCallback;
    TransportCallback transportCallback;
    ShutdownCallback shutdownCallback;
};

#endif // PIPEWIREBACKEND_H
