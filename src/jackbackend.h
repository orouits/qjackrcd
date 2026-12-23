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
* @file jackbackend.h
* @brief JACK implementation of AudioBackend
*/

#ifndef JACKBACKEND_H
#define JACKBACKEND_H

#include "audiobackend.h"
#include <jack/jack.h>
#include <QQueue>
#include <utility>

class JackBackend : public AudioBackend
{
public:
    explicit JackBackend(const QString &clientName);
    ~JackBackend() override;

    QString name() const override { return "jack"; }
    bool start() override;
    void stop() override;
    int sampleRate() const override { return currentSampleRate; }

    void setAudioCallback(AudioCallback callback) override { audioCallback = std::move(callback); }
    void setTransportCallback(TransportCallback callback) override { transportCallback = std::move(callback); }
    void setShutdownCallback(ShutdownCallback callback) override { shutdownCallback = std::move(callback); }

    QString getConnection(int channel) const override;
    void setConnection(int channel, const QString &connection) override;

    void setAutoConnect(bool enabled) override { autoConnect = enabled; }
    bool isAutoConnect() const override { return autoConnect; }
    void setTransportEnabled(bool enabled) override { transportEnabled = enabled; }
    bool isTransportEnabled() const override { return transportEnabled; }
    bool isTransportFeature() const override { return true; }

    void processEvents() override;
    QString lastError() const override { return errorString; }

private:
    static int processCallback(jack_nframes_t nframes, void *arg);
    static int syncCallback(jack_transport_state_t state, jack_position_t *pos, void *arg);
    static void portRegistrationCallback(jack_port_id_t portId, int reg, void *arg);
    static void shutdownCallbackStatic(void *arg);

    int process(jack_nframes_t nframes);
    int sync(jack_transport_state_t state, jack_position_t *pos);
    void portRegistration(jack_port_id_t portId, int reg);
    void shutdown();

    jack_port_t *inputPort(int channel) const;
    void applyConnection(int channel);

    QString clientName;
    QString errorString;
    jack_client_t *client;
    jack_port_t *inputPort1;
    jack_port_t *inputPort2;
    QQueue<jack_port_id_t> portRegQueue;
    QString pendingConnections[2];

    int currentSampleRate;
    bool started;
    bool autoConnect;
    bool transportEnabled;

    AudioCallback audioCallback;
    TransportCallback transportCallback;
    ShutdownCallback shutdownCallback;
};

#endif // JACKBACKEND_H
