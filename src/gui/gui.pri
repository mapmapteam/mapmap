
include(../src.pri)

HEADERS += $$PWD/AboutDialog.h \
    $$PWD/AutoMappingDialog.h \
    $$PWD/AddSourceActions.h \
    $$PWD/CanvasOverlay.h \
    $$PWD/CanvasWindow.h \
    $$PWD/ConsoleWindow.h \
    $$PWD/GuiForward.h \
    $$PWD/FreeShapeTool.h \
    $$PWD/DragMotion.h \
    $$PWD/EditorKeys.h \
    $$PWD/HandleModeChoice.h \
    $$PWD/LearnMode.h \
    $$PWD/LinkKeys.h \
    $$PWD/LinksWindow.h \
    $$PWD/MainWindow.h \
    $$PWD/MapperGLCanvas.h \
    $$PWD/MapperGLCanvasToolbar.h \
    $$PWD/LayerGui.h \
    $$PWD/LayerItemDelegate.h \
    $$PWD/LayerTreeModel.h \
    $$PWD/EffectInspector.h \
    $$PWD/SourceItemDelegate.h \
    $$PWD/SourceListItem.h \
    $$PWD/SourceTreeWidget.h \
    $$PWD/EffectDrag.h \
    $$PWD/OutputGLCanvas.h \
    $$PWD/OutputGLWindow.h \
    $$PWD/OutputResolutionEditor.h \
    $$PWD/OutputScreen.h \
    $$PWD/SourceGui.h \
    $$PWD/BottomPanel.h \
    $$PWD/CueBar.h \
    $$PWD/CuePanel.h \
    $$PWD/PanelsShown.h \
    $$PWD/PreferenceDialog.h \
    $$PWD/ShapeControlPainter.h \
    $$PWD/ShapeGraphicsItem.h \
    $$PWD/ShortcutWindow.h \
    $$PWD/VertexArrowKeys.h \
    $$PWD/LevelSlider.h \
    $$PWD/ControlZone.h \
    $$PWD/WelcomeDialog.h \
    $$PWD/WheelNavigation.h \
    $$PWD/ProjectRecovery.h \
    $$PWD/RecoveryDialog.h \
    $$PWD/inspector/ColorPicker.h \
    $$PWD/inspector/FontControl.h \
    $$PWD/inspector/Inspector.h \
    $$PWD/inspector/SettingControl.h \
    $$PWD/inspector/ChoiceChips.h \
    $$PWD/inspector/SettingFormat.h

SOURCES += $$PWD/AboutDialog.cpp \
    $$PWD/AutoMappingDialog.cpp \
    $$PWD/AddSourceActions.cpp \
    $$PWD/CanvasOverlay.cpp \
    $$PWD/CanvasWindow.cpp \
    $$PWD/ConsoleWindow.cpp \
    $$PWD/FreeShapeTool.cpp \
    $$PWD/DragMotion.cpp \
    $$PWD/EditorKeys.cpp \
    $$PWD/HandleModeChoice.cpp \
    $$PWD/LearnMode.cpp \
    $$PWD/LinkKeys.cpp \
    $$PWD/LinksWindow.cpp \
    $$PWD/MainWindow.cpp \
    $$PWD/MapperGLCanvas.cpp \
    $$PWD/MapperGLCanvasToolbar.cpp \
    $$PWD/LayerGui.cpp \
    $$PWD/LayerItemDelegate.cpp \
    $$PWD/LayerTreeModel.cpp \
    $$PWD/EffectInspector.cpp \
    $$PWD/SourceItemDelegate.cpp \
    $$PWD/SourceListItem.cpp \
    $$PWD/SourceTreeWidget.cpp \
    $$PWD/EffectDrag.cpp \
    $$PWD/OutputGLCanvas.cpp \
    $$PWD/OutputGLWindow.cpp \
    $$PWD/OutputResolutionEditor.cpp \
    $$PWD/OutputScreen.cpp \
    $$PWD/SourceGui.cpp \
    $$PWD/BottomPanel.cpp \
    $$PWD/CueBar.cpp \
    $$PWD/CuePanel.cpp \
    $$PWD/PreferenceDialog.cpp \
    $$PWD/ShapeControlPainter.cpp \
    $$PWD/ShapeGraphicsItem.cpp \
    $$PWD/ShortcutWindow.cpp \
    $$PWD/VertexArrowKeys.cpp \
    $$PWD/LevelSlider.cpp \
    $$PWD/ControlZone.cpp \
    $$PWD/WelcomeDialog.cpp \
    $$PWD/WheelNavigation.cpp \
    $$PWD/ProjectRecovery.cpp \
    $$PWD/RecoveryDialog.cpp \
    $$PWD/inspector/ColorPicker.cpp \
    $$PWD/inspector/FontControl.cpp \
    $$PWD/inspector/Inspector.cpp \
    $$PWD/inspector/SettingControl.cpp \
    $$PWD/inspector/ChoiceChips.cpp \
    $$PWD/inspector/SettingFormat.cpp

# Syphon source picker, hiding the mouse cursor, following it, and covering the menu bar (macOS-only).
macx {
    HEADERS += $$PWD/SyphonServerDialog.h $$PWD/MacCursor.h $$PWD/MacMouseMonitor.h $$PWD/MacScreen.h $$PWD/MacWindowLevel.h
    SOURCES += $$PWD/SyphonServerDialog.cpp
    OBJECTIVE_SOURCES += $$PWD/MacCursor.mm $$PWD/MacMouseMonitor.mm $$PWD/MacScreen.mm $$PWD/MacWindowLevel.mm
}
