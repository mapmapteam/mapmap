# RtMidi (copied)

`RtMidi.cpp` and `RtMidi.h` are version 6.1.0 of [RtMidi](https://github.com/thestk/rtmidi), by Gary P. Scavone, unchanged. MapMap uses it to receive MIDI devices (`src/control/MidiInterface`). Its license, of the MIT kind and compatible with the GPL of MapMap, is in `LICENSE.txt`; the License tab of the About box shows it.

`src/control/control.pri` builds it with MapMap: with CoreMIDI on macOS, ALSA on Linux (package `libasound2-dev`) and the Windows Multimedia API on Windows. Nothing else is installed.

## Update it

Download the sources of a release, then copy the two files and the license:

```sh
curl -L -o rtmidi.tar.gz https://github.com/thestk/rtmidi/archive/refs/tags/6.1.0.tar.gz
tar -xzf rtmidi.tar.gz
cp rtmidi-6.1.0/RtMidi.cpp rtmidi-6.1.0/RtMidi.h ./
cp rtmidi-6.1.0/LICENSE ./LICENSE.txt
```

The archive of version 6.1.0 had the SHA-256 checksum `809ce56bfa67b80afcfa566927ce242a60b6f4c1bacc7e89486fbcf5624c5721`.
