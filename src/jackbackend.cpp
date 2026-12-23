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
* @file jackbackend.cpp
* @brief Implementation of JackBackend class
*/

#include "jackbackend.h"
#include <QStringList>
#include <QtGlobal>

#define RCD_JK_INPUT_PORTNAME_1 "record_1"
#define RCD_JK_INPUT_PORTNAME_2 "record_2"

JackBackend::JackBackend(const QString &clientName)
    : clientName(clientName), client(nullptr), inputPort1(nullptr), inputPort2(nullptr),
      currentSampleRate(0), started(false), autoConnect(true), transportEnabled(true)
{
}

JackBackend::~JackBackend()
{
    stop();
}

bool JackBackend::start()
{
    if (started)
        return true;

    errorString.clear();
    jack_status_t status;
    client = jack_client_open(clientName.toLatin1().constData(),
                              jack_options_t(JackNullOption | JackUseExactName),
                              &status);
    if (client == nullptr) {
        errorString = QStringLiteral("cannot open JACK client (status 0x%1)")
                .arg(static_cast<unsigned int>(status), 0, 16);
        return false;
    }

    inputPort1 = jack_port_register(client, RCD_JK_INPUT_PORTNAME_1,
                                    JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput, 0);
    inputPort2 = jack_port_register(client, RCD_JK_INPUT_PORTNAME_2,
                                    JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput, 0);
    if (inputPort1 == nullptr || inputPort2 == nullptr) {
        errorString = QStringLiteral("cannot register JACK input ports");
        stop();
        return false;
    }

    jack_set_process_callback(client, processCallback, this);
    jack_set_sync_callback(client, syncCallback, this);
    jack_on_shutdown(client, shutdownCallbackStatic, this);
    jack_set_port_registration_callback(client, portRegistrationCallback, this);

    if (jack_activate(client) != 0) {
        errorString = QStringLiteral("cannot activate JACK client");
        stop();
        return false;
    }

    currentSampleRate = jack_get_sample_rate(client);
    portRegQueue.clear();
    started = true;

    applyConnection(0);
    applyConnection(1);
    return true;
}

void JackBackend::stop()
{
    if (client != nullptr) {
        if (started)
            jack_deactivate(client);
        jack_client_close(client);
    }
    client = nullptr;
    inputPort1 = nullptr;
    inputPort2 = nullptr;
    portRegQueue.clear();
    started = false;
}

int JackBackend::processCallback(jack_nframes_t nframes, void *arg)
{
    return static_cast<JackBackend *>(arg)->process(nframes);
}

int JackBackend::syncCallback(jack_transport_state_t state, jack_position_t *pos, void *arg)
{
    return static_cast<JackBackend *>(arg)->sync(state, pos);
}

void JackBackend::portRegistrationCallback(jack_port_id_t portId, int reg, void *arg)
{
    static_cast<JackBackend *>(arg)->portRegistration(portId, reg);
}

void JackBackend::shutdownCallbackStatic(void *arg)
{
    static_cast<JackBackend *>(arg)->shutdown();
}

int JackBackend::process(jack_nframes_t nframes)
{
    if (audioCallback) {
        const float *in1 = static_cast<const float *>(
                    jack_port_get_buffer(inputPort1, nframes));
        const float *in2 = static_cast<const float *>(
                    jack_port_get_buffer(inputPort2, nframes));
        if (in1 != nullptr && in2 != nullptr)
            audioCallback(in1, in2, nframes);
    }
    return 0;
}

int JackBackend::sync(jack_transport_state_t state, jack_position_t *pos)
{
    Q_UNUSED(pos);
    if (transportCallback)
        return transportCallback(state != JackTransportStopped) ? 1 : 0;
    return 0;
}

void JackBackend::portRegistration(jack_port_id_t portId, int reg)
{
    if (autoConnect && reg)
        portRegQueue.enqueue(portId);
}

void JackBackend::shutdown()
{
    if (shutdownCallback)
        shutdownCallback();
}

jack_port_t *JackBackend::inputPort(int channel) const
{
    return channel == 0 ? inputPort1 : inputPort2;
}

QString JackBackend::getConnection(int channel) const
{
    if (channel < 0 || channel > 1)
        return QString();

    if (!started || client == nullptr)
        return pendingConnections[channel];

    jack_port_t *port = inputPort(channel);
    if (port == nullptr)
        return pendingConnections[channel];

    QString result;
    const char **connections = jack_port_get_all_connections(client, port);
    if (connections != nullptr) {
        for (int i = 0; connections[i]; i++)
            result += QString(connections[i]) + ";";
        jack_free(connections);
    }
    return result;
}

void JackBackend::setConnection(int channel, const QString &connection)
{
    if (channel < 0 || channel > 1)
        return;

    pendingConnections[channel] = connection;
    if (started)
        applyConnection(channel);
}

void JackBackend::applyConnection(int channel)
{
    if (!started || client == nullptr)
        return;

    jack_port_t *port = inputPort(channel);
    if (port == nullptr)
        return;

    const QStringList strList = pendingConnections[channel].split(';', Qt::SkipEmptyParts);
    for (const QString &source : strList) {
        jack_connect(client, source.toLocal8Bit().constData(), jack_port_name(port));
    }
}

void JackBackend::processEvents()
{
    if (client == nullptr)
        return;

    while (!portRegQueue.isEmpty()) {
        jack_port_t *port = jack_port_by_id(client, portRegQueue.dequeue());
        if (port == nullptr)
            continue;
        if (jack_port_flags(port) & JackPortIsOutput) {
            const QString portName = jack_port_name(port);
            if (jack_port_connected(inputPort1) == 0)
                jack_connect(client, portName.toLatin1().constData(), jack_port_name(inputPort1));
            else if (jack_port_connected(inputPort2) == 0)
                jack_connect(client, portName.toLatin1().constData(), jack_port_name(inputPort2));
        }
    }
}
