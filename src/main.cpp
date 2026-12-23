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
* @file main.cpp
* $Author$
* $Date$
* $Revision$
* @brief Main function implementation
*/

/**
* @mainpage
*
* QJackRcd is a simple QT application to record PipeWire or JACK server outputs (use it with qpwgraph/QJackCtl/Cadence/...)
*
* The initial goal of this project is to record from an old tape, with an automatic split/pause feature when you are away. Another goal is to have a litle tool ready to use with a minimum of configuration for simple stereo recording needs.
* It manages natively silence by threshold and activation time. Silence event can be used to pause the record or to split files by closing the current record and opening a new one.
* Optionaly QJackRcd is enable to post-process each file record at closure in background mode. the command is a simple bash command.
*
* It depends on jack, pipewire, sndfile and Qt6 libraries.
*/
#include "mainwindow.h"
#include "mainconsole.h"
#include "audiobackend.h"
#include "jackbackend.h"
#include "pipewirebackend.h"
#include <QApplication>
#include <QLocale>
#include <QTranslator>
#include <QSettings>
#include <QCommandLineParser>
#include <QDebug>
#include <memory>

#define RCD_APP_NAME "qjackrcd" // Name of the recorder instance used in application name
#define RCD_APP_VERSION "1.1" // Version of recorder application

//=============================================================================
// Settings methods
//=============================================================================

void readSettings(Recorder &recorder, QSettings &settings, QCommandLineParser &parser)
{
    if (!parser.isSet("no-settings")) {
        settings.beginGroup("Recorder");
        recorder.setPauseLevel(settings.value("pauseLevel", -20).toFloat());
        recorder.setPauseActivationDelay(settings.value("pauseActivationDelay", 3).toInt());
        recorder.setSplitMode(settings.value("splitMode", false).toBool());
        recorder.setRecordAtLaunch(settings.value("recordAtLaunch", false).toBool());
        recorder.setPreRoll(settings.value("preRoll", false).toBool());
        recorder.setProcessCmdLine(settings.value("processCmdLine", "").toString());
        recorder.setConnection(0, settings.value("connection1", "").toString());
        recorder.setConnection(1, settings.value("connection2", "").toString());
        recorder.setAutoConnect(settings.value("autoConnect", true).toBool());
        recorder.setTransportEnabled(settings.value("transportEnabled", true).toBool());
        recorder.setOutputDir(QDir(settings.value("outputDir", QDir::home().absolutePath()).toString()));
        settings.endGroup();
    }

    if (parser.isSet("l")) recorder.setPauseLevel(parser.value("l").toInt());
    if (parser.isSet("d")) recorder.setPauseActivationDelay(parser.value("d").toInt());
    if (parser.isSet("s")) recorder.setSplitMode(true);
    if (parser.isSet("r")) recorder.setRecordAtLaunch(true);
    if (parser.isSet("pre-roll")) recorder.setPreRoll(true);
    if (parser.isSet("dir")) recorder.setOutputDir(QDir(parser.value("dir")));
    if (parser.isSet("pcmd")) recorder.setProcessCmdLine(parser.value("pcmd"));
    if (parser.isSet("connection1")) recorder.setConnection(0, parser.value("connection1"));
    if (parser.isSet("connection2")) recorder.setConnection(1, parser.value("connection2"));
    if (parser.isSet("auto-connect")) recorder.setAutoConnect(true);
    if (parser.isSet("transport-enabled")) recorder.setTransportEnabled(true);
}

void writeSettings(Recorder &recorder, QSettings &settings, QCommandLineParser &parser)
{
    if (!parser.isSet("no-settings")) {
        settings.beginGroup("Recorder");
        settings.setValue("audioBackend", recorder.getBackendName());
        settings.setValue("pauseLevel", recorder.getPauseLevel());
        settings.setValue("pauseActivationDelay", recorder.getPauseActivationDelay());
        settings.setValue("splitMode", recorder.isSplitMode());
        settings.setValue("recordAtLaunch", recorder.isRecordAtLaunch());
        settings.setValue("preRoll", recorder.isPreRoll());
        settings.setValue("processCmdLine", recorder.getProcessCmdLine());
        settings.setValue("connection1", recorder.getConnection(0));
        settings.setValue("connection2", recorder.getConnection(1));
        settings.setValue("autoConnect", recorder.isAutoConnect());
        settings.setValue("transportEnabled", recorder.isTransportEnabled());
        settings.setValue("outputDir", recorder.getOutputDir().absolutePath());
        settings.endGroup();
    }
}

QString resolveBackendName(QSettings &settings, QCommandLineParser &parser)
{
    if (parser.isSet("a")) {
        const QString name = parser.value("a").trimmed().toLower();
        if (name == "jack" || name == "pipewire")
            return name;
        qCritical().noquote() << "Invalid audio backend:" << parser.value("a")
                              << "(expected 'jack' or 'pipewire')";
        return QString();
    }

    if (parser.isSet("no-settings"))
        return QStringLiteral("pipewire");

    settings.beginGroup("Recorder");
    QString name = settings.contains("audioBackend")
            ? settings.value("audioBackend").toString().trimmed().toLower()
            : QStringLiteral("pipewire");
    settings.endGroup();

    if (name != "jack" && name != "pipewire") {
        qWarning().noquote() << "Invalid stored audio backend:" << name
                             << "- using 'pipewire'";
        name = QStringLiteral("pipewire");
    }
    return name;
}

//=============================================================================
// Main
//=============================================================================

/**
 * @fn int main (int argc, char *argv[])
 * @brief Program entry.
 *
 * Main doesn't take any special paramerter, only standard QT parameters.
 *
 * @return 0 if normal GUI quit.
 */
int main(int argc, char *argv[])
{
    int exitcode = 0;

    // Application
    QApplication application(argc, argv);

    application.setApplicationName(RCD_APP_NAME);
    application.setApplicationVersion(RCD_APP_VERSION);

    // Translator
    QString locale = QLocale::system().name();
    QTranslator translator;

    const QStringList localePaths = {
        QCoreApplication::applicationDirPath() + "/locale", // build tree
        "/usr/share/qjackrcd/locale",        // for packaged system install
        "/usr/local/share/qjackrcd/locale",  // for install from source
        "locale"                              // for dev test
    };
    for (const QString &path : localePaths) {
        if (translator.load(QString("qjackrcd_") + locale, path))
            break;
    }

    application.installTranslator(&translator);

    // CLI && Settings
    QCommandLineParser parser;
    parser.setApplicationDescription("Simple stereo recorder for PipeWire and JACK");
    parser.addHelpOption();
    parser.addVersionOption();

    parser.addOption(QCommandLineOption(QStringList() << "c" << "config", application.translate("main","Show config.")));
    parser.addOption(QCommandLineOption(QStringList() << "a" << "audio-backend", application.translate("main","Audio backend (pipewire recommended; jack for compatibility)."), "backend"));
    parser.addOption(QCommandLineOption(QStringList() << "l" << "level", application.translate("main","Pause level in db."), "level"));
    parser.addOption(QCommandLineOption(QStringList() << "d" << "delay", application.translate("main","Pause activation delay in seconds."), "delay"));
    parser.addOption(QCommandLineOption(QStringList() << "s" << "split", application.translate("main","Split files mode.")));
    parser.addOption(QCommandLineOption(QStringList() << "r" << "record", application.translate("main","Record at launch.")));
    parser.addOption(QCommandLineOption("pre-roll", application.translate("main","Record pre-roll (10s).")));
    parser.addOption(QCommandLineOption("dir", application.translate("main","Output directory."), "dirpath"));
    parser.addOption(QCommandLineOption("pcmd", application.translate("main","Post process command line."), "cmdline"));
    parser.addOption(QCommandLineOption("connection1", application.translate("main","Connection string channel 1 (JACK backend only)."), "connection"));
    parser.addOption(QCommandLineOption("connection2", application.translate("main","Connection string channel 2 (JACK backend only)."), "connection"));
    parser.addOption(QCommandLineOption("auto-connect", application.translate("main","Enable auto connection (JACK: new clients; PipeWire: default source).")));
    parser.addOption(QCommandLineOption("transport-enabled", application.translate("main","Enable transport synchronization (JACK backend only).")));

    //parser.addOption(QCommandLineOption("exit-on-pause", application.translate("main","Exit the application at the first pause.")));
    //parser.addOption(QCommandLineOption("exit-on-time", application.translate("main","Exit the application after a delay in seconds."), "delay"));
    //parser.addOption(QCommandLineOption("exit-on-size", application.translate("main","Exit the application after a size of recorded data reached."), "size"));

    parser.addOption(QCommandLineOption("no-gui", application.translate("main","No GUI mode, command line only.")));
    parser.addOption(QCommandLineOption("no-settings", application.translate("main","Ignore stored settings and do not change them.")));

    parser.process(application);

    QSettings settings(application.applicationName(), application.applicationName());

    // Recorder backend selection
    const QString backendName = resolveBackendName(settings, parser);
    if (backendName.isEmpty())
        return 1;

    std::unique_ptr<AudioBackend> backend;
    if (backendName == "jack")
        backend = std::make_unique<JackBackend>(RCD_APP_NAME);
    else
        backend = std::make_unique<PipeWireBackend>(RCD_APP_NAME);

    Recorder recorder(std::move(backend), RCD_APP_NAME);
    readSettings(recorder, settings, parser);
    if (!recorder.startBackend()) {
        qCritical().noquote() << "Failed to start" << backendName << "backend:"
                              << recorder.getLastError();
        return 1;
    }

    if (parser.isSet("c")) {
        MainConsole console(&recorder);
    }
    else {
        recorder.start();
        if (parser.isSet("no-gui")) {
            MainConsole console(&recorder);
            exitcode =  application.exec();
        }
        else {
            MainWindow window(&recorder);
            window.show();
            exitcode =  application.exec();
        }
    }

    writeSettings(recorder, settings, parser);

    return exitcode;
}
