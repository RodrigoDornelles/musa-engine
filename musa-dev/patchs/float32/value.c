/**
 * @patch src/vm/wren_value.h 123-123
 *
 * A Value is a NaN-tagged float. An object is its offset in the arena.
 */
typedef uint32_t Value;

#ifdef MUSA_WREN_ARENA_DYNAMIC
extern uint8_t* wrenArena __attribute__((visibility("hidden")));
#else
extern uint8_t wrenArena[] __attribute__((visibility("hidden")));
#endif
/* @endpatch */
/**
 * @patch src/vm/wren_value.h 553-556
 *
 * Tag bits of a float.
 */
#define SIGN_BIT ((uint32_t)1 << 31)

#define QNAN ((uint32_t)0x7fc00000)
/* @endpatch */
/**
 * @patch src/vm/wren_value.h 585-585
 *
 * Offset zero is the null pointer.
 */
static inline Obj* wrenValueToObj(Value value)
{
  uint32_t offset = value & 0x3fffff;
  return offset ? (Obj*)(wrenArena + (offset << 3)) : NULL;
}

#define AS_OBJ(value) wrenValueToObj(value)
/* @endpatch */
/**
 * @patch src/vm/wren_value.h 848-848
 *
 * 22 bits of offset in units of 8 bytes address 32 MB.
 */
  return SIGN_BIT | QNAN |
      (obj == NULL ? 0 : (uint32_t)(((uint8_t*)obj - wrenArena) >> 3));
/* @endpatch */
/**
 * @patch src/vm/wren_value.h 861-861
 *
 * Reads the float.
 */
  float num;
  memcpy(&num, &value, sizeof num);
  return num;
/* @endpatch */
/**
 * @patch src/vm/wren_value.h 871-871
 *
 * Every NaN becomes one that IS_NUM accepts, others would read as an object or
 * a singleton.
 */
  float single = (float)num;
  Value value;
  memcpy(&value, &single, sizeof value);
  return (value & 0x7fffffff) > 0x7f800000 ? 0x7f800001 : value;
/* @endpatch */
/**
 * @patch src/vm/wren_value.c 775-793
 *
 * A float has 7 reliable digits, integers print whole.
 */
  char buffer[48];
  const char* format =
      value == trunc(value) && fabs(value) < 1e15 ? "%.0f" : "%.7g";
  int length = sprintf(buffer, format, value);
  return wrenNewStringLength(vm, buffer, length);
/* @endpatch */
/**
 * @patch src/vm/wren_core.c 645-649
 *
 * Limits of a float.
 */
DEF_NUM_CONSTANT(largest,  FLT_MAX)
DEF_NUM_CONSTANT(smallest, FLT_MIN)

DEF_NUM_CONSTANT(maxSafeInteger, 16777215.0)
DEF_NUM_CONSTANT(minSafeInteger, -16777215.0)
/* @endpatch */
