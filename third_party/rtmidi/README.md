# RtMidi (copied)

`RtMidi.cpp` and `RtMidi.h` are version 6.0.0 of [RtMidi](https://github.com/thestk/rtmidi), by Gary P. Scavone, unchanged. MapMap uses it to receive MIDI devices (`src/control/MidiInterface`). Its license, of the MIT kind and compatible with the GPL of MapMap, is in `LICENSE.txt`; the License tab of the About box shows it.

`src/control/control.pri` builds it with MapMap: with CoreMIDI on macOS, ALSA on Linux (package `libasound2-dev`) and the Windows Multimedia API on Windows. Nothing else is installed.

## Update it

Download the sources of a release, then copy the two files and the license:

```sh
curl -L -o rtmidi.tar.gz https://github.com/thestk/rtmidi/archive/refs/tags/6.0.0.tar.gz
tar -xzf rtmidi.tar.gz
cp rtmidi-6.0.0/RtMidi.cpp rtmidi-6.0.0/RtMidi.h ./
cp rtmidi-6.0.0/LICENSE ./LICENSE.txt
```

The archive of version 6.0.0 had the SHA-256 checksum `ef7bcda27fee6936b651c29ebe9544c74959d0b1583b716ce80a1c6fea7617f0`.
