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
  HEADERS += $$PWD/McpServer.h
  SOURCES += $$PWD/McpServer.cpp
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
