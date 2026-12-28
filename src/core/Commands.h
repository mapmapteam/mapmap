/*
 * Commands.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2014-2019 Dame Diongue
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef COMMANDS_H_
#define COMMANDS_H_

#include <QUndoCommand>
#include "MM.h"
#include "Effect.h"
#include "Link.h"
#include "ShapeHandles.h"
#include "MappingManager.h"
#include "Path.h"

namespace mmp {

enum CommandId {
  CMD_KEY_MOVE_VERTEX,
  CMD_MOUSE_MOVE_VERTEX,
  CMD_KEY_TRANSLATE_SHAPE,
  CMD_MOUSE_TRANSLATE_SHAPE,
  CMD_KEY_SCALE_ROTATE_SHAPE,
  CMD_MOUSE_SCALE_ROTATE_SHAPE,
  CMD_KEY_FLIP_SHAPE,
  CMD_MOUSE_FLIP_SHAPE,
  CMD_KEY_ROTATE_SHAPE,
  CMD_MOUSE_ROTATE_SHAPE,
};

class MainWindow;
class MappingManager;
class MapperGLCanvas;

class AddSourceCommand : public QUndoCommand
{
public:
  explicit AddSourceCommand(MainWindow *mainWindow, uid sourceId, const QIcon &icon, const QString &name, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE;
  void redo() Q_DECL_OVERRIDE;

private:
  MainWindow *_mainWindow;
  Source::ptr _source;
  uid _sourceId;
  QIcon _icon;
  QString _name;
};

class AddLayerCommand : public QUndoCommand
{
public:
  /**
   * Adds the layer to the window, unless shown is true: the layer was already shown, while it
   * was drawn, and the command only puts it in the undo history.
   */
  explicit AddLayerCommand(MainWindow *mainWindow, uid layerId, bool shown = false, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE;
  void redo() Q_DECL_OVERRIDE;

private:
  MainWindow *_mainWindow;
  Layer::ptr _layer;
  uid _layerId;
  // True until the first redo when the layer was already shown.
  bool _shown;
};

class DuplicateLayerCommand : public AddLayerCommand
{
public:
  explicit DuplicateLayerCommand(MainWindow *mainWindow, uid cloneId, QUndoCommand *parent = 0);

};

class TransformShapeCommand : public QUndoCommand
{
public:
  enum TransformShapeOption {
    STEP,
    FREE,
    RELEASE,
    /// One step of its own in the undo history, never merged with another.
    SINGLE,
  };
  /// Whether restoring the snapshot moves the entire shape or edits its outline.
  enum GeometryChange { WholeShape, Vertex };

  /// Captures the current shape from the canvas for undoing a move or a vertex edit.
  TransformShapeCommand(MapperGLCanvas* canvas, TransformShapeOption option, QUndoCommand *parent = 0,
                        GeometryChange change = WholeShape);

  virtual void undo();
  virtual void redo();
  virtual bool mergeWith(const QUndoCommand* other);

protected:
  // Perform the actual transformation on the shape.
  virtual void _doTransform(MShape::ptr shape) = 0;

  // Information pertaining to the shape context.
  MapperGLCanvas* _canvas;
  QWeakPointer<MShape> _shape;

  // Did we use keys to move that vertex?
  int _option;

  // Clone of the original shape used for undoing purposes.
  MShape::ptr _originalShape;

private:
  const GeometryChange _change;
};

/**
 * Takes back a drag that is not finished: pushed during the drag, it merges with the steps of
 * the drag, puts back what they changed, and leaves nothing in the undo history.
 */
class CancelDragCommand : public QUndoCommand
{
public:
  /// Cancels the drag whose commands have this id (see CommandId and EditFreeShapeCommand).
  explicit CancelDragCommand(int dragId);

  int id() const override { return _dragId; }
  /// Changes nothing; the command is not kept when it finds no drag to cancel.
  void redo() override;

private:
  int _dragId;
};

/**
 * Moves a vertex of a shape. During a drag with the mouse, the vertex is moved
 * from the shape as it was when the drag started (initialShape), so that the
 * result only depends on where the drag ends: moving the center of an ellipse
 * in perspective, for one, does not give the same shape along two different
 * paths. Without an initial shape (arrow keys), the vertex is moved from the
 * shape as it is. Redoing the command gives back the shape it made.
 */
class MoveVertexCommand : public TransformShapeCommand
{
public:
  MoveVertexCommand(MapperGLCanvas* canvas, TransformShapeOption option, int activeVertex, const QPointF &point,
                    const MShape::ptr& initialShape = MShape::ptr(), QUndoCommand *parent = 0);

  int id() const;
  bool mergeWith(const QUndoCommand* other);

protected:
  // Perform the actual transformation on the shape.
  virtual void _doTransform(MShape::ptr shape);

  // Information pertaining to the moving of vertex.
  int _movedVertex;
  QPointF _vertexPosition;

  // The shape before the drag, if any, and the shape this command made.
  MShape::ptr _initialShape;
  MShape::ptr _resultShape;
};

/// Rotates and scales a shape by a transform computed from the shape as it was
/// when the drag on its handle started (initialShape). The mode at the start of
/// the drag names the command; it may change during the drag.
class ScaleRotateShapeCommand : public TransformShapeCommand
{
public:
  ScaleRotateShapeCommand(MapperGLCanvas* canvas, TransformShapeOption option, HandleMode mode,
                          const MShape::ptr& initialShape, const QTransform& transform,
                          QUndoCommand *parent = 0);

  int id() const;
  bool mergeWith(const QUndoCommand* other);

protected:
  // Perform the actual transformation on the shape.
  virtual void _doTransform(MShape::ptr shape);

  // The transform to apply and the shape before the drag.
  QTransform _transform;
  MShape::ptr _initialShape;
};

class TranslateShapeCommand : public TransformShapeCommand
{
public:
  TranslateShapeCommand(MapperGLCanvas *canvas, TransformShapeOption option, const QPointF &translation, QUndoCommand *parent = 0);

  int id() const;
  bool mergeWith(const QUndoCommand* other);

protected:
  // Perform the actual transformation on the shape.
  virtual void _doTransform(MShape::ptr shape);

private:
  QPointF _translation;
};

class FlipShapeCommand : public TransformShapeCommand
{
public:
  /// Flips the current shape of the canvas. On the input (source) canvas,
  /// this flips the image inside the layer instead of moving the shape.
  FlipShapeCommand(MapperGLCanvas* canvas, MShape::FlipDirection direction, QUndoCommand *parent = 0);

  int id() const;

protected:
  // Perform the actual transformation on the shape.
  virtual void _doTransform(MShape::ptr shape);

  // Transform applied to the original shape.
  QTransform _transform;
};

class RotateShapeCommand : public TransformShapeCommand
{
public:
  /// Rotates the current shape of the canvas. On the input (source) canvas,
  /// this rotates the image inside the layer instead of moving the shape.
  RotateShapeCommand(MapperGLCanvas* canvas, MShape::Rotation rotation, QUndoCommand *parent = 0);

  int id() const;

protected:
  // Perform the actual transformation on the shape.
  virtual void _doTransform(MShape::ptr shape);

  // Transform applied to the original shape.
  QTransform _transform;
};

class RemoveSourceCommand : public QUndoCommand
{
public:
  explicit RemoveSourceCommand(MainWindow *mainWindow, uid sourceId, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE;
  void redo() Q_DECL_OVERRIDE;

private:
  MainWindow *_mainWindow;
  Source::ptr _source;
  uid _sourceId;
  QMap<uid, Layer::ptr> _sourceLayers; // saves mappings associated with source
};

class DeleteLayerCommand : public QUndoCommand
{
public:
  explicit DeleteLayerCommand(MainWindow *mainWindow, uid layerId, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE;
  void redo() Q_DECL_OVERRIDE;

private:
  MainWindow *_mainWindow;
  Layer::ptr _layer;
  uid _layerId;
};

/// Moves a layer within its project and remembers the row to restore on undo.
class MoveLayerCommand : public QUndoCommand
{
public:
  /// Creates a command for the given layer and direction.
  MoveLayerCommand(MappingManager& manager, uid layerId, MM::MoveElement moveType);

  /// Restores the row the layer occupied before the move.
  void undo() override;
  /// Moves the layer in the requested direction.
  void redo() override;

private:
  MappingManager& _manager;
  Layer::ptr _layer;
  MM::MoveElement _moveType;
  int _fromIdx = -1;
};

/**
 * Changes the arrangement of the stack: groups made, unmade or moved, layers put in them or
 * taken out. Keeps the places before and after, as MappingManager::stack() gives them.
 */
class StackChangeCommand : public QUndoCommand
{
public:
  StackChangeCommand(MappingManager& manager, const QVector<MappingManager::StackEntry>& before,
                     const QVector<MappingManager::StackEntry>& after, const QString& text);

  void undo() override;
  void redo() override;

private:
  MappingManager& _manager;
  QVector<MappingManager::StackEntry> _before;
  QVector<MappingManager::StackEntry> _after;
};

/// Deletes a group and its layers; undo puts them back, each at its place.
class DeleteGroupCommand : public QUndoCommand
{
public:
  DeleteGroupCommand(MainWindow* mainWindow, uid groupId);

  void undo() override;
  void redo() override;

private:
  MainWindow* _mainWindow;
  uid _groupId;
  QVector<MappingManager::StackEntry> _before;
};

/**
 * Changes the output resolution of the project. Can also scale the output
 * shapes with the output frame, so that they stay at the same place in it.
 */
class SetOutputResolutionCommand : public QUndoCommand
{
public:
  SetOutputResolutionCommand(MainWindow *mainWindow, const QSize& resolution, bool scaleShapes, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE;
  void redo() Q_DECL_OVERRIDE;

private:
  // Applies a resolution and the matching output vertices.
  void _apply(const QSize& resolution, bool after);

  struct ShapeChange {
    Layer::ptr layer;
    QVector<QPointF> before;
    QVector<QPointF> after;
  };

  MainWindow *_mainWindow;
  QSize _before;
  QSize _after;
  QVector<ShapeChange> _shapeChanges;
};

/**
 * Puts an effect on a source or a layer, or takes it off, with the links to its settings.
 * The effect keeps its id: undoing a removal gives back the same effect, and its links.
 */
class EffectPlacementCommand : public QUndoCommand
{
protected:
  /**
   * @param element the kind of the element
   * @param elementId the id of the source or the layer
   * @param effect the effect
   * @param index where the effect is in the list of the element
   */
  EffectPlacementCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                         const Effect::ptr& effect, int index, QUndoCommand *parent);

  /// Puts the effect back at its index, and its links.
  void _put();

  /// Takes the effect off and keeps its links.
  void _take();

private:
  MainWindow *_mainWindow;
  LinkTarget::ElementKind _element;
  uid _elementId;
  Effect::ptr _effect;
  int _index;
  QList<Link> _links;
};

/**
 * Moves every vertex of the output shape of a layer at once: the automatic
 * mapping, made again, puts the layer of a face back on it.
 */
class SetOutputVerticesCommand : public QUndoCommand
{
public:
  /// @a vertices has one point per vertex of the output shape of the layer, in the same order.
  SetOutputVerticesCommand(MainWindow *mainWindow, uid layerId, const QVector<QPointF>& vertices,
                           QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE { _apply(_before); }
  void redo() Q_DECL_OVERRIDE { _apply(_after); }

private:
  void _apply(const QVector<QPointF>& vertices);

  MainWindow *_mainWindow;
  uid _layerId;
  QVector<QPointF> _before;
  QVector<QPointF> _after;
};

/// Adds an effect to the list of a source or a layer, at the end unless told otherwise.
class AddEffectCommand : public EffectPlacementCommand
{
public:
  /// @a index is kept within the list.
  AddEffectCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                   const Effect::ptr& effect, int index = INT_MAX, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE { _take(); }
  void redo() Q_DECL_OVERRIDE { _put(); }
};

/// Removes an effect from a source or a layer, with the links to its settings.
class RemoveEffectCommand : public EffectPlacementCommand
{
public:
  /// The effect must be in the list of the element.
  RemoveEffectCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                      const Effect::ptr& effect, int index, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE { _put(); }
  void redo() Q_DECL_OVERRIDE { _take(); }
};

/// Moves an effect within the list of a source or a layer; its links follow it.
class MoveEffectCommand : public QUndoCommand
{
public:
  /// The effect must be in the list of the element; @a to is kept within the list.
  MoveEffectCommand(MainWindow *mainWindow, LinkTarget::ElementKind element, uid elementId,
                    const Effect::ptr& effect, int to, QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE { _move(_from); }
  void redo() Q_DECL_OVERRIDE { _move(_to); }

private:
  /// Moves the effect to index in the list of its element.
  void _move(int index);

  MainWindow *_mainWindow;
  LinkTarget::ElementKind _element;
  uid _elementId;
  uid _effectId;
  int _from;
  int _to;
};

/// Moves an effect from a source or a layer to another one; its links follow it.
class MoveEffectToCommand : public QUndoCommand
{
public:
  /**
   * @param from the kind of the element that has the effect
   * @param fromId the id of that element
   * @param effect the effect, in the list of that element
   * @param to the kind of the element that receives it
   * @param toId the id of that element
   * @param index its rank there, kept within the list
   */
  MoveEffectToCommand(MainWindow *mainWindow, LinkTarget::ElementKind from, uid fromId,
                      const Effect::ptr& effect, LinkTarget::ElementKind to, uid toId, int index,
                      QUndoCommand *parent = 0);

  void undo() Q_DECL_OVERRIDE;
  void redo() Q_DECL_OVERRIDE;

private:
  MainWindow *_mainWindow;
  LinkTarget::ElementKind _from;
  uid _fromId;
  uid _effectId;
  LinkTarget::ElementKind _to;
  uid _toId;
  int _index;
  int _fromIndex;
};

/**
 * Gives the output outline of a free shape other vertices or handles: a point added, removed, made
 * a corner or smooth, a handle dragged. Its outline in the source follows, so that the image does
 * not slide. Undo puts both outlines back as they were, and Redo as this command left them.
 *
 * A command with a merge id merges with the next one of the same id on the same layer, until one
 * is given as the last of its gesture: a drag is one step of the undo history.
 */
class EditFreeShapeCommand : public QUndoCommand
{
public:
  /// Merge id of the drags of a handle.
  static const int DRAG_HANDLE_ID = 1000;

  EditFreeShapeCommand(MainWindow* mainWindow, uid layerId, const PathData& output,
                       const QString& text, int mergeId = -1, bool lastOfGesture = true,
                       QUndoCommand* parent = 0);

  void undo() override;
  void redo() override;
  int id() const override { return _mergeId; }
  bool mergeWith(const QUndoCommand* other) override;

private:
  /// Sets both outlines of the layer: the output first, then the outline in the source.
  void _apply(const PathData& output, const PathData& input);

  MainWindow* _mainWindow;
  uid _layerId;
  int _mergeId;
  bool _lastOfGesture;
  PathData _outputBefore;
  PathData _inputBefore;
  PathData _outputAfter;
  // Empty until a redo lets the outline in the source follow.
  PathData _inputAfter;
};

}

#endif /* COMMANDS_H_ */
