include(../src.pri)

# The automatic mapping with a camera: the scan with structured light, and
# what is computed from it. The calculations have no interface, to be tested
# on scenes computed by the tests.
HEADERS += $$PWD/AutoMapFrameSource.h \
    $$PWD/AutoMapScan.h \
    $$PWD/Correspondence.h \
    $$PWD/GrayCodeDecoder.h \
    $$PWD/GrayCodePattern.h \
    $$PWD/SyntheticScene.h

SOURCES += $$PWD/AutoMapFrameSource.cpp \
    $$PWD/AutoMapScan.cpp \
    $$PWD/Correspondence.cpp \
    $$PWD/GrayCodeDecoder.cpp \
    $$PWD/GrayCodePattern.cpp \
    $$PWD/SyntheticScene.cpp
