// Host-test prelude: the few pch.hpp basics CustomComboArchitect.cpp needs.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cassert>
typedef int32_t int32; typedef uint32_t uint32; typedef int16_t int16; typedef uint8_t uint8; typedef int64_t int64; typedef uint64_t uint64;
#define ASSERT(...) ((void)0)
#define DEFINE_ENUM_FLAG_OPS(T, ...)
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))
struct RwV3d { float x, y, z; };
struct RwRGBA { uint8 red, green, blue, alpha; };
