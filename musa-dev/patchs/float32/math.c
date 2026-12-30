/**
 * @patch src/vm/wren_core.c 652-657
 *
 * Infix operators compute in single precision.
 */
#define DEF_NUM_INFIX(name, op, type)                                          \
    DEF_PRIMITIVE(num_##name)                                                  \
    {                                                                          \
      if (!validateNum(vm, args[1], "Right operand")) return false;            \
      RETURN_##type((float)AS_NUM(args[0]) op (float)AS_NUM(args[1]));         \
    }
/* @endpatch */
/**
 * @patch src/vm/wren_core.c 684-712
 *
 * Math functions use the single precision libm. sin and cos stay on the
 * deterministic implementation of the engine.
 */
#define DEF_NUM_FN(name, fn)                                                   \
    DEF_PRIMITIVE(num_##name)                                                  \
    {                                                                          \
      RETURN_NUM(fn((float)AS_NUM(args[0])));                                  \
    }

DEF_NUM_FN(abs,     fabsf)
DEF_NUM_FN(acos,    acosf)
DEF_NUM_FN(asin,    asinf)
DEF_NUM_FN(atan,    atanf)
DEF_NUM_FN(cbrt,    cbrtf)
DEF_NUM_FN(ceil,    ceilf)
DEF_NUM_FN(cos,     cos)
DEF_NUM_FN(floor,   floorf)
DEF_NUM_FN(negate,  -)
DEF_NUM_FN(round,   roundf)
DEF_NUM_FN(sin,     sin)
DEF_NUM_FN(sqrt,    sqrtf)
DEF_NUM_FN(tan,     tanf)
DEF_NUM_FN(log,     logf)
DEF_NUM_FN(log2,    log2f)
DEF_NUM_FN(exp,     expf)

DEF_PRIMITIVE(num_mod)
{
  if (!validateNum(vm, args[1], "Right operand")) return false;
  RETURN_NUM(fmodf((float)AS_NUM(args[0]), (float)AS_NUM(args[1])));
}
/* @endpatch */
/**
 * @patch src/vm/wren_core.c 757-792
 *
 * min, max, clamp and pow in single precision.
 */
DEF_PRIMITIVE(num_min)
{
  if (!validateNum(vm, args[1], "Other value")) return false;

  float value = (float)AS_NUM(args[0]);
  float other = (float)AS_NUM(args[1]);
  RETURN_NUM(value <= other ? value : other);
}

DEF_PRIMITIVE(num_max)
{
  if (!validateNum(vm, args[1], "Other value")) return false;

  float value = (float)AS_NUM(args[0]);
  float other = (float)AS_NUM(args[1]);
  RETURN_NUM(value > other ? value : other);
}

DEF_PRIMITIVE(num_clamp)
{
  if (!validateNum(vm, args[1], "Min value")) return false;
  if (!validateNum(vm, args[2], "Max value")) return false;

  float value = (float)AS_NUM(args[0]);
  float min = (float)AS_NUM(args[1]);
  float max = (float)AS_NUM(args[2]);
  float result = (value < min) ? min : ((value > max) ? max : value);
  RETURN_NUM(result);
}

DEF_PRIMITIVE(num_pow)
{
  if (!validateNum(vm, args[1], "Power value")) return false;

  RETURN_NUM(powf((float)AS_NUM(args[0]), (float)AS_NUM(args[1])));
}
/* @endpatch */
