//
//  UniformRing.cpp
//  Cucumber
//

#include "UniformRing.h"

#include <glad/glad.h>

#include <algorithm>
#include <cassert>

void UniformRing::init(size_t capacity)
{
    GLint alignment = 256;
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
    m_alignment = static_cast<size_t>(std::max(alignment, 1));
    m_capacity = capacity;

    glGenBuffers(1, &m_buffer);
    orphan();
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void UniformRing::shutdown()
{
    if (m_buffer)
    {
        glDeleteBuffers(1, &m_buffer);
        m_buffer = 0;
    }
}

void UniformRing::beginFrame()
{
    orphan();
}

void UniformRing::orphan()
{
    glBindBuffer(GL_UNIFORM_BUFFER, m_buffer);
    glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(m_capacity), nullptr, GL_DYNAMIC_DRAW);
    m_offset = 0;
}

void UniformRing::push(unsigned int binding, const void* data, size_t size)
{
    assert(size <= m_capacity);

    size_t offset = (m_offset + m_alignment - 1) / m_alignment * m_alignment;

    if (offset + size > m_capacity)
    {
        // Кадр не влез: новое хранилище. Уже поставленные draw'ы продолжат читать старое.
        orphan();
        offset = 0;
    }

    glBindBuffer(GL_UNIFORM_BUFFER, m_buffer);
    glBufferSubData(GL_UNIFORM_BUFFER, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(size), data);
    glBindBufferRange(GL_UNIFORM_BUFFER, binding, m_buffer, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(size));

    m_offset = offset + size;
}
