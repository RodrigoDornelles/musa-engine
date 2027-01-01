/**
 * @patch src/vm/wren_vm.c 28-37
 *
 * All objects live in one 32 MB arena, so a Value can hold an offset. Blocks
 * have boundary tags and free lists segregated by size. The arena is freed with
 * its last block, so closing the core does not leak it.
 */
#ifndef MUSA_WREN_ARENA_SIZE
#define MUSA_WREN_ARENA_SIZE (32u << 20)
#endif
#define ARENA_SIZE MUSA_WREN_ARENA_SIZE
#define ARENA_BINS 136

typedef struct
{
  uint32_t size;
  uint32_t prevSize;
  uint32_t next;
  uint32_t prev;
} ArenaBlock;

uint8_t wrenArena[ARENA_SIZE] __attribute__((aligned(8)));
static int arenaReady;
static uint32_t arenaBins[ARENA_BINS];
static uint32_t arenaMap[(ARENA_BINS + 31) / 32];

#define ARENA_AT(offset) ((ArenaBlock*)(wrenArena + (offset)))
#define ARENA_OFFSET(block) ((uint32_t)((uint8_t*)(block) - wrenArena))
#define ARENA_SIZEOF(block) ((block)->size & ~1u)
#define ARENA_NEXT(block) ((ArenaBlock*)((uint8_t*)(block) + ARENA_SIZEOF(block)))

static int arenaBin(uint32_t size)
{
  if (size < 512) return (int)(size >> 3);
  int log = 31 - __builtin_clz(size);
  return 64 + (log - 9) * 4 + (int)((size >> (log - 2)) & 3);
}

static void arenaInsert(ArenaBlock* block, uint32_t size)
{
  int bin = arenaBin(size);
  block->size = size;
  ARENA_NEXT(block)->prevSize = size;
  block->prev = 0;
  block->next = arenaBins[bin];
  if (block->next) ARENA_AT(block->next)->prev = ARENA_OFFSET(block);
  arenaBins[bin] = ARENA_OFFSET(block);
  arenaMap[bin >> 5] |= 1u << (bin & 31);
}

static void arenaRemove(ArenaBlock* block)
{
  int bin = arenaBin(block->size);
  if (block->next) ARENA_AT(block->next)->prev = block->prev;
  if (block->prev) ARENA_AT(block->prev)->next = block->next;
  else
  {
    arenaBins[bin] = block->next;
    if (!block->next) arenaMap[bin >> 5] &= ~(1u << (bin & 31));
  }
}

static ArenaBlock* arenaFind(uint32_t need)
{
  int bin = arenaBin(need);
  for (uint32_t at = arenaBins[bin]; at; at = ARENA_AT(at)->next)
  {
    if (ARENA_AT(at)->size >= need) return ARENA_AT(at);
  }
  for (bin++; bin < ARENA_BINS; bin = (bin | 31) + 1)
  {
    uint32_t bits = arenaMap[bin >> 5] >> (bin & 31);
    if (bits) return ARENA_AT(arenaBins[bin + __builtin_ctz(bits)]);
  }
  return NULL;
}

static void arenaRelease(ArenaBlock* block, uint32_t size)
{
  ArenaBlock* next = (ArenaBlock*)((uint8_t*)block + size);
  if (!(next->size & 1))
  {
    arenaRemove(next);
    size += next->size;
  }
  if (block->prevSize)
  {
    ArenaBlock* before = (ArenaBlock*)((uint8_t*)block - block->prevSize);
    if (!(before->size & 1))
    {
      arenaRemove(before);
      size += before->size;
      block = before;
    }
  }
  arenaInsert(block, size);
}

static void arenaTake(ArenaBlock* block, uint32_t size, uint32_t need)
{
  if (size - need < 16)
  {
    block->size = size | 1;
    ARENA_NEXT(block)->prevSize = size;
    return;
  }
  block->size = need | 1;
  ArenaBlock* rest = ARENA_NEXT(block);
  rest->prevSize = need;
  rest->size = (size - need) | 1;
  arenaRelease(rest, size - need);
}

static void arenaStart(void)
{
  arenaReady = 1;
  ArenaBlock* end = ARENA_AT(ARENA_SIZE - 8);
  end->size = 1;
  ArenaBlock* first = ARENA_AT(8);
  first->prevSize = 0;
  arenaInsert(first, ARENA_SIZE - 16);
}

static void* defaultReallocate(void* ptr, size_t newSize, void* _)
{
  if (!arenaReady) arenaStart();

  ArenaBlock* old = ptr ? (ArenaBlock*)((uint8_t*)ptr - 8) : NULL;
  if (newSize == 0)
  {
    if (old) arenaRelease(old, ARENA_SIZEOF(old));
    return NULL;
  }
  if (newSize >= ARENA_SIZE - 32) return NULL;

  uint32_t need = (uint32_t)((newSize + 15) & ~(size_t)7);
  if (need < 16) need = 16;

  if (old)
  {
    uint32_t size = ARENA_SIZEOF(old);
    ArenaBlock* next = ARENA_NEXT(old);
    if (size < need && !(next->size & 1) && size + next->size >= need)
    {
      arenaRemove(next);
      size += next->size;
    }
    if (size >= need)
    {
      arenaTake(old, size, need);
      return ptr;
    }
  }

  ArenaBlock* block = arenaFind(need);
  if (block == NULL) return NULL;
  arenaRemove(block);
  arenaTake(block, block->size, need);

  void* memory = (uint8_t*)block + 8;
  if (old)
  {
    memcpy(memory, ptr, ARENA_SIZEOF(old) - 8);
    arenaRelease(old, ARENA_SIZEOF(old));
  }
  return memory;
}
/* @endpatch */
/**
 * @patch src/vm/wren_vm.c 236-236
 *
 * The next collection may be scheduled past the end of the arena, so a full
 * arena collects and tries again.
 */
  void* result = vm->config.reallocateFn(memory, newSize, vm->config.userData);
  if (result == NULL && newSize > 0)
  {
    wrenCollectGarbage(vm);
    result = vm->config.reallocateFn(memory, newSize, vm->config.userData);
  }
  return result;
/* @endpatch */
