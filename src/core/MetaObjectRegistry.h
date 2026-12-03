/*
 * MetaObjectRegistry.h
 *
 * (c) 2016 Sofian Audry -- info(@)sofianaudry(.)com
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

#ifndef METAOBJECTREGISTRY_H_
#define METAOBJECTREGISTRY_H_

#include <QObject>
#include <QMap>
#include <QList>
#include "MM.h"

namespace mmp {

class MetaObjectRegistry {
private:
  QList<const QMetaObject*> metaObjectList;
  QMap<QString, const QMetaObject*> metaObjectLookup;

public:
  MetaObjectRegistry() {}
  virtual ~MetaObjectRegistry() {}

  /// Registers class T under type, its type in project files (see ProjectTypes).
  template<class T> void add(const QString& type)
  {
    const QMetaObject* metaObj = &T::staticMetaObject;
    if (!metaObjectList.contains(metaObj))
      metaObjectList << metaObj;
    metaObjectLookup[type] = metaObj;
  }

  /// Returns the class of a type written in a project file, names of earlier versions
  /// followed (see ProjectTypes::fromFormerName()), or nullptr.
  const QMetaObject* getMetaObject(const QString& type) const;

  static MetaObjectRegistry& instance();

  /**
   * Registers the layers and shapes that can be read from a project file. Sources are
   * registered by type in the SourceTypeRegistry.
   */
  void addBuiltinTypes();

};

}

#endif /* METAOBJECTREGISTRY_H_ */
