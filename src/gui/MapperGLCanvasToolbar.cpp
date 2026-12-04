/*
 * MapperGLCanvasToolbar.cpp
 *
 * (c) 2016-2026 Sofian Audry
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

#include "MapperGLCanvasToolbar.h"
#include <QLabel>
#include <QToolButton>
#include <QComboBox>
#include <QHBoxLayout>

namespace mmp {

MapperGLCanvasToolbar::MapperGLCanvasToolbar(MapperGLCanvas* parent)
  : _canvas(parent)
{
  // Create tools layout
  createZoomToolsLayout();

  // Disable zoom tool buttons
  enableZoomToolBar(false);
}

MapperGLCanvasToolbar::~MapperGLCanvasToolbar() {
}

void MapperGLCanvasToolbar::createZoomToolsLayout()
{
  // Create zoom tool bar
  setObjectName("zoom-toolbox");

  // Create label for title
  _titleLabel = new QLabel;

  // Create horizontale layout for widgets
  QHBoxLayout* toolbarLayout = new QHBoxLayout;
  toolbarLayout->setContentsMargins(0, 3, 15, 3);
  toolbarLayout->setSpacing(16);
  // Create buttons
  // Zoom In button
  _zoomInButton = new QToolButton;
  _zoomInButton->setIcon(QIcon(":/zoom-in"));
  _zoomInButton->setIconSize(QSize(MM::ZOOM_TOOLBAR_ICON_SIZE, MM::ZOOM_TOOLBAR_ICON_SIZE));
  _zoomInButton->setToolTip(tr("Zoom in"));
  _zoomInButton->setFixedSize(QSize(MM::ZOOM_TOOLBAR_BUTTON_SIZE, MM::ZOOM_TOOLBAR_BUTTON_SIZE));
  _zoomInButton->setObjectName("zoom-in");
  // Lambdas, not direct slot pointers: clicked(bool) would pass false (0)
  // as the number of zoom steps.
  connect(_zoomInButton, &QAbstractButton::clicked, _canvas, [this] { _canvas->increaseZoomLevel(); });
  // Zoom Out button
  _zoomOutButton = new QToolButton;
  _zoomOutButton->setIcon(QIcon(":/zoom-out"));
  _zoomOutButton->setIconSize(QSize(MM::ZOOM_TOOLBAR_ICON_SIZE, MM::ZOOM_TOOLBAR_ICON_SIZE));
  _zoomOutButton->setToolTip(tr("Zoom out"));
  _zoomOutButton->setFixedSize(QSize(MM::ZOOM_TOOLBAR_BUTTON_SIZE, MM::ZOOM_TOOLBAR_BUTTON_SIZE));
  _zoomOutButton->setObjectName("zoom-out");
  connect(_zoomOutButton, &QAbstractButton::clicked, _canvas, [this] { _canvas->decreaseZoomLevel(); });
  // Actual pixels (1:1) button.
  _resetZoomButton = new QToolButton;
  _resetZoomButton->setIcon(QIcon(":/reset-zoom"));
  _resetZoomButton->setIconSize(QSize(MM::ZOOM_TOOLBAR_ICON_SIZE, MM::ZOOM_TOOLBAR_ICON_SIZE));
  _resetZoomButton->setToolTip(tr("Actual pixels (1:1): one image pixel per screen pixel"));
  _resetZoomButton->setFixedSize(QSize(MM::ZOOM_TOOLBAR_BUTTON_SIZE, MM::ZOOM_TOOLBAR_BUTTON_SIZE));
  _resetZoomButton->setObjectName("reset-zoom");
  connect(_resetZoomButton, &QAbstractButton::clicked, _canvas, &MapperGLCanvas::resetZoomLevel);
  // Fit to view button
  _fitToViewButton = new QToolButton;
  _fitToViewButton->setIcon(QIcon(":/zoom-fit"));
  _fitToViewButton->setIconSize(QSize(MM::ZOOM_TOOLBAR_ICON_SIZE, MM::ZOOM_TOOLBAR_ICON_SIZE));
  _fitToViewButton->setToolTip(tr("Fit to view (100%): show the whole image or output frame"));
  _fitToViewButton->setFixedSize(QSize(MM::ZOOM_TOOLBAR_BUTTON_SIZE, MM::ZOOM_TOOLBAR_BUTTON_SIZE));
  _fitToViewButton->setObjectName("zoom-fit");
  connect(_fitToViewButton, &QAbstractButton::clicked, _canvas, &MapperGLCanvas::fitShapeToView);

  // Create the dropdowm menu
  _dropdownMenu = new QComboBox;
  // make some settings
  _dropdownMenu->setFixedHeight(MM::ZOOM_TOOLBAR_BUTTON_SIZE);
  _dropdownMenu->setObjectName("dropdown-menu");
  // Create if empty or update list
  updateDropdownMenu();
  // And listen
  connect(_dropdownMenu, &QComboBox::textActivated, _canvas, &MapperGLCanvas::setZoomFromMenu);

  // Add widgets into layout
  toolbarLayout->addWidget(_titleLabel, 0, Qt::AlignVCenter);
  toolbarLayout->addWidget(_zoomInButton, 0, Qt::AlignVCenter);
  toolbarLayout->addWidget(_zoomOutButton, 0, Qt::AlignVCenter);
  toolbarLayout->addWidget(_resetZoomButton, 0, Qt::AlignVCenter);
  toolbarLayout->addWidget(_fitToViewButton, 0, Qt::AlignVCenter);
  toolbarLayout->addSpacing(25);
  toolbarLayout->addWidget(_dropdownMenu, 0, Qt::AlignVCenter);

  // Insert layout in widget
  setLayout(toolbarLayout);

  connect(_canvas, &MapperGLCanvas::zoomFactorChanged, this, &MapperGLCanvasToolbar::updateDropdownMenu);
}

void MapperGLCanvasToolbar::showZoomToolBar(bool visible)
{
  setVisible(visible);
}

void MapperGLCanvasToolbar::enableZoomToolBar(bool enabled)
{
  for (QToolButton *button: findChildren<QToolButton *>()) {
    button->setEnabled(enabled);
  }
  _dropdownMenu->setEnabled(enabled);
  // Notify changes
  _areEnable = enabled;
}

void MapperGLCanvasToolbar::updateDropdownMenu(qreal factor)
{
  // Get current zoom factor percentage
  QString zoomFactor = QString::number(qRound(factor * 100)).append(QChar('%'));
  //Create list
  QStringList zoomFactorList;
  zoomFactorList << "400%" << "300%" << "200%" << "150%" << "125%" <<
                    "100%" << "75%" << "50%" << "25%" << "12.5%";
  // Avoid duplicate
  if (!zoomFactorList.contains(zoomFactor))
    zoomFactorList.append(zoomFactor);
  // Clear if is not empty
  _dropdownMenu->clear();
  // Add list item
  _dropdownMenu->addItems(zoomFactorList);
  // Select 100% by default
  _dropdownMenu->setCurrentText(zoomFactor);
}

}
