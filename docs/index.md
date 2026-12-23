# Description

QJackRcd is a simple "turn key" QT application to record sound input (use it with qpwgraph / QJackCtl / Cadence / Rosegarden / ...).
- The initial goal of this project is to record from an old tape, with an automatic split/pause feature when you are away.
- It is also a simple tool ready to use with a minimum of configuration for live stereo recording needs, with integrated useful features.

![Ready](ready.png)
![Waiting for sound...](pause.png)
![Recoring](recording.png)

# Features

- Silence management with threshold and delay to pause recording or split record files.
- Optional pre-roll recording (10s)
- Optional post-process command for each record file at closure in a parallel process.
- Pipewire and jack backend support both natively.
- Float32 WAV recording format
- Optional Auto connect & Auto start
- Optional transport support (jack only)
- Support GUI and CLI only launcher for automation
