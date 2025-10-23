#pragma once

#include <basetsd.h>
#include "modengine/game_info.h"

template <modengine::GameType t, typename T>
struct DLString;

template <typename T>
struct DLString<modengine::GameType::DS3, T> {
    T* string;
    void* local_buffer;
    UINT64 length;
    UINT64 capacity;

    T* str()
    {
        if (sizeof(T) * capacity > 15) {
            return string;
        }

        return (T*)&string;
    }
};

template <typename T>
struct DLString<modengine::GameType::SEKIRO, T> {
    void* allocator;
    T* string;
    void* local_buffer;
    UINT64 length;
    UINT64 capacity;

    T* str()
    {
        if (sizeof(T) * capacity > 15) {
            return string;
        }

        return (T*)&string;
    }
};

using DLBasicString = DLString<modengine::GameType::DS3, char>;
