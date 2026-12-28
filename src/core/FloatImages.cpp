/*
 * FloatImages.cpp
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


#include "FloatImages.h"

#include <QDebug>
#include <QOffscreenSurface>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>

// Part of OpenGL 3.0 and of GL_ARB_texture_float, missing from the headers of OpenGL 2.1.
#ifndef GL_RGBA16F
#define GL_RGBA16F 0x881A
#endif

namespace mmp {

const GLint FloatImages::INTERNAL_FORMAT = GL_RGBA16F;

namespace {

/// Side of the images of the try, in pixels: the smallest that every graphics card draws.
const int SIDE = 4;

/// Two triangles covering the image, in clip coordinates (x, y).
const GLfloat FULL_TARGET[] = {
  -1, -1,   1, -1,   1,  1,
  -1, -1,   1,  1,  -1,  1
};
const int N_FULL_TARGET_VERTICES = 6;
const int POSITION_LOCATION = 0;
const int POSITION_SIZE = 2;

const char* const VERTEX_SHADER =
  "#version 120\n"
  "attribute vec2 position;\n"
  "void main() { gl_Position = vec4(position, 0.0, 1.0); }\n";

// Writes values that an ordinary image cannot hold, then, when reading, says in green
// that they all came back, in red that one did not.
const char* const FRAGMENT_SHADER =
  "#version 120\n"
  "uniform sampler2D written;\n"
  "uniform bool reading;\n"
  // Negative; above 1 and finer than a level of 8 bits (1.5 + 1/1024); very small (1/4096);
  // well above 1. Each is exact in 16 bits.
  "const vec4 EXPECTED = vec4(-0.5, 1.5009765625, 0.000244140625, 3.0);\n"
  // Far below a level of 8 bits (1/255), far above the rounding of exact values.
  "const float TOLERANCE = 0.00001;\n"
  "void main() {\n"
  "  if (!reading) { gl_FragColor = EXPECTED; return; }\n"
  "  vec4 value = texture2D(written, vec2(0.5));\n"
  "  bool same = all(lessThan(abs(value - EXPECTED), vec4(TOLERANCE)));\n"
  "  gl_FragColor = same ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);\n"
  "}\n";

/// Half of the levels of a colour of 8 bits: above, a colour is on; below, off.
const int HALF_LEVEL = 128;

/// Number of values of a colour (r, g, b, a).
const int N_COLOR_VALUES = 4;

/// Whether the try was made, its result, and the reason of a failure.
bool tried = false;
bool supported = false;
QString failure;

/// Makes a texture of SIDE × SIDE with an internal format, without mipmaps and without
/// smoothing, and a framebuffer that draws into it. Returns false when it cannot be drawn into.
bool makeTarget(QOpenGLFunctions* gl, GLint internalFormat, GLenum type, GLuint* texture, GLuint* framebuffer)
{
  gl->glGenTextures(1, texture);
  gl->glBindTexture(GL_TEXTURE_2D, *texture);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  gl->glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, SIDE, SIDE, 0, GL_RGBA, type, nullptr);
  const bool made = (gl->glGetError() == GL_NO_ERROR);
  gl->glBindTexture(GL_TEXTURE_2D, 0);
  if (!made)
    return false;

  gl->glGenFramebuffers(1, framebuffer);
  gl->glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
  gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *texture, 0);
  return gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

/// Draws the two triangles of FULL_TARGET into the framebuffer bound.
void drawFullTarget(QOpenGLFunctions* gl, QOpenGLShaderProgram* program, QOpenGLBuffer* vertices)
{
  gl->glViewport(0, 0, SIDE, SIDE);
  vertices->bind();
  program->enableAttributeArray(POSITION_LOCATION);
  program->setAttributeBuffer(POSITION_LOCATION, GL_FLOAT, 0, POSITION_SIZE);
  gl->glDrawArrays(GL_TRIANGLES, 0, N_FULL_TARGET_VERTICES);
  program->disableAttributeArray(POSITION_LOCATION);
  vertices->release();
}

} // namespace

bool FloatImages::isSupported()
{
  if (tried)
    return supported;
  tried = true;

  failure = _tryInOwnContext();
  supported = failure.isEmpty();
  return supported;
}

QString FloatImages::reason()
{
  return failure;
}

QString FloatImages::_tryInOwnContext()
{
  // Made current in place of the caller's, which is made current again at the end.
  QOpenGLContext* previous = QOpenGLContext::currentContext();
  QSurface* previousSurface = previous ? previous->surface() : nullptr;

  QOffscreenSurface surface;
  surface.create();
  QOpenGLContext context;
  QString result;
  if (!context.create() || !context.makeCurrent(&surface))
    result = QStringLiteral("no OpenGL context could be made to try them");
  else
  {
    const QString renderer = QString::fromLatin1(
      reinterpret_cast<const char*>(context.functions()->glGetString(GL_RENDERER)));
    const QString version = QString::fromLatin1(
      reinterpret_cast<const char*>(context.functions()->glGetString(GL_VERSION)));
    result = _tryInCurrentContext();
    if (result.isEmpty())
      qInfo().noquote() << QStringLiteral("This graphics card (%1, OpenGL %2) draws into images of 16-bit "
                                          "floating-point numbers: generators that keep their state can run.")
                           .arg(renderer, version);
    else
      qWarning().noquote() << QStringLiteral("This graphics card (%1, OpenGL %2) does not draw into images of "
                                             "16-bit floating-point numbers (%3): generators that keep their "
                                             "state are refused.")
                              .arg(renderer, version, result);
  }

  if (previous)
    previous->makeCurrent(previousSurface);
  else if (QOpenGLContext::currentContext() == &context)
    context.doneCurrent();
  return result;
}

QString FloatImages::_tryInCurrentContext()
{
  QOpenGLContext* context = QOpenGLContext::currentContext();
  QOpenGLFunctions* gl = context->functions();
  // Errors left by others would be taken for errors of the try.
  while (gl->glGetError() != GL_NO_ERROR) {}

  QString result;
  GLuint floatTexture = 0, floatFramebuffer = 0, checkTexture = 0, checkFramebuffer = 0;
  QOpenGLShaderProgram program;
  QOpenGLBuffer vertices(QOpenGLBuffer::VertexBuffer);

  program.bindAttributeLocation("position", POSITION_LOCATION);
  if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex, VERTEX_SHADER) ||
      !program.addShaderFromSourceCode(QOpenGLShader::Fragment, FRAGMENT_SHADER) ||
      !program.link())
    result = QStringLiteral("the shader of the try does not build: %1").arg(program.log().trimmed());
  else if (!vertices.create())
    result = QStringLiteral("no buffer of vertices could be made");
  else if (!makeTarget(gl, INTERNAL_FORMAT, GL_FLOAT, &floatTexture, &floatFramebuffer))
    result = QStringLiteral("an image of floating-point numbers cannot be made or drawn into");
  else
  {
    vertices.bind();
    vertices.allocate(FULL_TARGET, int(sizeof(FULL_TARGET)));
    vertices.release();

    // Writes the values into the image of floating-point numbers.
    program.bind();
    program.setUniformValue("reading", GLint(false));
    drawFullTarget(gl, &program, &vertices);

    // Reads them back into an ordinary image, which says whether they all came back.
    if (!makeTarget(gl, GL_RGBA, GL_UNSIGNED_BYTE, &checkTexture, &checkFramebuffer))
      result = QStringLiteral("the image that reads the result cannot be drawn into");
    else
    {
      gl->glActiveTexture(GL_TEXTURE0);
      gl->glBindTexture(GL_TEXTURE_2D, floatTexture);
      program.setUniformValue("written", 0);
      program.setUniformValue("reading", GLint(true));
      drawFullTarget(gl, &program, &vertices);
      gl->glBindTexture(GL_TEXTURE_2D, 0);

      GLubyte pixel[N_COLOR_VALUES] = { 0, 0, 0, 0 };
      gl->glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
      const bool cameBack = pixel[0] < HALF_LEVEL && pixel[1] >= HALF_LEVEL;
      if (gl->glGetError() != GL_NO_ERROR)
        result = QStringLiteral("OpenGL gave an error while drawing");
      else if (!cameBack)
        result = QStringLiteral("the values drawn were not read back unchanged");
    }
    program.release();
  }

  gl->glBindFramebuffer(GL_FRAMEBUFFER, context->defaultFramebufferObject());
  for (GLuint framebuffer : { floatFramebuffer, checkFramebuffer })
    if (framebuffer)
      gl->glDeleteFramebuffers(1, &framebuffer);
  for (GLuint texture : { floatTexture, checkTexture })
    if (texture)
      gl->glDeleteTextures(1, &texture);
  vertices.destroy();
  return result;
}

} // namespace mmp
