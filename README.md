# OVERVIEW

QJackRcd is a simple QT application to record PipeWire or JACK server outputs (use it with qpwgraph/QJackCtl/Cadence/...)

The initial goal of this project is to record from an old tape,
with an automatic split/pause feature when you are away.

Another goal is to have a little tool ready to use with a minimum of configuration for simple stereo recording needs.

It manages natively silence by threshold and delay.
Silence event can be used to pause the record or to split files by closing the current record and opening a new one.

Optionally QJackRcd is enable to post-process each file record at closure in background mode.
The command is a simple bash command.

Made with Qt, it depends on jack, pipewire, sndfile and Qt6 libraries.

## AUTHOR

Olivier ROUITS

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

# BUILD

**Compile & Man page**

*cmake, Qt6, jack, PipeWire (libpipewire-0.3-dev) and sndfile development packages are required.*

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

# RELEASES

**SNAPSHOT (testing)**

**1.2.3 (stable)**
- FIX: translate files not compiled by make with 1.2.2 #8

**1.2.2 (unstable)**
- FIX: initital window size too short #6
- new recorded time indicators #1

**1.2.1 (stable)**
- no new software modification, transfer to GITHUB with documentation and project adaptation.

**1.2.0 (stable)**
- FIX: conflicts between jack transport and record at launch feature in some cases.
- FIX: internal recording buffer size not adjusted (too long).
- Add recorded size indicators in status bar
- Add command line parser with all options
- Add a console mode only (no GUI) for automation purpose
- Add a man page with all options decribed.

**1.1.2 (stable)**
- Add an option to be in record state at launch time

**1.1.1 (stable)**
- QT5 5.3 back compatibility for debian Jessie
- FR translation fixes from trebmuh@tuxfamily.org

**1.1.0 (stable)**
- QT5 upgrade
- Output directory choice
- Jack options

**1.0.6 (stable)**
- German translation from Michael Dahms

**1.0.5 (stable)**
- FIX:No translation when installed from source in /usr/local
- Do not put Doxygen "docs" target mandatory
- Store/Try to restore last jack connections at launch
- Default delay is 3 seconds

**1.0.4 (stable)**
- Czech translation from "Pavel Fric"
- Doxygen documentation (docs subdir)
- Refactor build, build subdir with intermediate build files
- Refactor dist (renamed in publish) with only one tar.gz file with sources and last build and doc files
- Integration of SVN tags in Doxygen doc.

**1.0.3 (testing)**
- FIX: translations in /usr/share/qjackrcd/locale directory by default
- Desktop file from "speps"
- Italian translation from "speps"

**1.0.2 (testing)**
- FIX: on_timer slot warning message
- Auto connection to registered new jack ports (if no connections) to make recording ready to use when a jack player is launched
- Minimal documentation and code comments

**1.0.1 (testing)**
- FIX: IO file write outside RT jack call (Recorder thread + ringbuffer + mutex)
- FIX: Bad overlaped signal after several seconds due to ringbuffer full on eeepc when fs sync
- FR / EN translation activation
- Persist configuration in QT standard application settings
- Automatic jackd launch if not actived
- Jack shutdown listening (exit)
- Suppress pprocessor and integrate it into recorder class

**1.0.0 (testing)**
- First draft with IO calls inside jack callback (bad)
- Auto pause activation on DB threshold and delay
- Optional split files if pause
- Background post processing
- Jack transport listening (start/stop)
