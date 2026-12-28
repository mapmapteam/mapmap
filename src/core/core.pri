
include(../src.pri)

HEADERS += $$PWD/BlendMode.h \
    $$PWD/Commands.h \
    $$PWD/CameraImpl.h \
    $$PWD/Effect.h \
    $$PWD/EffectRenderer.h \
    $$PWD/EffectTypes.h \
    $$PWD/Element.h \
    $$PWD/FrameCounter.h \
    $$PWD/FrameStats.h \
    $$PWD/MediaCues.h \
    $$PWD/Generator.h \
    $$PWD/IsfShader.h \
    $$PWD/IsfExpression.h \
    $$PWD/Phase.h \
    $$PWD/ShaderLibrary.h \
    $$PWD/IsfGenerator.h \
    $$PWD/IsfUniforms.h \
    $$PWD/Generators.h \
    $$PWD/TextGenerator.h \
    $$PWD/GamepadEvent.h \
    $$PWD/IntermediateImage.h \
    $$PWD/PassImages.h \
    $$PWD/SimulationClock.h \
    $$PWD/FloatImages.h \
    $$PWD/Group.h \
    $$PWD/Layer.h \
    $$PWD/Link.h \
    $$PWD/MappingManager.h \
    $$PWD/Maths.h \
    $$PWD/MidiMessage.h \
    $$PWD/MetaObjectRegistry.h \
    $$PWD/MM.h \
    $$PWD/LegacyPatterns.h \
    $$PWD/PendingSource.h \
    $$PWD/Source.h \
    $$PWD/SourceTypes.h \
    $$PWD/ProjectLabels.h \
    $$PWD/ProjectTypes.h \
    $$PWD/ProjectReader.h \
    $$PWD/ProjectWriter.h \
    $$PWD/RecoveryPolicy.h \
    $$PWD/RecoveryStore.h \
    $$PWD/Serializable.h \
    $$PWD/Setting.h \
    $$PWD/SettingJson.h \
    $$PWD/ShapeGeometry.h \
    $$PWD/ShapeRenderer.h \
    $$PWD/UidAllocator.h \
    $$PWD/VideoImpl.h \
    $$PWD/VideoPlayerImpl.h \
    $$PWD/YuvTexture.h \
    $$PWD/Util.h

SOURCES += $$PWD/Commands.cpp \
    $$PWD/CameraImpl.cpp \
    $$PWD/Effect.cpp \
    $$PWD/EffectRenderer.cpp \
    $$PWD/EffectTypes.cpp \
    $$PWD/Element.cpp \
    $$PWD/FrameCounter.cpp \
    $$PWD/FrameStats.cpp \
    $$PWD/MediaCues.cpp \
    $$PWD/Generator.cpp \
    $$PWD/IsfShader.cpp \
    $$PWD/IsfExpression.cpp \
    $$PWD/Phase.cpp \
    $$PWD/ShaderLibrary.cpp \
    $$PWD/ShaderStrings.cpp \
    $$PWD/IsfGenerator.cpp \
    $$PWD/IsfUniforms.cpp \
    $$PWD/Generators.cpp \
    $$PWD/TextGenerator.cpp \
    $$PWD/GamepadEvent.cpp \
    $$PWD/IntermediateImage.cpp \
    $$PWD/PassImages.cpp \
    $$PWD/SimulationClock.cpp \
    $$PWD/FloatImages.cpp \
    $$PWD/Group.cpp \
    $$PWD/BlendMode.cpp \
    $$PWD/Layer.cpp \
    $$PWD/Link.cpp \
    $$PWD/MoveLayerCommand.cpp \
    $$PWD/StackChangeCommand.cpp \
    $$PWD/MappingManager.cpp \
    $$PWD/MetaObjectRegistry.cpp \
    $$PWD/MidiMessage.cpp \
    $$PWD/MetaObjectRegistryBuiltins.cpp \
    $$PWD/MM.cpp \
    $$PWD/LegacyPatterns.cpp \
    $$PWD/PendingSource.cpp \
    $$PWD/Source.cpp \
    $$PWD/SourceTypes.cpp \
    $$PWD/ProjectLabels.cpp \
    $$PWD/ProjectTypes.cpp \
    $$PWD/ProjectReader.cpp \
    $$PWD/ProjectWriter.cpp \
    $$PWD/RecoveryPolicy.cpp \
    $$PWD/RecoveryStore.cpp \
    $$PWD/Serializable.cpp \
    $$PWD/Setting.cpp \
    $$PWD/SettingJson.cpp \
    $$PWD/ShapeGeometry.cpp \
    $$PWD/ShapeRenderer.cpp \
    $$PWD/UidAllocator.cpp \
    $$PWD/VideoImpl.cpp \
    $$PWD/VideoPlayerImpl.cpp \
    $$PWD/YuvTexture.cpp \
    $$PWD/Util.cpp

# Syphon (macOS-only) inter-application video sharing.
macx {
    HEADERS += $$PWD/Syphon.h $$PWD/SyphonOutput.h
    OBJECTIVE_SOURCES += $$PWD/SyphonImpl.mm $$PWD/SyphonServerImpl.mm
}
