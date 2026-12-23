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
* @file recorder.cpp
* $Author$
* $Date$
* $Revision$
* @brief Implementation of Recorder class
*/

#include <stdio.h>
#include <math.h>
#include <memory.h>
#include <unistd.h>
#include <sys/types.h>
#include <pwd.h>
#include <vector>
#include "recorder.h"
#include "audioringbuffer.h"
#include "prerollbuffer.h"

#include <QtGlobal>
#include <QWaitCondition>
#include <QProcess>
#include <QFileInfo>
#include <QDateTime>
#if QT_VERSION >= QT_VERSION_CHECK(5, 4, 0)
    #include <QStorageInfo>
#else
    #include <sys/statfs.h>
#endif

//=============================================================================
// Internal defines
//=============================================================================

#define RCD_WAIT_TIMEOUT_MS 1000
#define RCD_SIG_CHANGE_COUNT 4
#define RCD_DEFAULT_SAMPLE_RATE 48000

#define RCD_VALUE_SIZE sizeof(float)
#define RCD_BUFFER_FRAMES 1024 // 1024 stereo frames
#define RCD_BUFFER_VALUES (2 * RCD_BUFFER_FRAMES) // 2 channels per frame
#define RCD_BUFFER_SIZE (RCD_BUFFER_VALUES * RCD_VALUE_SIZE)

#define RCD_RINGBUFFER_FRAMES (64*1024)
#define RCD_RINGBUFFER_VALUES (2 * RCD_RINGBUFFER_FRAMES) // 2 channels per frame

#define RCD_PREROLL_SECONDS 10

//=============================================================================
// Recorder cont/dest methods
//=============================================================================

Recorder::Recorder(std::unique_ptr<AudioBackend> backend, const QString &name)
    : backend(std::move(backend)), recorderName(name)
{
    // variables inititalisation (and default values).
    sndFile = NULL;
    outputDir = QDir::home();
    currentFilePath = "";
    processFilePath = "";
    processCmdLine = "";
    overruns = 0;
    sampleRate = RCD_DEFAULT_SAMPLE_RATE;
    pauseActivationMax = 0;
    pauseActivationCount = pauseActivationMax + 1;
    shutdown = false;
    transportFirstInvocation = true;
    recordAtLaunch = false;
    preRoll = false;
    recording = false;
    splitMode = false;
    pauseActivationDelay = 3;
    pauseLevel = -20;
    diskSpace = 0;
    leftLevel = 0;
    rightLevel = 0;
    totalRecordSize = 0;
    currentRecordSize = 0;

    this->backend->setAudioCallback(
                [this](const float *left, const float *right, uint32_t nframes) {
        onAudio(left, right, nframes);
    });
    this->backend->setTransportCallback(
                [this](bool running) {
        return onTransport(running);
    });
    this->backend->setShutdownCallback(
                [this]() {
        onShutdown();
    });

    ringBuffer = std::make_unique<AudioRingBuffer>(RCD_RINGBUFFER_VALUES);
    preRollBuffer = std::make_unique<PreRollBuffer>();

    currentBuffer = new float[RCD_BUFFER_VALUES];
    memset(currentBuffer, 0, RCD_BUFFER_SIZE);

    alternateBuffer = new float[RCD_BUFFER_VALUES];
    memset(alternateBuffer, 0, RCD_BUFFER_SIZE);
}

Recorder::~Recorder()
{
    setShutdown(true);
    dataReadyMutex.lock();
    dataReady.wakeAll();
    dataReadyMutex.unlock();

    // wait for recorder thread shutdown
    wait();

    // stop audio backend
    backend->stop();

    // free / close objects
    delete[] currentBuffer;
    delete[] alternateBuffer;
}

//=============================================================================
// Recorder backend methods
//=============================================================================

bool Recorder::startBackend()
{
    errorString.clear();
    if (!backend->start()) {
        errorString = backend->lastError();
        return false;
    }
    const int rate = backend->sampleRate();
    sampleRate = rate > 0 ? rate : RCD_DEFAULT_SAMPLE_RATE;
    return true;
}

void Recorder::onAudio(const float *left, const float *right, uint32_t nframes)
{
    if (left == nullptr || right == nullptr || nframes == 0)
        return;

    // the ringbuffer will transmit data to recorder thread (non RT)
    if (!ringBuffer->writeStereo(left, right, nframes)) {
        // the ringbuffer is full, IO thread is too late because of IO locks or overloading
        overruns++;
        return;
    }

    // wakeup recorder thread because there is data to process
    if (dataReadyMutex.tryLock()) {
        dataReady.wakeAll();
        dataReadyMutex.unlock();
    }
}

bool Recorder::onTransport(bool running)
{
    // at launch, Jack sends its transport state.
    // this conflicts with recordAtLaunch feature.
    // transportFirstInvocation is here to avoid this issue.
    if (backend->isTransportEnabled() && (!transportFirstInvocation || !isRecordAtLaunch())) {
        setRecording(running);
    }
    transportFirstInvocation = false;
    return isRecordEnabled();
}

void Recorder::onShutdown()
{
    setShutdown(true);
}

//=============================================================================
// Recorder public methods
//=============================================================================

bool Recorder::isRecordEnabled() {
    return QFileInfo(outputDir.absolutePath()).isWritable();
}

// current record time in seconds
long Recorder::getCurrentRecordTimeSecs() {
    return currentRecordSize / (sampleRate * 2 * RCD_VALUE_SIZE);
}

// total record time in seconds
long Recorder::getTotalRecordTimeSecs() {
    return totalRecordSize / (sampleRate  * 2 * RCD_VALUE_SIZE);
}

//=============================================================================
// Recorder internal methods
//=============================================================================

// The recorder thread run function, all recording algorithm is managed from here
void Recorder::run()
{
    int loopCounter = 0;

    // this computed attribute must be initialized before entering the main loop
    computePauseActivationMax();

    // to start always in pause mode if under pause level.
    pauseActivationCount = pauseActivationMax + 1;

    // record at lanch feature
    setRecording(isRecordAtLaunch());
    bool wasRecording = isRecording();

    // initial signal for listeners
    emit statusChanged();

    dataReadyMutex.lock();

    // the main loop (while shutdown state is off)
    while (!isShutdown()) {
        dataReadyMutex.unlock();

        // check if there is some things to do about backend events
        backend->processEvents();

        // update sample rate if it was not known at backend start (PipeWire without link)
        if (!isFile()) {
            const int backendRate = backend->sampleRate();
            if (backendRate > 0 && backendRate != sampleRate) {
                sampleRate = backendRate;
                computePauseActivationMax();
                if (preRoll)
                    preRollBuffer->setCapacity(
                                static_cast<size_t>(sampleRate) * RCD_PREROLL_SECONDS);
            }
        }

        // while ringbuffer has data.
        while (ringBuffer->readSpace() >= RCD_BUFFER_VALUES) {

            // switch alternate to current buffer and clean it
            switchBuffer();

            // read the current buffer from ringbuffer
            readCurrentBuffer();

            // comute levels (DB)
            computeCurrentBufferLevels();

            // delay may have changed
            computePauseActivationMax();

            const bool recordingNow = isRecording();
            const bool startSession = recordingNow && !wasRecording;

            if (recordingNow) {
                // a file must be open on theses status values
                if (!isFile()) newFile();

                // prepend pre-roll only when a recording session starts
                if (startSession)
                    flushPreRoll();

                if (isPauseLevel()) {
                    if (pauseActivationCount < pauseActivationMax) {
                        // the activation delay is not reached, continue to write previous buffer
                        writeAlternateBuffer();
                        pauseActivationCount++;
                    }
                    else if (pauseActivationCount == pauseActivationMax) {
                        // the activation delay is reached, fadeout previous buffer to eliminate noises and write it.
                        fadeoutAlternateBuffer();
                        writeAlternateBuffer();
                        if (splitMode) {
                            // new file will close current file
                            newFile();
                        }
                        pauseActivationCount++;
                    }
                }
                else {
                    if (pauseActivationCount > pauseActivationMax)
                        // we were in pause satuts, fadein previous buffer to eliminate noises and write it.
                        fadeinAlternateBuffer();
                    writeAlternateBuffer();
                    pauseActivationCount = 0;
                }
            }
            else {
                closeFile();
                // to re-start always in pause mode.
                pauseActivationCount = pauseActivationMax + 1;
            }

            // keep the latest audio in history for the next pre-roll session
            updatePreRoll();
            wasRecording = recordingNow;

            // update disk space compute
            computeDiskSpace();

            if (loopCounter >= RCD_SIG_CHANGE_COUNT) {
                // notify listeners
                emit statusChanged();
                loopCounter = 0;
            }
            else loopCounter++;
        }

        dataReadyMutex.lock();
        if (!isShutdown() && ringBuffer->readSpace() < RCD_BUFFER_VALUES)
            dataReady.wait(&dataReadyMutex, RCD_WAIT_TIMEOUT_MS);
    }

    dataReadyMutex.unlock();

    // to be shure that file is closed
    closeFile();
}

void Recorder::computePauseActivationMax() {
    pauseActivationMax = (sampleRate * pauseActivationDelay ) / RCD_BUFFER_FRAMES;
}

void Recorder::computeCurrentBufferLevels() {
    float sumsqr_l = 0;
    float sumsqr_r = 0;
    int ibuf = 0;
    for (int i = 0; i < RCD_BUFFER_FRAMES; i++) {
        // 2 channels per frame
        sumsqr_l += currentBuffer[ibuf]*currentBuffer[ibuf];
        ibuf++;
        sumsqr_r += currentBuffer[ibuf]*currentBuffer[ibuf];
        ibuf++;
    }
    float rms_l = sqrtf( sumsqr_l / ((float)RCD_BUFFER_FRAMES) );
    float rms_r = sqrtf( sumsqr_r / ((float)RCD_BUFFER_FRAMES) );
    float db_l = log10f( rms_l ) * 10;
    float db_r = log10f( rms_r ) * 10;
    leftLevel = db_l < - 40 ? - 40 : db_l;
    rightLevel = db_r < - 40 ? - 40 : db_r;
}

void Recorder::computeDiskSpace() {
#ifdef QSTORAGEINFO_H
    QStorageInfo info(outputDir);
    diskSpace = info.isValid() ? 100 - (info.bytesAvailable() * 100) / info.bytesTotal() : -1;
#else
    #warning "No QStorageInfo class defined, using old statfs method to compute disk size."
    struct statfs stats;
    statfs(outputDir.path().toLatin1(), &stats);
    diskSpace = 100 - (stats.f_bavail * 100) / stats.f_blocks;
#endif
}

void Recorder::computeFilePath() {
    currentFilePath = outputDir.absoluteFilePath(
                recorderName.toLower()
                + "-" + QDateTime::currentDateTime().toString("yyyy-MM-ddThh-mm-ss")
                + ".wav" );
}

void Recorder::updatePreRoll() {
    if (!preRoll) {
        if (preRollBuffer->availableFrames() > 0)
            preRollBuffer->clear();
        return;
    }

    const size_t capacity = static_cast<size_t>(sampleRate) * RCD_PREROLL_SECONDS;
    preRollBuffer->setCapacity(capacity);
    preRollBuffer->append(currentBuffer, RCD_BUFFER_FRAMES);
}

void Recorder::flushPreRoll() {
    if (!preRoll || !isFile())
        return;

    const size_t available = preRollBuffer->availableFrames();
    // Keep the last block in history: the normal recorder path writes it from
    // alternateBuffer as the first live block, avoiding a duplicate.
    const size_t framesToWrite = available > RCD_BUFFER_FRAMES
            ? available - RCD_BUFFER_FRAMES : 0;
    if (framesToWrite == 0)
        return;

    std::vector<float> chunk(RCD_BUFFER_VALUES);
    size_t offset = 0;
    while (offset < framesToWrite) {
        const size_t remaining = framesToWrite - offset;
        const size_t request = remaining < RCD_BUFFER_FRAMES
                ? remaining : RCD_BUFFER_FRAMES;
        const size_t copied = preRollBuffer->copyChronological(
                    chunk.data(), offset, request);
        if (copied == 0)
            break;
        sf_writef_float(sndFile, chunk.data(), copied);
        const long bytes = static_cast<long>(copied * 2 * RCD_VALUE_SIZE);
        totalRecordSize += bytes;
        currentRecordSize += bytes;
        offset += copied;
    }
}

void Recorder::newFile() {
    // new file begins always by closing current if exists
    closeFile();

    SF_INFO sfinfo;
    sfinfo.format = SF_FORMAT_WAV|SF_FORMAT_FLOAT;
    sfinfo.channels = 2;
    sfinfo.samplerate = sampleRate;
    sfinfo.frames = RCD_BUFFER_FRAMES;

    computeFilePath();

    sndFile = sf_open (currentFilePath.toLocal8Bit().constData(), SFM_WRITE, &sfinfo);
}

void Recorder::closeFile() {
    // this method is safe if no file is open.
    if ( isFile() ) {
        sf_close (sndFile);
        sndFile = NULL;
        // closing file allways involve post processing to start.
        processFile();
    }
    currentFilePath = "";
    currentRecordSize = 0;
}

void Recorder::switchBuffer() {
    // switch current and alternate buffer
    float* tmpBuffer = currentBuffer;
    currentBuffer = alternateBuffer;
    alternateBuffer = tmpBuffer;

    // clean buffer
    memset(currentBuffer, 0, RCD_BUFFER_SIZE);
}

void Recorder::readCurrentBuffer() {
    // read ringbuffer
    ringBuffer->read(currentBuffer, RCD_BUFFER_VALUES);
}

void Recorder::writeAlternateBuffer() {
    sf_writef_float(sndFile, alternateBuffer, RCD_BUFFER_FRAMES);
    totalRecordSize += RCD_BUFFER_SIZE;
    currentRecordSize += RCD_BUFFER_SIZE;
}

void Recorder::fadeinAlternateBuffer() {
    float gain = 0;
    float gaininc = 1 / float(RCD_BUFFER_FRAMES);
    int ibuf = 0;
    for (int i = 0; i < RCD_BUFFER_FRAMES; i++) {
        // 2 channels per frame
        alternateBuffer[ibuf++] *= gain;
        alternateBuffer[ibuf++] *= gain;
        gain += gaininc;
    }
}

void Recorder::fadeoutAlternateBuffer() {
    float gain = 1;
    float gaininc = 1 / float(RCD_BUFFER_FRAMES);
    int ibuf = 0;
    for (int i = 0; i < RCD_BUFFER_FRAMES; i++) {
        // 2 channels per frame
        alternateBuffer[ibuf++] *= gain;
        alternateBuffer[ibuf++] *= gain;
        gain -= gaininc;
    }
}

void Recorder::processFile()
{
    // only do post process if a command line is defined
    if (!processCmdLine.isEmpty() && !currentFilePath.isEmpty()) {
        QStringList args;
        args.append("-c");
        args.append(processCmdLine);
        args.append(currentFilePath);
        QProcess pr;
        pr.startDetached("bash", args);
        processFilePath = currentFilePath;
    }
}
