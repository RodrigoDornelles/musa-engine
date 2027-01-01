#pragma once

#define int8 kos_int8
#define uint8 kos_uint8
#define int16 kos_int16
#define uint16 kos_uint16
#define int32 kos_int32
#define uint32 kos_uint32
#define int64 kos_int64
#define uint64 kos_uint64

#include <arch/types.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <kos/fs.h>

#undef int8
#undef uint8
#undef int16
#undef uint16
#undef int32
#undef uint32
#undef int64
#undef uint64
