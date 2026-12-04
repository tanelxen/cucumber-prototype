//
//  UniformRing.h
//  Cucumber
//

#pragma once

#include <cstddef>

// Кольцевой буфер для per-view uniform-блоков.
//
// Каждый вид кадра получает СВОЙ участок буфера, поэтому запись данных следующего вида не трогает данные,
// которые ещё читают поставленные в очередь draw'ы предыдущего (с одним общим UBO и glBufferSubData
// драйверу приходится сериализовать это неявно). В начале кадра буфер "orphan'ится": драйвер выдаёт новое
// хранилище, а старое доживает, пока его читает GPU.
class UniformRing
{
public:
    void init(size_t capacity = 256 * 1024);
    void shutdown();

    // Вызывать один раз в начале кадра
    void beginFrame();

    // Копирует данные в свободный участок и привязывает его к binding point'у.
    // size должен быть не меньше размера блока в шейдере.
    void push(unsigned int binding, const void* data, size_t size);

private:
    void orphan();

    unsigned int m_buffer = 0;
    size_t m_capacity = 0;
    size_t m_offset = 0;
    size_t m_alignment = 256;
};
