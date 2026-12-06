/*
 * MetaObjectRegistryBuiltins.cpp
 *
 * Kept apart from MetaObjectRegistry.cpp so that the registry itself does not
 * depend on every source, layer and shape class.
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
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

#include "MetaObjectRegistry.h"
#include "Layer.h"
#include "Shapes.h"

namespace mmp {

void MetaObjectRegistry::addBuiltinTypes()
{
  // Sources are registered by type in the SourceTypeRegistry.

  // Layers (formerly Mappings).
  // Earlier names, such as TextureMapping, are followed by getMetaObject(). Colour layers
  // (formerly ColorMapping) are read as texture layers: see ProjectReader.
  add<TextureLayer>(ProjectTypes::TEXTURE_LAYER);

  // Shapes.
  add<Quad>(ProjectTypes::QUAD);
  add<Mesh>(ProjectTypes::MESH);
  add<MM_PREPEND_NAMESPACE(Ellipse)>(ProjectTypes::ELLIPSE);
  add<Triangle>(ProjectTypes::TRIANGLE);
  add<Path>(ProjectTypes::PATH);
}

}
