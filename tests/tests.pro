QT += testlib
QT += core gui widgets opengl openglwidgets multimedia multimediawidgets network

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = mapmap_tests

DEFINES += UNICODE QT_THREAD_SUPPORT QT_CORE_LIB QT_GUI_LIB QT_MESSAGELOGCONTEXT
unix:!macx: DEFINES += UNIX
win32: LIBS += -lopengl32
macx: LIBS += -framework CoreFoundation
# The moves of the mouse (see CanvasOverlay), and the numbers macOS gives the displays, read by OutputScreen.
macx {
  HEADERS += $$PWD/../src/gui/MacMouseMonitor.h $$PWD/../src/gui/MacScreen.h
  OBJECTIVE_SOURCES += $$PWD/../src/gui/MacMouseMonitor.mm $$PWD/../src/gui/MacScreen.mm
  LIBS += -framework CoreGraphics -framework AppKit
}
macx: DEFINES += GL_SILENCE_DEPRECATION

CORE    = $$PWD/../src/core
SHAPE   = $$PWD/../src/shape
CONTROL = $$PWD/../src/control
GUI     = $$PWD/../src/gui
AUTOMAP = $$PWD/../src/automap

INCLUDEPATH += $$CORE $$SHAPE $$CONTROL $$GUI $$GUI/inspector $$AUTOMAP

# Production sources under test plus the minimal set of dependencies they
# need to link. We deliberately avoid pulling in the whole core/shape .pri
# files because some core sources (Commands, ...) depend on the GUI, which is
# out of scope for these unit tests. The model (sources, layers,
# MappingManager) and the project reader/writer have no GUI dependency.
HEADERS += \
    $$CORE/MM.h \
    $$CORE/Maths.h \
    $$CORE/MidiMessage.h \
    $$CORE/GamepadEvent.h \
    $$CORE/Util.h \
    $$CORE/ShapeGeometry.h \
    $$CORE/ShapeRenderer.h \
    $$CORE/FrameStats.h \
    $$CORE/MediaCues.h \
    $$CORE/FrameCounter.h \
    $$CORE/IntermediateImage.h \
    $$CORE/Generator.h \
    $$CORE/IsfShader.h \
    $$CORE/Phase.h \
    $$CORE/ShaderLibrary.h \
    $$CORE/IsfGenerator.h \
    $$CORE/IsfUniforms.h \
    $$CORE/Effect.h \
    $$CORE/EffectRenderer.h \
    $$CORE/EffectTypes.h \
    $$CORE/Generators.h \
    $$CORE/TextGenerator.h \
    $$CORE/LegacyPatterns.h \
    $$CORE/PendingSource.h \
    $$CORE/Serializable.h \
    $$CORE/Setting.h \
    $$CORE/SettingJson.h \
    $$CORE/ProjectLabels.h \
    $$CORE/ProjectTypes.h \
    $$CORE/UidAllocator.h \
    $$CORE/Element.h \
    $$CORE/MetaObjectRegistry.h \
    $$CORE/Source.h \
    $$CORE/SourceTypes.h \
    $$SHAPE/Shape.h \
    $$SHAPE/Polygon.h \
    $$SHAPE/Triangle.h \
    $$SHAPE/Quad.h \
    $$SHAPE/Mesh.h \
    $$SHAPE/Ellipse.h \
    $$SHAPE/Path.h \
    $$SHAPE/PathDrawing.h \
    $$SHAPE/Shapes.h \
    $$SHAPE/ShapeHandles.h \
    $$SHAPE/VertexOrder.h \
    $$GUI/AddSourceActions.h \
    $$GUI/DragMotion.h \
    $$GUI/EditorKeys.h \
    $$GUI/HandleModeChoice.h \
    $$GUI/WheelNavigation.h \
    $$GUI/LearnMode.h \
    $$GUI/LinkKeys.h \
    $$GUI/LinksWindow.h \
    $$GUI/VertexArrowKeys.h \
    $$GUI/LayerItemDelegate.h \
    $$GUI/LayerTreeModel.h \
    $$GUI/EffectInspector.h \
    $$GUI/BottomPanel.h \
    $$GUI/CueBar.h \
    $$GUI/CuePanel.h \
    $$GUI/PanelsShown.h \
    $$GUI/SourceItemDelegate.h \
    $$GUI/SourceListItem.h \
    $$GUI/SourceTreeWidget.h \
    $$GUI/EffectDrag.h \
    $$GUI/LevelSlider.h \
    $$GUI/OutputScreen.h \
    $$CONTROL/OscAction.h \
    $$CONTROL/RemoteSettingWrite.h \
    $$CORE/VideoImpl.h \
    $$CORE/VideoPlayerImpl.h \
    $$CORE/YuvTexture.h \
    $$CORE/CameraImpl.h \
    $$CORE/Group.h \
    $$CORE/BlendMode.h \
    $$CORE/Layer.h \
    $$CORE/Link.h \
    $$CORE/MappingManager.h \
    $$CORE/ProjectReader.h \
    $$CORE/ProjectWriter.h \
    $$CORE/RecoveryPolicy.h \
    $$CORE/RecoveryStore.h \
    TestMaths.h \
    TestUtil.h \
    TestFrameStats.h \
    TestMediaCues.h \
    TestUidAllocator.h \
    TestMcpAccess.h \
    $$CONTROL/McpAccess.h \
    TestShape.h \
    TestShapeGeometry.h \
    TestShapeRenderer.h \
    TestGenerators.h \
    TestTextGenerator.h \
    TestCanvasOverlay.h \
    TestEditorKeys.h \
    TestVertexArrowKeys.h \
    TestWheelNavigation.h \
    TestLevelSlider.h \
    TestOsc.h \
    TestFileVersion.h \
    TestVideo.h \
    TestCameraSource.h \
    TestMappingManager.h \
    TestProjectRoundTrip.h \
    TestProjectTypes.h \
    TestSettings.h \
    TestSettingFormat.h \
    TestInspector.h \
    TestLinks.h \
    TestLinkKeys.h \
    TestMidi.h \
    TestGamepad.h \
    TestMidiLinks.h \
    TestSourceTypes.h \
    TestIsfShader.h \
    TestLayerTree.h \
    TestEffects.h \
    TestOutputScreen.h \
    TestTranslations.h \
    TestAutoMap.h \
    TestRecovery.h

SOURCES += \
    $$CORE/MM.cpp \
    $$CORE/MidiMessage.cpp \
    $$CORE/GamepadEvent.cpp \
    $$CORE/Util.cpp \
    $$CORE/ShapeGeometry.cpp \
    $$CORE/ShapeRenderer.cpp \
    $$CORE/FrameStats.cpp \
    $$CORE/MediaCues.cpp \
    $$CORE/FrameCounter.cpp \
    $$CORE/IntermediateImage.cpp \
    $$CORE/Generator.cpp \
    $$CORE/IsfShader.cpp \
    $$CORE/Phase.cpp \
    $$CORE/ShaderLibrary.cpp \
    $$CORE/ShaderStrings.cpp \
    $$CORE/IsfGenerator.cpp \
    $$CORE/IsfUniforms.cpp \
    $$CORE/Effect.cpp \
    $$CORE/EffectRenderer.cpp \
    $$CORE/EffectTypes.cpp \
    $$CORE/Generators.cpp \
    $$CORE/TextGenerator.cpp \
    $$CORE/LegacyPatterns.cpp \
    $$CORE/PendingSource.cpp \
    $$CORE/Serializable.cpp \
    $$CORE/Setting.cpp \
    $$CORE/SettingJson.cpp \
    $$CORE/ProjectLabels.cpp \
    $$CORE/ProjectTypes.cpp \
    $$CORE/UidAllocator.cpp \
    $$CORE/Element.cpp \
    $$CORE/MetaObjectRegistry.cpp \
    $$CORE/Source.cpp \
    $$CORE/SourceTypes.cpp \
    $$SHAPE/Shape.cpp \
    $$SHAPE/Polygon.cpp \
    $$SHAPE/Mesh.cpp \
    $$SHAPE/Ellipse.cpp \
    $$SHAPE/Path.cpp \
    $$SHAPE/PathDrawing.cpp \
    $$SHAPE/ShapeHandles.cpp \
    $$SHAPE/VertexOrder.cpp \
    $$GUI/AddSourceActions.cpp \
    $$GUI/DragMotion.cpp \
    $$GUI/EditorKeys.cpp \
    $$GUI/HandleModeChoice.cpp \
    $$GUI/WheelNavigation.cpp \
    $$GUI/LearnMode.cpp \
    $$GUI/LinkKeys.cpp \
    $$GUI/LinksWindow.cpp \
    $$GUI/VertexArrowKeys.cpp \
    $$GUI/LayerItemDelegate.cpp \
    $$GUI/LayerTreeModel.cpp \
    $$GUI/EffectInspector.cpp \
    $$GUI/BottomPanel.cpp \
    $$GUI/CueBar.cpp \
    $$GUI/CuePanel.cpp \
    $$GUI/SourceItemDelegate.cpp \
    $$GUI/SourceListItem.cpp \
    $$GUI/SourceTreeWidget.cpp \
    $$GUI/EffectDrag.cpp \
    $$GUI/LevelSlider.cpp \
    $$GUI/OutputScreen.cpp \
    $$CONTROL/OscAction.cpp \
    $$CONTROL/RemoteSettingWrite.cpp \
    $$CORE/VideoImpl.cpp \
    $$CORE/VideoPlayerImpl.cpp \
    $$CORE/YuvTexture.cpp \
    $$CORE/CameraImpl.cpp \
    $$CORE/Group.cpp \
    $$CORE/BlendMode.cpp \
    $$CORE/Layer.cpp \
    $$CORE/Link.cpp \
    $$CORE/MoveLayerCommand.cpp \
    $$CORE/StackChangeCommand.cpp \
    $$CORE/MappingManager.cpp \
    $$CORE/ProjectReader.cpp \
    $$CORE/ProjectWriter.cpp \
    $$CORE/RecoveryPolicy.cpp \
    $$CORE/RecoveryStore.cpp \
    $$CORE/MetaObjectRegistryBuiltins.cpp \
    main.cpp \
    TestMaths.cpp \
    TestUtil.cpp \
    TestFrameStats.cpp \
    TestMediaCues.cpp \
    TestUidAllocator.cpp \
    TestMcpAccess.cpp \
    $$CONTROL/McpAccess.cpp \
    TestShape.cpp \
    TestShapeGeometry.cpp \
    TestShapeRenderer.cpp \
    TestGenerators.cpp \
    TestTextGenerator.cpp \
    TestCanvasOverlay.cpp \
    TestEditorKeys.cpp \
    TestVertexArrowKeys.cpp \
    TestWheelNavigation.cpp \
    TestLevelSlider.cpp \
    TestOsc.cpp \
    TestFileVersion.cpp \
    TestVideo.cpp \
    TestCameraSource.cpp \
    TestMappingManager.cpp \
    TestProjectRoundTrip.cpp \
    TestProjectTypes.cpp \
    TestSettings.cpp \
    TestSettingFormat.cpp \
    TestInspector.cpp \
    TestLinks.cpp \
    TestLinkKeys.cpp \
    TestMidi.cpp \
    TestGamepad.cpp \
    TestMidiLinks.cpp \
    TestSourceTypes.cpp \
    TestIsfShader.cpp \
    TestLayerTree.cpp \
    TestEffects.cpp \
    TestOutputScreen.cpp \
    TestTranslations.cpp \
    TestAutoMap.cpp \
    TestRecovery.cpp

# The scan with structured light and the faces found from it: everything but the dialog.
HEADERS += $$AUTOMAP/AutoMapFrameSource.h $$AUTOMAP/AutoMapScan.h $$AUTOMAP/ContourSimplifier.h \
    $$AUTOMAP/Correspondence.h $$AUTOMAP/FaceFinder.h $$AUTOMAP/FaceMatcher.h $$AUTOMAP/GrayCodeDecoder.h \
    $$AUTOMAP/GrayCodePattern.h $$AUTOMAP/PlaneSegmenter.h $$AUTOMAP/SyntheticScene.h
SOURCES += $$AUTOMAP/AutoMapFrameSource.cpp $$AUTOMAP/AutoMapScan.cpp $$AUTOMAP/ContourSimplifier.cpp \
    $$AUTOMAP/Correspondence.cpp $$AUTOMAP/FaceFinder.cpp $$AUTOMAP/FaceMatcher.cpp $$AUTOMAP/GrayCodeDecoder.cpp \
    $$AUTOMAP/GrayCodePattern.cpp $$AUTOMAP/PlaneSegmenter.cpp $$AUTOMAP/SyntheticScene.cpp

# The inspector.
HEADERS += $$GUI/inspector/SettingFormat.h $$GUI/inspector/SettingControl.h $$GUI/inspector/ChoiceChips.h \
    $$GUI/inspector/ColorPicker.h $$GUI/inspector/FontControl.h $$GUI/inspector/Inspector.h
# The canvases, whose colors the color picker reads.
HEADERS += $$GUI/CanvasOverlay.h $$GUI/CanvasWindow.h
SOURCES += $$GUI/CanvasOverlay.cpp $$GUI/CanvasWindow.cpp
SOURCES += $$GUI/inspector/SettingFormat.cpp $$GUI/inspector/SettingControl.cpp $$GUI/inspector/ChoiceChips.cpp \
    $$GUI/inspector/ColorPicker.cpp $$GUI/inspector/FontControl.cpp $$GUI/inspector/Inspector.cpp

# Projects read by TestProjectRoundTrip.
DEFINES += MAPMAP_TEST_FIXTURES_DIR=\\\"$$PWD/fixtures\\\"
# The lists of languages, read from the sources by TestTranslations.
DEFINES += MAPMAP_SOURCE_DIR=\\\"$$PWD/..\\\"
# The fonts that the Text generator offers first (see TextGenerator).
RESOURCES += $$PWD/../resources/fonts.qrc
# The shipped shaders, read from the sources.
DEFINES += MAPMAP_SHADERS_SOURCE_DIR=\\\"$$PWD/../resources/shaders\\\"

# The reception of MIDI, with RtMidi (see src/control/control.pri).
RTMIDI_DIR = $$PWD/../third_party/rtmidi
INCLUDEPATH += $$RTMIDI_DIR
HEADERS += $$CONTROL/MidiInterface.h $$RTMIDI_DIR/RtMidi.h
SOURCES += $$CONTROL/MidiInterface.cpp $$RTMIDI_DIR/RtMidi.cpp
macx {
  DEFINES += __MACOSX_CORE__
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
