/**
 * @patch src/vm/wren_vm.c 1076-1079
 *
 * A foreign method may grow the fiber stack with wrenEnsureSlots, leaving the
 * interpreter with dangling pointers (wren-lang/wren#1236).
 */
        case METHOD_FOREIGN:
        {
          Value* oldStack = fiber->stack;
          callForeign(vm, fiber, method->as.foreign, numArgs);
          if (fiber->stack != oldStack)
          {
            stackStart = frame->stackStart;
            args = fiber->stackTop - numArgs;
          }
          if (wrenHasError(fiber)) RUNTIME_ERROR();
          break;
        }
/* @endpatch */
