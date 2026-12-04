/*
 * MapperGLCanvasToolbar.h
 *
 * (c) 2016 Sofian Audry
 * (c) 2016-2019 Dame Diongue
 * (c) 2026 Alexandre Quessy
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

#ifndef MAPPERGLCANVASTOOLBAR_H_
#define MAPPERGLCANVASTOOLBAR_H_

#include "MM.h"
#include "MapperGLCanvas.h"

#include <QLabel>
#include <QToolButton>
#include <QComboBox>

class QHBoxLayout;

namespace mmp {

class MapperGLCanvasToolbar : public QWidget {
  Q_OBJECT
public:
  MapperGLCanvasToolbar(MapperGLCanvas* parent = nullptr);
  virtual ~MapperGLCanvasToolbar();

  // Create zoom tool buttons
  void createZoomToolsLayout();

  void enableZoomToolBar(bool enabled);

  // Return enable statut
  bool buttonsAreEnable() { return _areEnable; }

  void setToolbarTitle(const QString &title) { _titleLabel->setText(title); }

public slots:
  // Update and feedback zoom level
  void updateDropdownMenu(qreal factor = 1);
  // Show/Hide zoom tool buttons
  void showZoomToolBar(bool visible);

protected:
  MapperGLCanvas* _canvas;
  // Labels
  QLabel *_titleLabel;
  // Buttons for toolbox layout
  QToolButton* _zoomInButton;
  QToolButton* _zoomOutButton;
  QToolButton* _resetZoomButton;
  QToolButton* _fitToViewButton;
  // Dropdown menu
  QComboBox* _dropdownMenu;

  bool _areEnable;

};

}

#endif /* MAPPERGLCANVASTOOLBAR_H_ */
