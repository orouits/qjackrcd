# OVERVIEW

QJackRcd is a simple QT application to record PipeWire or JACK server outputs (use it with qpwgraph/QJackCtl/Cadence/...)

The initial goal of this project is to record from an old tape,
with an automatic split/pause feature when you are away.

Another goal is to have a little tool ready to use with a minimum of configuration for simple stereo recording needs.

It manages natively silence by threshold and delay.
Silence event can be used to pause the record or to split files by closing the current record and opening a new one.

Optionally, a 10-second pre-roll can be prepended when recording starts,
keeping the audio captured just before the record button is pressed.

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

