include(../src.pri)

HEADERS += $$PWD/ConcurrentQueue.h \
    $$PWD/MidiInterface.h \
    $$PWD/OscInterface.h \
    $$PWD/OscAction.h \
    $$PWD/RemoteSettingWrite.h

SOURCES += $$PWD/MidiInterface.cpp \
    $$PWD/OscInterface.cpp \
    $$PWD/OscAction.cpp \
    $$PWD/RemoteSettingWrite.cpp

contains(DEFINES, HAVE_MCP) {
  HEADERS += $$PWD/McpAccess.h $$PWD/McpServer.h
  SOURCES += $$PWD/McpAccess.cpp $$PWD/McpServer.cpp
}

# Game controllers: SDL 2 (zlib license), optional. Without it, MapMap is built and works as
# before, without game controllers. HAVE_GAMEPAD is passed to both the compiler and moc, like
# HAVE_MCP. Homebrew gives SDL 2 for the processor of the machine only: a macOS build for
# several processors at once (QMAKE_APPLE_DEVICE_ARCHS) is made without it.
macx:count(QMAKE_APPLE_DEVICE_ARCHS, 1, >) {
  message("Building for several processors — game controllers disabled")
} else:packagesExist(sdl2) {
  CONFIG += link_pkgconfig
  PKGCONFIG += sdl2
  DEFINES += HAVE_GAMEPAD
  HEADERS += $$PWD/GamepadInterface.h
  SOURCES += $$PWD/GamepadInterface.cpp
  message("SDL 2 found — game controllers enabled")
} else {
  message("SDL 2 not found — game controllers disabled")
}

# OSC support:
INCLUDEPATH += $$PWD/qosc
INCLUDEPATH += $$PWD/qosc/contrib/packosc

SOURCES += \
    $$PWD/qosc/contrib/oscpack/OscOutboundPacketStream.cpp \
    $$PWD/qosc/contrib/oscpack/OscPrintReceivedElements.cpp \
    $$PWD/qosc/contrib/oscpack/OscReceivedElements.cpp \
    $$PWD/qosc/contrib/oscpack/OscTypes.cpp \
    $$PWD/qosc/oscreceiver.cpp \
    $$PWD/qosc/oscsender.cpp

HEADERS += \
    $$PWD/qosc/contrib/oscpack/MessageMappingOscPacketListener.h \
    $$PWD/qosc/contrib/oscpack/OscException.h \
    $$PWD/qosc/contrib/oscpack/OscHostEndianness.h \
    $$PWD/qosc/contrib/oscpack/OscOutboundPacketStream.h \
    $$PWD/qosc/contrib/oscpack/OscPacketListener.h \
    $$PWD/qosc/contrib/oscpack/OscPrintReceivedElements.h \
    $$PWD/qosc/contrib/oscpack/OscReceivedElements.h \
    $$PWD/qosc/contrib/oscpack/OscTypes.h \
    $$PWD/qosc/oscreceiver.h \
    $$PWD/qosc/oscsender.h

# MIDI support: RtMidi (MIT-style license), copied in third_party/rtmidi/.
# It talks to CoreMIDI on macOS, ALSA on Linux and the Windows Multimedia API.
RTMIDI_DIR = $$PWD/../../third_party/rtmidi
INCLUDEPATH += $$RTMIDI_DIR
HEADERS += $$RTMIDI_DIR/RtMidi.h
SOURCES += $$RTMIDI_DIR/RtMidi.cpp
macx {
  # __MACOSX_CORE__ is defined for every file by src.pri.
  LIBS += -framework CoreMIDI -framework CoreAudio -framework CoreFoundation
}
unix:!macx {
  DEFINES += __LINUX_ALSA__
  LIBS += -lasound -lpthread
}
win32 {
  DEFINES += __WINDOWS_MM__
  LIBS += -lwinmm
}
