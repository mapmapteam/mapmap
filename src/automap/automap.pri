include(../src.pri)

# The automatic mapping with a camera: the scan with structured light, and
# what is computed from it. The calculations have no interface, to be tested
# on scenes computed by the tests.
HEADERS += $$PWD/AutoMapFrameSource.h \
    $$PWD/AutoMapScan.h \
    $$PWD/ContourSimplifier.h \
    $$PWD/Correspondence.h \
    $$PWD/FaceFinder.h \
    $$PWD/FaceMatcher.h \
    $$PWD/GrayCodeDecoder.h \
    $$PWD/GrayCodePattern.h \
    $$PWD/PlaneSegmenter.h \
    $$PWD/SyntheticScene.h

SOURCES += $$PWD/AutoMapFrameSource.cpp \
    $$PWD/AutoMapScan.cpp \
    $$PWD/ContourSimplifier.cpp \
    $$PWD/Correspondence.cpp \
    $$PWD/FaceFinder.cpp \
    $$PWD/FaceMatcher.cpp \
    $$PWD/GrayCodeDecoder.cpp \
    $$PWD/GrayCodePattern.cpp \
    $$PWD/PlaneSegmenter.cpp \
    $$PWD/SyntheticScene.cpp
