/**
 * @patch src/vm/wren_vm.c 93
 *
 * Every freed foreign object searches "<finalize>" linearly among all method
 * names (wren-lang/wren#911). Declaring both first keeps that search short.
 */
  wrenSymbolTableEnsure(vm, &vm->methodNames, "<allocate>", 10);
  wrenSymbolTableEnsure(vm, &vm->methodNames, "<finalize>", 10);
/* @endpatch */
