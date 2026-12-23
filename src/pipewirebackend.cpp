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
* @file pipewirebackend.cpp
* @brief Implementation of PipeWireBackend class
*/

#include "pipewirebackend.h"
#include <spa/param/audio/raw-utils.h>
#include <spa/param/buffers.h>
#include <QByteArray>
#include <chrono>

#define RCD_PW_CHUNK_FRAMES 1024
#define RCD_PW_DEFAULT_RATE 48000

PipeWireBackend::PipeWireBackend(const QString &clientName)
    : clientName(clientName), threadLoop(nullptr), context(nullptr), core(nullptr), stream(nullptr),
      loopStarted(false), negotiatedSampleRate(0), negotiatedChannels(0), failed(false),
      started(false), initialized(false), autoConnect(true)
{
}

PipeWireBackend::~PipeWireBackend()
{
    stop();
}

bool PipeWireBackend::start()
{
    if (started.load())
        return true;

    failed.store(false);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        errorString.clear();
    }
    negotiatedSampleRate.store(0);
    negotiatedChannels.store(0);

    if (!initialized) {
        pw_init(nullptr, nullptr);
        initialized = true;
    }

    threadLoop = pw_thread_loop_new("qjackrcd", nullptr);
    if (threadLoop == nullptr) {
        setError(QStringLiteral("failed to create PipeWire thread loop"));
        cleanup();
        return false;
    }

    context = pw_context_new(pw_thread_loop_get_loop(threadLoop), nullptr, 0);
    if (context == nullptr) {
        setError(QStringLiteral("failed to create PipeWire context"));
        cleanup();
        return false;
    }

    if (pw_thread_loop_start(threadLoop) < 0) {
        setError(QStringLiteral("failed to start PipeWire thread loop"));
        cleanup();
        return false;
    }
    loopStarted = true;

    pw_thread_loop_lock(threadLoop);

    core = pw_context_connect(context, nullptr, 0);
    if (core == nullptr) {
        pw_thread_loop_unlock(threadLoop);
        setError(QStringLiteral("failed to connect to PipeWire server"));
        cleanup();
        return false;
    }

    const QByteArray appName = clientName.toUtf8();
    const QByteArray nodeName = clientName.toLower().toUtf8();
    pw_properties *props = pw_properties_new(
                PW_KEY_MEDIA_TYPE, "Audio",
                PW_KEY_MEDIA_CATEGORY, "Capture",
                PW_KEY_MEDIA_ROLE, "Music",
                PW_KEY_APP_NAME, appName.constData(),
                PW_KEY_NODE_NAME, nodeName.constData(),
                NULL);
    if (props == nullptr) {
        pw_thread_loop_unlock(threadLoop);
        setError(QStringLiteral("failed to create PipeWire stream properties"));
        cleanup();
        return false;
    }

    stream = pw_stream_new(core, nodeName.constData(), props);
    if (stream == nullptr) {
        pw_thread_loop_unlock(threadLoop);
        setError(QStringLiteral("failed to create PipeWire stream"));
        cleanup();
        return false;
    }

    static const struct pw_stream_events events = [] {
        struct pw_stream_events e = {};
        e.version = PW_VERSION_STREAM_EVENTS;
        e.state_changed = &PipeWireBackend::onStateChanged;
        e.param_changed = &PipeWireBackend::onParamChanged;
        e.process = &PipeWireBackend::onProcess;
        return e;
    }();
    pw_stream_add_listener(stream, &streamListener, &events, this);

    uint8_t buffer[1024];
    struct spa_pod_builder builder;
    spa_pod_builder_init(&builder, buffer, sizeof(buffer));

    struct spa_audio_info_raw info = {};
    info.format = SPA_AUDIO_FORMAT_F32;
    info.rate = 0; // follow graph sample rate
    info.channels = 2;
    info.position[0] = SPA_AUDIO_CHANNEL_FL;
    info.position[1] = SPA_AUDIO_CHANNEL_FR;

    const struct spa_pod *params[1];
    params[0] = spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &info);
    if (params[0] == nullptr) {
        pw_thread_loop_unlock(threadLoop);
        setError(QStringLiteral("failed to build PipeWire audio format"));
        cleanup();
        return false;
    }

    enum pw_stream_flags flags = static_cast<enum pw_stream_flags>(
                PW_STREAM_FLAG_RT_PROCESS | PW_STREAM_FLAG_MAP_BUFFERS);
    if (autoConnect)
        flags = static_cast<enum pw_stream_flags>(flags | PW_STREAM_FLAG_AUTOCONNECT);

    const int res = pw_stream_connect(stream, PW_DIRECTION_INPUT, PW_ID_ANY, flags, params, 1);
    pw_thread_loop_unlock(threadLoop);
    if (res < 0) {
        setError(QStringLiteral("failed to connect PipeWire stream"));
        cleanup();
        return false;
    }

    // Wait briefly for format negotiation when auto-connected. Without a link,
    // the stream can still stay paused until the user connects it.
    if (autoConnect) {
        std::unique_lock<std::mutex> lock(stateMutex);
        stateCv.wait_for(lock, std::chrono::seconds(2), [this] {
            return negotiatedSampleRate.load() > 0 || failed.load();
        });
    }

    if (failed.load()) {
        cleanup();
        return false;
    }

    started.store(true);
    return true;
}

void PipeWireBackend::stop()
{
    started.store(false);
    cleanup();
}

int PipeWireBackend::sampleRate() const
{
    const uint32_t rate = negotiatedSampleRate.load();
    return rate > 0 ? static_cast<int>(rate) : RCD_PW_DEFAULT_RATE;
}

void PipeWireBackend::cleanup()
{
    if (threadLoop != nullptr) {
        if (loopStarted) {
            pw_thread_loop_lock(threadLoop);
            if (stream != nullptr) {
                pw_stream_disconnect(stream);
                pw_stream_destroy(stream);
                stream = nullptr;
            }
            if (core != nullptr) {
                pw_core_disconnect(core);
                core = nullptr;
            }
            if (context != nullptr) {
                pw_context_destroy(context);
                context = nullptr;
            }
            pw_thread_loop_unlock(threadLoop);
            pw_thread_loop_stop(threadLoop);
        } else {
            if (stream != nullptr) {
                pw_stream_destroy(stream);
                stream = nullptr;
            }
            if (core != nullptr) {
                pw_core_disconnect(core);
                core = nullptr;
            }
            if (context != nullptr) {
                pw_context_destroy(context);
                context = nullptr;
            }
        }
        pw_thread_loop_destroy(threadLoop);
        threadLoop = nullptr;
        loopStarted = false;
    }

    if (initialized) {
        pw_deinit();
        initialized = false;
    }
}

void PipeWireBackend::setError(const QString &message)
{
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (errorString.isEmpty())
            errorString = message;
        failed.store(true);
    }
    stateCv.notify_all();
}

QString PipeWireBackend::lastError() const
{
    std::lock_guard<std::mutex> lock(stateMutex);
    return errorString;
}

void PipeWireBackend::onStateChanged(void *data, pw_stream_state oldState, pw_stream_state state, const char *error)
{
    static_cast<PipeWireBackend *>(data)->stateChanged(oldState, state, error);
}

void PipeWireBackend::onParamChanged(void *data, uint32_t id, const struct spa_pod *param)
{
    static_cast<PipeWireBackend *>(data)->paramChanged(id, param);
}

void PipeWireBackend::onProcess(void *data)
{
    static_cast<PipeWireBackend *>(data)->process();
}

void PipeWireBackend::stateChanged(pw_stream_state oldState, pw_stream_state state, const char *error)
{
    Q_UNUSED(oldState);
    if (state == PW_STREAM_STATE_ERROR) {
        setError(error != nullptr ? QString::fromUtf8(error) : QStringLiteral("PipeWire stream error"));
        if (started.load() && shutdownCallback)
            shutdownCallback();
    }
}

void PipeWireBackend::paramChanged(uint32_t id, const struct spa_pod *param)
{
    if (id != SPA_PARAM_Format || param == nullptr)
        return;

    uint32_t mediaType = 0;
    uint32_t mediaSubtype = 0;
    if (spa_format_parse(param, &mediaType, &mediaSubtype) < 0)
        return;
    if (mediaType != SPA_MEDIA_TYPE_audio || mediaSubtype != SPA_MEDIA_SUBTYPE_raw) {
        setError(QStringLiteral("unsupported PipeWire media format"));
        return;
    }

    struct spa_audio_info_raw info = {};
    if (spa_format_audio_raw_parse(param, &info) < 0) {
        setError(QStringLiteral("failed to parse PipeWire audio format"));
        return;
    }
    if (info.format != SPA_AUDIO_FORMAT_F32 || info.channels != 2 || info.rate == 0) {
        setError(QStringLiteral("unsupported PipeWire audio format (requires stereo float32)"));
        return;
    }

    {
        std::lock_guard<std::mutex> lock(stateMutex);
        negotiatedChannels.store(info.channels);
        negotiatedSampleRate.store(info.rate);
    }

    // Configure audio buffers (2 buffers of 1024 stereo float32 frames).
    uint8_t buffer[1024];
    struct spa_pod_builder builder;
    spa_pod_builder_init(&builder, buffer, sizeof(buffer));
    const uint32_t frameStride = info.channels * sizeof(float);
    const uint32_t bufferSize = RCD_PW_CHUNK_FRAMES * frameStride;
    const struct spa_pod *params[1];
    params[0] = static_cast<const struct spa_pod *>(spa_pod_builder_add_object(
                &builder, SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers,
                SPA_PARAM_BUFFERS_buffers, SPA_POD_CHOICE_RANGE_Int(2, 2, 32),
                SPA_PARAM_BUFFERS_blocks, SPA_POD_Int(1),
                SPA_PARAM_BUFFERS_size, SPA_POD_Int(bufferSize),
                SPA_PARAM_BUFFERS_stride, SPA_POD_Int(frameStride),
                SPA_PARAM_BUFFERS_align, SPA_POD_Int(16),
                SPA_PARAM_BUFFERS_dataType,
                SPA_POD_CHOICE_FLAGS_Int((1 << SPA_DATA_MemFd) | (1 << SPA_DATA_MemPtr))));
    pw_stream_update_params(stream, params, 1);

    stateCv.notify_all();
}

void PipeWireBackend::process()
{
    if (!audioCallback || stream == nullptr)
        return;

    struct pw_buffer *pwBuffer;
    while ((pwBuffer = pw_stream_dequeue_buffer(stream)) != nullptr) {
        struct spa_buffer *buffer = pwBuffer->buffer;
        if (buffer != nullptr && buffer->n_datas > 0) {
            struct spa_data &data = buffer->datas[0];
            if (data.data != nullptr && data.chunk != nullptr) {
                uint32_t offset = data.chunk->offset;
                if (data.maxsize > 0)
                    offset %= data.maxsize;
                uint32_t size = data.chunk->size;
                if (data.maxsize > 0 && offset + size > data.maxsize)
                    size = data.maxsize - offset;
                const uint32_t stride = data.chunk->stride > 0
                        ? static_cast<uint32_t>(data.chunk->stride)
                        : static_cast<uint32_t>(2 * sizeof(float));
                if (stride >= 2 * sizeof(float) && size >= stride) {
                    const uint32_t frames = size / stride;
                    const uint8_t *base = static_cast<const uint8_t *>(data.data) + offset;
                    float left[RCD_PW_CHUNK_FRAMES];
                    float right[RCD_PW_CHUNK_FRAMES];
                    for (uint32_t pos = 0; pos < frames; pos += RCD_PW_CHUNK_FRAMES) {
                        uint32_t count = frames - pos;
                        if (count > RCD_PW_CHUNK_FRAMES)
                            count = RCD_PW_CHUNK_FRAMES;
                        for (uint32_t i = 0; i < count; i++) {
                            const float *frame = reinterpret_cast<const float *>(
                                        base + (pos + i) * stride);
                            left[i] = frame[0];
                            right[i] = frame[1];
                        }
                        audioCallback(left, right, count);
                    }
                }
            }
        }
        pw_stream_queue_buffer(stream, pwBuffer);
    }
}

QString PipeWireBackend::getConnection(int channel) const
{
    if (channel < 0 || channel > 1)
        return QString();
    return pendingConnections[channel];
}

void PipeWireBackend::setConnection(int channel, const QString &connection)
{
    if (channel < 0 || channel > 1)
        return;
    pendingConnections[channel] = connection;
}
