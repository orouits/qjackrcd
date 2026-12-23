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
* @file recorder.h
* $Author$
* $Date$
* $Revision$
* @brief Header for Recorder class
*/

#ifndef RECORDER_H
#define RECORDER_H

#include "audiobackend.h"
#include <sndfile.h>
#include <QString>
#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QDir>
#include <memory>

class AudioRingBuffer;
class PreRollBuffer;

/**
* @class Recorder
* @brief Encapsulation of all recording feature without GUI link.
* The recorder inherits from Thread to manage IO recording feature and non RT activities
*/
class Recorder: public QThread
{
    Q_OBJECT

    std::unique_ptr<AudioBackend> backend;
    std::unique_ptr<AudioRingBuffer> ringBuffer;
    std::unique_ptr<PreRollBuffer> preRollBuffer;
    QString recorderName;
    QString errorString;

    SNDFILE *sndFile;
    float *currentBuffer;
    float *alternateBuffer;

    int diskSpace;
    long totalRecordSize;
    long currentRecordSize;

    QString currentFilePath;
    QString processFilePath;
    QString processCmdLine;

    QMutex dataReadyMutex;
    QWaitCondition dataReady;

    float pauseLevel;
    int pauseActivationMax;
    int pauseActivationDelay;
    int pauseActivationCount;
    bool splitMode;
    bool recordAtLaunch;
    bool preRoll;
    bool transportFirstInvocation;
    QDir outputDir;

    float leftLevel;
    float rightLevel;

    int overruns;
    int sampleRate;

    bool recording;
    bool shutdown;

    void computeDiskSpace();
    void computeFilePath();
    void computePauseActivationMax();

    void newFile();
    void closeFile();
    void processFile();
    void updatePreRoll();
    void flushPreRoll();

    void switchBuffer();
    void readCurrentBuffer();
    void computeCurrentBufferLevels();
    void writeAlternateBuffer();
    void fadeoutAlternateBuffer();
    void fadeinAlternateBuffer();

    void onAudio(const float *left, const float *right, uint32_t nframes);
    bool onTransport(bool running);
    void onShutdown();

protected:

    void run();
    bool isFile() { return sndFile != NULL; }
    bool isPauseLevel() { return leftLevel <= pauseLevel && rightLevel <= pauseLevel; }
    void setShutdown(bool value) { shutdown = value; }

public:

    Recorder(std::unique_ptr<AudioBackend> backend, const QString &name);
    ~Recorder();

    bool startBackend();
    QString getLastError() const { return errorString; }

    QString getConnection(int channel) { return backend->getConnection(channel); }
    void setConnection(int channel, const QString &cns) { backend->setConnection(channel, cns); }
    void setAutoConnect(bool val) { backend->setAutoConnect(val); }
    bool isAutoConnect() { return backend->isAutoConnect(); }
    void setTransportEnabled(bool val) { backend->setTransportEnabled(val); }
    bool isTransportEnabled() { return backend->isTransportEnabled(); }
    bool isTransportFeature() const { return backend->isTransportFeature(); }
    void setOutputDir(QDir dir) {outputDir = dir;}
    QDir getOutputDir() {return outputDir;}

    QString getBackendName() const { return backend->name(); }
    QString getRecorderName() {return recorderName; }
    bool isShutdown() { return shutdown; }
    bool isRecordEnabled();
    void setRecording(bool value) { recording = value; }
    bool isRecording() { return recording; }
    bool isPaused() { return pauseActivationCount > pauseActivationMax; }
    void setPauseActivationDelay(int secs) {pauseActivationDelay = secs;}
    int getPauseActivationDelay() {return pauseActivationDelay;}
    void setSplitMode(bool split) { splitMode = split; }
    bool isSplitMode() { return splitMode; }
    void setRecordAtLaunch(bool value) { recordAtLaunch = value; }
    bool isRecordAtLaunch() { return recordAtLaunch; }
    void setPreRoll(bool value) { preRoll = value; }
    bool isPreRoll() { return preRoll; }
    QString getCurrentFilePath() { return currentFilePath; }
    QString getProcessFilePath() { return processFilePath; }
    void setProcessCmdLine(QString cmdLine) { processCmdLine = cmdLine; }
    QString getProcessCmdLine() { return processCmdLine; }
    int getDiskSpace() { return diskSpace; }
    int getOverruns() { return overruns; }
    void setPauseLevel(float level) { pauseLevel = level; }
    float getPauseLevel() { return pauseLevel; }
    float getLeftLevel() { return leftLevel; }
    float getRightLevel() { return rightLevel; }
    long getCurrentRecordSize() { return currentRecordSize; }
    long getTotalRecordSize() { return totalRecordSize; }
    long getCurrentRecordTimeSecs();
    long getTotalRecordTimeSecs();
    int getSampleRate() { return sampleRate; }

signals:
    void statusChanged();
};

#endif // RECORDER_H
