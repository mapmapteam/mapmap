CONFIG += qt
# A debug version is built, unless a release version is asked for on the
# command line: qmake mapmap.pro CONFIG+=release
# qmake reads the command line before this file: adding "debug" here without
# this test would override the request and build an unoptimized program.
!contains(QMAKE_ARGS, "CONFIG+=release"): CONFIG += debug
CONFIG += c++17

TEMPLATE = app

# Always use major.minor.micro version number format (kept numeric so bundle
# and library versioning stay valid).
VERSION = 1.0.0
# Human-facing version shown in-app (About box, window title, app version).
# Single source of truth for MM::VERSION, injected via DEFINES below.
MAPMAP_VERSION = 1.0.0-beta.2
TARGET = mapmap

DEFINES += UNICODE QT_THREAD_SUPPORT QT_CORE_LIB QT_GUI_LIB QT_MESSAGELOGCONTEXT
DEFINES += MAPMAP_VERSION_STRING=\\\"$$MAPMAP_VERSION\\\"

include(src/core/core.pri)
include(src/shape/shape.pri)
include(src/automap/automap.pri)
include(src/gui/gui.pri)
include(src/control/control.pri)
include(src/app/app.pri)

TRANSLATIONS += \
    translations/mapmap_ar.ts \
    translations/mapmap_de.ts \
    translations/mapmap_en.ts \
    translations/mapmap_es.ts \
    translations/mapmap_fr.ts \
    translations/mapmap_hi.ts \
    translations/mapmap_pt.ts \
    translations/mapmap_ru.ts \
    translations/mapmap_zh_CN.ts \
    translations/mapmap_zh_TW.ts

RESOURCES = \
    main.qrc \
    translations/translation.qrc \
    docs/documentation.qrc \
    resources/interface.qrc \
    resources/fonts.qrc \
    resources/shaders.qrc

# Manage lrelease (for translations)
isEmpty(QMAKE_LRELEASE) {
    win32: {
        QMAKE_LRELEASE = $$[QT_INSTALL_BINS]\lrelease.exe
    }
    !win32:
        QMAKE_LRELEASE = $$[QT_INSTALL_BINS]/lrelease
}
updateqm.input = TRANSLATIONS
updateqm.output = ${QMAKE_FILE_PATH}/${QMAKE_FILE_BASE}.qm
updateqm.commands = $$QMAKE_LRELEASE ${QMAKE_FILE_IN} -qm ${QMAKE_FILE_PATH}/${QMAKE_FILE_BASE}.qm
updateqm.CONFIG += no_link
QMAKE_EXTRA_COMPILERS += updateqm
PRE_TARGETDEPS += compiler_updateqm_make_all
for(ts, TRANSLATIONS): translation_inputs += $$system_quote($$system_path($$absolute_path($$ts, $$PWD)))
system($$system_quote($$QMAKE_LRELEASE) $$translation_inputs)

## Add the docs target:
#docs.depends = $(HEADERS) $(SOURCES)
#docs.commands = (cat Doxyfile; echo "INPUT = $?") | doxygen -
#QMAKE_EXTRA_TARGETS += docs

# Linux-specific:
unix:!macx {
    QMAKE_CXXFLAGS += -Wno-expansion-to-defined
}

CONFIG -= qtquickcompiler

unix:macx {
    CONFIG += sdk_no_version_check

    # The shipped shaders, in the bundle, where the user can edit them (see ShaderLibrary).
    SHIPPED_SHADERS.files = $$files($$PWD/resources/shaders/*.fs) $$PWD/resources/shaders/CREDITS.md
    SHIPPED_SHADERS.path = Contents/Resources/shaders
    QMAKE_BUNDLE_DATA += SHIPPED_SHADERS
}

# Adds the tarball target
tarball.target = mapmap-$${MAPMAP_VERSION}.tar.gz
tarball.commands = git archive --format=tar.gz -9 --prefix=mapmap-$${MAPMAP_VERSION}/ --output=mapmap-$${MAPMAP_VERSION}.tar.gz HEAD
tarball.depends = .git
QMAKE_EXTRA_TARGETS += tarball

# Show various messages
message("MapMap version: $${VERSION}")
# message("Qt version: $$[QT_VERSION]")
# message("LIBS: $${LIBS}")
# message("PKGCONFIG: $${PKGCONFIG}")
# message("The project contains the following files: $${SOURCES} $${HEADERS}}")
# message("To create a tarball, run `make tarball`")
# message("To build the documentation, run `make docs`")
