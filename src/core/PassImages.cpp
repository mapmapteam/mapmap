/*
 * PassImages.cpp
 *
 * (c) 2026 Sofian Audry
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

#include "PassImages.h"

#include "FloatImages.h"

#include <QDebug>
#include <QOpenGLContext>
#include <QOpenGLFunctions>

namespace mmp {

namespace {

/// The OpenGL wrap of each IsfShader::TextureWrap, in its order.
const GLint WRAP_MODES[] = { GL_CLAMP_TO_BORDER, GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT };

QOpenGLFunctions* currentFunctions()
{
  QOpenGLContext* context = QOpenGLContext::currentContext();
  return context ? context->functions() : nullptr;
}

} // namespace

bool PassImages::prepare(const QVector<Format>& formats, GLuint framebuffer, bool* remadeKept)
{
  QOpenGLFunctions* gl = currentFunctions();
  if (!gl)
    return false;

  _makeEmpty();

  // Images no longer asked for.
  while (_images.size() > formats.size())
  {
    _free(_images.last());
    _images.removeLast();
  }
  _images.resize(formats.size());

  bool made = true;
  for (int i = 0; i < formats.size(); i++)
  {
    Image& image = _images[i];
    const Format& format = formats.at(i);
    const bool same = image.textures[0] != 0 && image.format.size == format.size &&
                      image.format.isFloat == format.isFloat && image.format.persistent == format.persistent;
    // What is read beyond the edges is set when the image is read: it needs no new image.
    image.format.wrap = format.wrap;
    if (same)
      continue;
    _free(image);
    image.format = format;
    if (remadeKept && format.persistent)
      *remadeKept = true;
    if (!_make(image, framebuffer))
    {
      qWarning() << "An image of" << format.size << (format.isFloat ? "floating-point numbers" : "8-bit levels")
                 << "for the passes of a shader cannot be drawn into on this graphics card.";
      made = false;
    }
  }
  return made;
}

bool PassImages::_make(Image& image, GLuint framebuffer)
{
  QOpenGLFunctions* gl = currentFunctions();
  const int nTextures = image.format.persistent ? N_KEPT_TEXTURES : 1;
  const GLint internalFormat = image.format.isFloat ? FloatImages::INTERNAL_FORMAT : GL_RGBA8;
  const GLenum type = image.format.isFloat ? GL_FLOAT : GL_UNSIGNED_BYTE;
  const QSize size = image.format.size;

  gl->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  gl->glClearColor(0, 0, 0, 0);
  bool complete = true;
  for (int t = 0; t < nTextures; t++)
  {
    gl->glGenTextures(1, &image.textures[t]);
    gl->glBindTexture(GL_TEXTURE_2D, image.textures[t]);
    // No smaller copies: they would be made at each drawing for nothing.
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl->glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, size.width(), size.height(), 0, GL_RGBA, type, nullptr);
    gl->glBindTexture(GL_TEXTURE_2D, 0);

    // A new texture holds anything: cleared, so that a shader starts from nothing.
    gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image.textures[t], 0);
    if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
      complete = false;
    else
    {
      gl->glViewport(0, 0, size.width(), size.height());
      gl->glClear(GL_COLOR_BUFFER_BIT);
    }
  }
  gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
  image.front = 0;
  return complete;
}

void PassImages::_makeEmpty()
{
  if (_emptyTexture != 0)
    return;
  QOpenGLFunctions* gl = currentFunctions();
  const GLubyte transparentBlack[4] = { 0, 0, 0, 0 };
  gl->glGenTextures(1, &_emptyTexture);
  gl->glBindTexture(GL_TEXTURE_2D, _emptyTexture);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, transparentBlack);
  gl->glBindTexture(GL_TEXTURE_2D, 0);
}

void PassImages::_free(Image& image)
{
  QOpenGLFunctions* gl = currentFunctions();
  for (GLuint& texture : image.textures)
  {
    if (texture != 0 && gl)
      gl->glDeleteTextures(1, &texture);
    texture = 0;
  }
}

void PassImages::bindForReading(int index) const
{
  QOpenGLFunctions* gl = currentFunctions();
  const Image& image = _images.at(index);
  gl->glBindTexture(GL_TEXTURE_2D, image.textures[image.front]);
  const GLint wrap = WRAP_MODES[image.format.wrap];
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
}

void PassImages::bindEmptyForReading() const
{
  currentFunctions()->glBindTexture(GL_TEXTURE_2D, _emptyTexture);
}

bool PassImages::attachForDrawing(int index) const
{
  QOpenGLFunctions* gl = currentFunctions();
  const Image& image = _images.at(index);
  gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image.textures[image.back()], 0);
  return gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void PassImages::finishDrawing(int index)
{
  Image& image = _images[index];
  image.front = image.back();
}

void PassImages::clear(GLuint framebuffer)
{
  QOpenGLFunctions* gl = currentFunctions();
  if (!gl)
    return;
  gl->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  gl->glClearColor(0, 0, 0, 0);
  for (Image& image : _images)
  {
    for (GLuint texture : image.textures)
    {
      if (texture == 0)
        continue;
      gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
      gl->glViewport(0, 0, image.format.size.width(), image.format.size.height());
      gl->glClear(GL_COLOR_BUFFER_BIT);
    }
    image.front = 0;
  }
  gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
}

QVector<GLuint> PassImages::textureIds() const
{
  QVector<GLuint> ids;
  for (const Image& image : _images)
    for (GLuint texture : image.textures)
      if (texture != 0)
        ids.append(texture);
  if (_emptyTexture != 0)
    ids.append(_emptyTexture);
  return ids;
}

} // namespace mmp
