/*
 * SyntheticScene.h
 *
 * (c) 2026 MapMap contributors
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

#ifndef SYNTHETIC_SCENE_H_
#define SYNTHETIC_SCENE_H_

#include <QColor>
#include <QImage>
#include <QPolygonF>
#include <QSize>
#include <QTransform>
#include <QVector>

namespace mmp {

/**
 * A scene computed rather than filmed: flat faces lit by a projector and seen
 * by a camera, to try the scan without either.
 *
 * Each face is a quadrilateral seen by the camera, and the quadrilateral of
 * the output that lands on it: the passage from one to the other is a
 * perspective, as for a real flat face. The faces added last hide those added
 * before, as objects on a table hide the table.
 *
 * film() computes what the camera sees while the projector shows an image:
 * the light of the room, plus the light of the projector reflected by each
 * face, with a little noise. Each point of the camera is the mean of several
 * samples, so that the edges of the stripes are blurred as by a real lens.
 */
class SyntheticScene
{
public:
  /// A flat face of the scene.
  struct Face {
    QPolygonF cameraQuad;  ///< Where the camera sees it, in pixels of the camera.
    QPolygonF outputQuad;  ///< The part of the output that lands on it, in pixels of the output.
    QColor color;          ///< Its colour under white light.
    qreal reflectance = 1; ///< How much of the light it sends back, from 0 (black) to 1.
  };

  /// A scene seen by a camera of @a cameraSize and lit by an output of @a outputSize, without faces.
  SyntheticScene(const QSize& cameraSize, const QSize& outputSize);

  /**
   * Returns a scene like the one of the demonstration: a table that receives
   * the whole output, three blocks of wood standing on it, seen from a little
   * aside, and a black object that the camera cannot read.
   */
  static SyntheticScene blocksOnTable(const QSize& cameraSize, const QSize& outputSize);

  /// Adds a face, in front of those already there.
  void addFace(const Face& face);

  /// Returns the faces, from the back to the front.
  const QVector<Face>& faces() const { return _faces; }

  /// Returns the size of the images of the camera.
  QSize cameraSize() const { return _cameraSize; }

  /// Returns the size of the output.
  QSize outputSize() const { return _outputSize; }

  /// Sets the light of the room, from 0 to 255 for a white face.
  void setAmbientLight(qreal level) { _ambientLight = level; }

  /// Sets the light of the projector at full white, from 0 to 255 for a white face.
  void setProjectorLight(qreal level) { _projectorLight = level; }

  /// Sets the noise of the camera: the standard deviation, in levels from 0 to 255.
  void setNoise(qreal level) { _noise = level; }

  /// Sets the seed of the noise: the same seed gives the same images.
  void setSeed(quint32 seed) { _seed = seed; }

  /**
   * Returns what the camera sees while the projector shows @a projected,
   * an image of the size of the output.
   *
   * @param frameNumber changes the noise from one image to the next.
   */
  QImage film(const QImage& projected, int frameNumber = 0) const;

  /**
   * Gives the point of the output that lights point @a cameraPoint of the
   * camera, in pixels of the output.
   *
   * The camera, beside the projector, sees a little around the faces in
   * front: there, the faces behind are in the shadow of those in front, and
   * no point of the output lights them.
   *
   * @return false when no face is there, when it is outside the output, or in the shadow of a face in front.
   */
  bool outputPointAt(const QPointF& cameraPoint, QPointF* outputPoint) const;

  /// Returns the index of the face in front at @a cameraPoint, or -1.
  int faceAt(const QPointF& cameraPoint) const;

private:
  // Where each sample of the camera falls, computed once.
  struct Sample {
    int outputIndex = -1; // The pixel of the output that lights it, or -1.
    int face = -1;        // The face it is on, or -1.
  };
  void _prepareSamples() const;

  QSize _cameraSize;
  QSize _outputSize;
  QVector<Face> _faces;
  // For each face, the passage from the camera to the output.
  QVector<QTransform> _cameraToOutput;

  qreal _ambientLight;
  qreal _projectorLight;
  qreal _noise;
  quint32 _seed;

  mutable QVector<Sample> _samples;
};

}

#endif /* SYNTHETIC_SCENE_H_ */
