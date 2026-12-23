# OVERVIEW

QJackRcd is a simple "turn key" QT application to record sound input (use it with qpwgraph / QJackCtl / Cadence / Rosegarden / ...).
- The initial goal of this project is to record from an old tape, with an automatic split/pause feature when you are away.
- It is also a simple tool ready to use with a minimum of configuration for live stereo recording needs, with integrated useful features.

Main features:
- Silence management with threshold and delay to pause recording or split record files.
- Optional pre-roll recording (10s)
- Optional post-process command for each record file at closure in a parallel process.
- Pipewire and jack backend support both natively.
- Float32 WAV recording format
- Optional Auto connect & Auto start
- Optional transport support (jack only)
- Support GUI and CLI only launcher for automation

## AUTHOR

Olivier ROUITS

# BUILD

**Compile & Man page**

*cmake, Qt6, jack, PipeWire (libpipewire-0.3-dev), sndfile development packages and lowdown (to generate the man page from this README) are required.*

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**Code documentation**

*doxygen is required.*

```
cmake --build build --target doxy
```

**Execute**

```
./build/qjackrcd
```


**Install**

```
sudo cmake --install build
```

# COMMAND LINE

Command line options override the stored settings unless `--no-settings` is
used. Boolean options only enable their feature; their stored value can be
changed in the GUI or by editing the settings.

| Option | Argument | Setting key | Description |
|---|---|---|---|
| `-h`, `--help` | | | Display command line help and exit. |
| `-v`, `--version` | | | Display application version and exit. |
| `-c`, `--config` | | | Display the effective configuration as key/value pairs and exit without starting the GUI or recorder thread. |
| `-a`, `--audio-backend` | `backend` | `audioBackend` | Select the audio backend: `pipewire` or `jack`. Default is `pipewire`. |
| `-l`, `--level` | `level` | `pauseLevel` | Auto-pause threshold in dB, from `-40` to `3`. Default is `-20`. |
| `-d`, `--delay` | `delay` | `pauseActivationDelay` | Auto-pause activation delay in seconds, from `0` to `300`. Default is `3`. |
| `-s`, `--split` | | `splitMode` | Enable split-file mode: pause closes the current file and resumes in a new file. |
| `-r`, `--record` | | `recordAtLaunch` | Start recording automatically when the application starts. |
| `--pre-roll` | | `preRoll` | Prepend up to `10` seconds of audio captured before recording starts. Disabled by default. |
| `--dir` | `dirpath` | `outputDir` | Directory where recorded WAV files are written. Default is the home directory. |
| `--pcmd` | `cmdline` | `processCmdLine` | Shell command line run on each recorded file when it is closed. The file path is passed as `$0`. |
| `--connection1` | `connection` | `connection1` | JACK connection string for channel 1 (left). Ignored by the PipeWire backend. |
| `--connection2` | `connection` | `connection2` | JACK connection string for channel 2 (right). Ignored by the PipeWire backend. |
| `--auto-connect` | | `autoConnect` | Enable automatic connection: JACK connects to newly registered clients, PipeWire connects to the default source. Enabled by default. |
| `--transport-enabled` | | `transportEnabled` | Enable JACK transport synchronization. Has no effect with PipeWire. |
| `--no-gui` | | | Run with the console status display instead of the main window. Press `ENTER` to quit. |
| `--no-settings` | | | Ignore stored settings and do not save changes when exiting. |

Example:

```sh
qjackrcd -a pipewire --no-settings --dir ~/Music/recordings --pcmd "sox \${0} \${0%wav}ogg" --pre-roll
```

# FEATURES

## Recording

- Records stereo audio as 32-bit float WAV files at the sample rate negotiated
  with the audio backend.
- Files are named `qjackrcd-YYYY-MM-DDThh-mm-ss.wav` in the selected output
  directory.
- The record button toggles recording on and off. `--record` /
  `recordAtLaunch` starts recording at launch.
- The status bar shows the recorder state (`Ready`, `Recording...`,
  `Waiting for sound...`, `Disabled`), audio backend name, current file size
  and duration, total recorded size and duration.
- The main panel shows the remaining disk usage of the output directory and a
  stereo level meter with the auto-pause threshold marker.

## Auto pause and split

- **Threshold (dB)** (`pauseLevel`): signal level below which silence is
  detected. Range `-40` to `3` dB, default `-20`.
- **Activation delay (s)** (`pauseActivationDelay`): duration the signal must
  remain below the threshold before recording pauses. Range `0` to `300`
  seconds, default `3`.
- When silence is detected, the recorder fades out and pauses writing. It
  automatically fades back in and resumes when sound returns.
- **Split file mode** (`splitMode`): when paused, closes the current file and
  opens a new file for the next sound instead of resuming in the same file.
- Changes in the GUI take effect immediately.

## Pre-roll

- **Pre-roll (10s)** (`preRoll`): records up to 10 seconds of audio captured
  before the recording button is pressed and prepends it to the new recording.
- The 10-second duration is fixed and kept in a non-real-time circular history
  buffer.
- If the application just started and less than 10 seconds are available, only
  the available audio is written; no silence is padded.
- Pre-roll is disabled by default and can be enabled in the Auto pause tab or
  with `--pre-roll`.

## Post processing

- A post-processing command can be configured in the Post processing tab
  (`processCmdLine` / `--pcmd`).
- Available presets are `None`, `OGG`, `MP3`, and `Custom`.
- The command runs in a detached background process after a recording file is
  closed.
- The recorded file path is passed as `$0`, so presets use commands such as
  `sox ${0} ${0%wav}ogg`. The last processed file is displayed in the GUI.

## Options and settings

- **Directory** (`outputDir` / `--dir`): output directory for recordings.
- **Enable auto connect** (`autoConnect` / `--auto-connect`): automatic
  connection to the audio graph; enabled by default.
- **Enable transport** (`transportEnabled` / `--transport-enabled`): JACK
  transport synchronization; disabled in the UI when unsupported by the
  selected backend.
- **Record at launch** (`recordAtLaunch` / `--record`): start recording when
  the application starts.
- **Pre-roll (10s)** (`preRoll` / `--pre-roll`): keep the 10 seconds preceding
  the recording start.
- Settings are persisted automatically with Qt application settings. Use
  `--no-settings` to ignore and avoid modifying stored settings.
- `--no-gui` provides a console status display with recorder state, backend,
  timers, and level graph; press `ENTER` to quit. `--config` prints the
  effective configuration and exits.


# AUDIO BACKENDS

The native PipeWire backend is recommended whenever PipeWire is active on the
operating system, and it is used by default. The JACK backend is a choice
for specific compatibility requirements. Select a backend with the `-a` command
line option or the `audioBackend` setting (`pipewire` or `jack`).

## PipeWire backend

- Auto-connect (`autoConnect`, enabled by default) connects the capture stream
  to the PipeWire default source.
- qjackrcd requests stereo float32 FL/FR. When the connected source is mono,
  PipeWire's adapter negotiates the graph-side stream port as `input_MONO`
  (and `monitor_MONO`) instead of `input_FL`/`input_FR` (and
  `monitor_FL`/`monitor_FR`). PipeWire converts/upmixes to stereo for qjackrcd,
  so recordings remain stereo. The monitor port is the standard PipeWire stream
  monitor output. To expose stereo graph ports, use a stereo default source or
  disable auto-connect and connect manually to a stereo source.
- Transport synchronization is not supported: `--transport-enabled` /
  `transportEnabled` has no effect.
- `--connection1` / `--connection2` connection strings are not applied by the
  PipeWire backend; connect the stream manually with a PipeWire patchbay such
  as qpwgraph, or rely on auto-connect.

## JACK backend

- Intended for specific compatibility requirements, such as JACK transport
  synchronization or existing JACK setups.
- Supports `--connection1` / `--connection2` connection strings, auto-connect
  to newly registered JACK clients, and transport synchronization
  (`--transport-enabled`).
- If transport synchronization is needed over PipeWire, use the JACK backend
  through PipeWire's JACK compatibility layer.
