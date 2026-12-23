# CHANGELOG

## Release v2.0.0

- QT migration to QT6 (no QT5 support)
- Migration of the build system to CMake
- Native support of PipeWire new audio service (jack still supported)
- Complete translations
- Backend audio name in the footer
- Meter horizontal + extensible + top panel
- Pre-roll option to prepend the last 10 seconds before recording starts

## Release v1.2.3

- FIX: translate files not compiled by make with v1.2.2 #8

## Release v1.2.2

- FIX: initital window size too short #6
- new recorded time indicators #1

## Release v1.2.1

- no new software modification, transfer to GITHUB with documentation and project adaptation.

## Release v1.2.0

- FIX: conflicts between jack transport and record at launch feature in some cases.
- FIX: internal recording buffer size not adjusted (too long).
- Add recorded size indicators in status bar
- Add command line parser with all options
- Add a console mode only (no GUI) for automation purpose
- Add a man page with all options decribed.

## Release v1.1.2

- Add an option to be in record state at launch time

## Release v1.1.1

- QT5 5.3 back compatibility for debian Jessie
- FR translation fixes from trebmuh@tuxfamily.org

## Release v1.1.0

- QT5 upgrade
- Output directory choice
- Jack options

## Release v1.0.6

- German translation from Michael Dahms

## Release v1.0.5

- FIX:No translation when installed from source in /usr/local
- Do not put Doxygen "docs" target mandatory
- Store/Try to restore last jack connections at launch
- Default delay is 3 seconds

## Release v1.0.4

- Czech translation from "Pavel Fric"
- Doxygen documentation (docs subdir)
- Refactor build, build subdir with intermediate build files
- Refactor dist (renamed in publish) with only one tar.gz file with sources and last build and doc files
- Integration of SVN tags in Doxygen doc.

## Release v1.0.3

- FIX: translations in /usr/share/qjackrcd/locale directory by default
- Desktop file from "speps"
- Italian translation from "speps"

## Release v1.0.2

- FIX: on_timer slot warning message
- Auto connection to registered new jack ports (if no connections) to make recording ready to use when a jack player is launched
- Minimal documentation and code comments

## Release v1.0.1

- FIX: IO file write outside RT jack call (Recorder thread + ringbuffer + mutex)
- FIX: Bad overlaped signal after several seconds due to ringbuffer full on eeepc when fs sync
- FR / EN translation activation
- Persist configuration in QT standard application settings
- Automatic jackd launch if not actived
- Jack shutdown listening (exit)
- Suppress pprocessor and integrate it into recorder class

## Release v1.0.0

- First draft with IO calls inside jack callback (bad)
- Auto pause activation on DB threshold and delay
- Optional split files if pause
- Background post processing
- Jack transport listening (start/stop)
