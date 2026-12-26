// The heap: a conservative, non-moving mark-sweep collector.
//
// Compiled code keeps terms in clause frames on the C stack of its process,
// so the collector finds its roots by scanning those stacks: any word that
// looks like a pointer into the heap keeps that object alive, and objects
// never move. Inside the heap, term cells are traced exactly.
//
// The heap is one reserved address range divided into blocks of 64 KB. A
// block holds objects of one size and kind; larger objects get their own run
// of blocks. Each block has a mark bitmap, which is also its allocation
// bitmap: after a collection a slot is free when its bit is clear, and a
// process allocates by walking the clear bits of a block that it owns.
//
// Generations, without moving anything: the marks stay set after a
// collection, so the objects that survived it are old and the ones allocated
// since are young (unmarked). A minor collection keeps the marks and traces
// only from the roots into the young objects, as marking stops at a marked one.
// An old object that was changed to point to a young one is traced again:
//  - a variable bound since the last collection: the trails of the processes
//    hold every binding (Trail::fresh is where those since then begin), and
//    Orphans those of processes that have ended;
//  - an H_PTRS object: the runtime changes them in many places, so a minor
//    collection traces them all;
//  - a structure whose empty slot was filled later (destination passing, the
//    decoder): the store marks the card of its address (edoxa_remember).
// A major collection clears the marks and traces everything, when old data has
// doubled since the last one, or when most of the young survived a minor one.
#include "rt.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sys/mman.h>
#include <thread>

namespace {

const size_t BlockBits = 16, BlockSize = (size_t)1 << BlockBits;
const size_t MaxSmall = 8192;
const size_t MarkWords = BlockSize / 16 / 64;

enum BlockState : uint8_t { B_FREE, B_SMALL, B_LARGE, B_CONT };

struct Block {
  BlockState state;
  uint8_t kind;
  uint8_t cls;
  bool returned;  // free: its pages have been given back to the system
  uint32_t size;  // small: object size
  uint32_t count; // small: objects; large: blocks in the run
  uint32_t back;  // cont: distance to the first block of the run
  uint64_t marks[MarkWords];
};

char *Base = nullptr;
size_t MaxBlocks = 0, UsedBlocks = 0; // UsedBlocks: high-water mark
Block *Blocks = nullptr;
std::vector<uint32_t> FreeBlocks;             // single blocks, lowest last
std::vector<uint32_t> Partial[3][SizeClasses]; // blocks with free slots
std::mutex HeapMu;
std::atomic<size_t> SinceGc{0};
size_t Threshold = (size_t)32 << 20;
size_t MinThreshold = (size_t)32 << 20;

// Generations. A collection is minor unless old data has grown past MajorAt
bool Minor = false;
size_t MajorAt = 0;  // live bytes at which the next collection marks everything
size_t LiveAtMajor = 0;
// After a minor collection in which most of the young survived, the next
// Backoff collections are major ones: minor ones would save nothing. It grows
// while that goes on, and is reset by a minor collection that frees most.
size_t Backoff = 0, SkipMinor = 0;
const size_t CardSize = (size_t)1 << EDOXA_CARD_BITS;

uint32_t ClassSize[SizeClasses];
uint8_t ClassOf[MaxSmall / 16 + 1];
int NumClasses = 0;

void *reserve(size_t n) {
  void *p = mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
  return p == MAP_FAILED ? nullptr : p;
}

[[noreturn]] void outOfMemory() { dieWith("out of memory (raise the limit with --heap-mb)"); }

// n consecutive free blocks (HeapMu held)
uint32_t takeBlocks(size_t n) {
  if (n == 1 && !FreeBlocks.empty()) {
    uint32_t b = FreeBlocks.back();
    FreeBlocks.pop_back();
    return b;
  }
  if (n > 1 && FreeBlocks.size() >= n) {
    size_t run = 0;
    for (size_t i = 0; i < UsedBlocks; ++i) {
      run = Blocks[i].state == B_FREE ? run + 1 : 0;
      if (run == n) {
        uint32_t first = (uint32_t)(i + 1 - n);
        FreeBlocks.erase(std::remove_if(FreeBlocks.begin(), FreeBlocks.end(),
                                        [&](uint32_t b) { return b >= first && b < first + n; }),
                         FreeBlocks.end());
        return first;
      }
    }
  }
  if (UsedBlocks + n > MaxBlocks) {
    outOfMemory();
  }
  uint32_t b = (uint32_t)UsedBlocks;
  UsedBlocks += n;
  return b;
}

void openBlock(AllocCache &c, uint32_t b) {
  Block &B = Blocks[b];
  c.block = Base + ((size_t)b << BlockBits);
  c.marks = B.marks;
  c.size = B.size;
  c.word = 0;
  c.words = (B.count + 63) / 64;
  c.bits = ~B.marks[0];
  if (c.words == 1 && B.count % 64) {
    c.bits &= ((uint64_t)1 << (B.count % 64)) - 1;
  }
}

void refill(AllocCache &c, HeapKind kind, int cls) {
  std::lock_guard<std::mutex> L(HeapMu);
  auto &P = Partial[kind][cls];
  uint32_t b;
  if (!P.empty()) {
    b = P.back();
    P.pop_back();
    uint32_t used = 0;
    for (uint64_t w : Blocks[b].marks) {
      used += __builtin_popcountll(w);
    }
    SinceGc += (size_t)(Blocks[b].count - std::min(used, Blocks[b].count)) * Blocks[b].size;
  } else {
    b = takeBlocks(1);
    Block &B = Blocks[b];
    memset(B.marks, 0, sizeof B.marks);
    B.kind = (uint8_t)kind;
    B.cls = (uint8_t)cls;
    B.size = ClassSize[cls];
    B.count = (uint32_t)(BlockSize / B.size);
    B.state = B_SMALL;
    SinceGc += BlockSize;
  }
  openBlock(c, b);
}

void maybeCollect() {
  bool want = GcStress || SinceGc.load(std::memory_order_relaxed) > Threshold;
  if (want || GcWanted.load(std::memory_order_relaxed) || cancelPending()) {
    gcSafepoint(want);
  }
}

void *allocLarge(HeapKind kind, size_t n) {
  maybeCollect();
  size_t k = (n + BlockSize - 1) >> BlockBits;
  std::lock_guard<std::mutex> L(HeapMu);
  uint32_t b = takeBlocks(k);
  for (size_t i = 0; i < k; ++i) {
    Blocks[b + i].state = i ? B_CONT : B_LARGE;
    Blocks[b + i].back = (uint32_t)i;
  }
  Blocks[b].kind = (uint8_t)kind;
  Blocks[b].count = (uint32_t)k;
  Blocks[b].marks[0] = 0;
  SinceGc += k << BlockBits;
  void *p = Base + ((size_t)b << BlockBits);
  if (kind == H_PTRS) {
    memset(p, 0, n);
  }
  return p;
}

// The object containing p: its block and index, or false
bool find(const void *p, uint32_t &b, uint32_t &ix) {
  size_t off = (size_t)((const char *)p - Base);
  if (off >= UsedBlocks << BlockBits) {
    return false;
  }
  b = (uint32_t)(off >> BlockBits);
  switch (Blocks[b].state) {
  case B_FREE:
    return false;
  case B_SMALL:
    ix = (uint32_t)((off & (BlockSize - 1)) / Blocks[b].size);
    return ix < Blocks[b].count;
  case B_CONT:
    b -= Blocks[b].back;
    ix = 0;
    return true;
  case B_LARGE:
    ix = 0;
    return true;
  }
  return false;
}

} // namespace

// Marks objects; every worker that takes part has one of its own
struct Marker {
  std::vector<std::pair<char *, uint32_t>> stack; // objects to trace, and their blocks
  bool shared = false;                            // others are marking too
};

namespace {

// Marking in parallel. A worker that has nothing to do takes objects that others
// have put into Pool. All is marked when nobody works and nothing is left.
std::mutex PoolMu;
std::vector<std::vector<std::pair<char *, uint32_t>>> Pool;
std::atomic<size_t> PoolSize{0};
std::atomic<int> Idle{0}; // workers that look for work
int Active = 0;           // workers that may still add some (PoolMu)
size_t NumRoots = 0, NextRoot = 0; // (PoolMu)
bool SharedMarking = false;

void mark(Marker &M, const void *p) {
  uint32_t b, ix;
  if (!find(p, b, ix)) {
    return;
  }
  Block &B = Blocks[b];
  uint64_t bit = (uint64_t)1 << (ix % 64);
  uint64_t *word = &B.marks[ix / 64];
  if (M.shared) {
    // only the worker that sets the bit traces the object
    if (__atomic_load_n(word, __ATOMIC_RELAXED) & bit || __atomic_fetch_or(word, bit, __ATOMIC_RELAXED) & bit) {
      return;
    }
  } else if (*word & bit) {
    return;
  } else {
    *word |= bit;
  }
  if (B.kind != H_DATA) {
    M.stack.push_back({Base + ((size_t)b << BlockBits) + (B.state == B_SMALL ? (size_t)ix * B.size : 0), b});
  }
}

void trace(Marker &M, char *obj, uint32_t b) {
  Block &B = Blocks[b];
  size_t size = B.state == B_SMALL ? B.size : (size_t)B.count << BlockBits;
  if (B.kind == H_PTRS) {
    for (char *p = obj; p + sizeof(void *) <= obj + size; p += sizeof(void *)) {
      mark(M, *(void **)p);
    }
    return;
  }
  // A false pointer may lead to a free slot with old contents, so nothing in
  // the cell is trusted beyond its own bounds
  edoxaTerm *t = (edoxaTerm *)obj;
  switch (t->tag) {
  case T_REF:
    mark(M, t->ref);
    return;
  case T_STR:
    mark(M, t->str); // into the cell itself, or into the string of a slice
    return;
  case T_CHAN:
  case T_HANDLE:
    mark(M, t->cname);
    return;
  case T_APP:
    mark(M, t->ref);
    if (t->arity <= 0) {
      mark(M, t->env);
      mark(M, t->body);
      return;
    }
    break;
  case T_STRUCT:
    if (t->arity <= 0) { // the name of a constant of pi is in the heap
      mark(M, t->cname);
      return;
    }
    break;
  case T_CLOSURE:
  case T_LAM:
    break;
  default:
    return;
  }
  int64_t n = t->tag == T_CLOSURE ? t->ncap : t->tag == T_LAM ? (int64_t)t->arity + 1 : t->arity;
  char *a = (char *)t->args();
  if (n > 0 && a >= obj && a + n * (int64_t)sizeof(void *) <= obj + size) {
    for (int64_t i = 0; i < n; ++i) {
      mark(M, t->args()[i]);
    }
  }
}

// Give half of the stack away: the older half, which tends to lead to more
void donate(Marker &M) {
  auto half = M.stack.begin() + (std::ptrdiff_t)(M.stack.size() / 2);
  std::lock_guard<std::mutex> L(PoolMu);
  Pool.emplace_back(M.stack.begin(), half);
  PoolSize = Pool.size();
  M.stack.erase(M.stack.begin(), half);
}

void drain(Marker &M) {
  const size_t WorthGiving = 16;
  while (!M.stack.empty()) {
    if (M.shared && M.stack.size() >= WorthGiving &&
        (size_t)Idle.load(std::memory_order_relaxed) > PoolSize.load(std::memory_order_relaxed)) {
      donate(M);
    }
    auto [obj, b] = M.stack.back();
    M.stack.pop_back();
    trace(M, obj, b);
  }
}

// Give the pages of free blocks back to the system, except for those that will be
// used before the next collection: the lowest ones, which are taken first. This
// is slow, and so is using the pages again. (FreeBlocks in ascending order)
void returnPages() {
  const size_t MinRun = 16;
  size_t keep = Threshold / BlockSize, n = FreeBlocks.size();
  for (size_t i = keep; i < n;) {
    size_t end = i;
    while (end < n && FreeBlocks[end] == FreeBlocks[i] + (end - i) && !Blocks[FreeBlocks[end]].returned) {
      ++end;
    }
    if (end - i >= MinRun) {
      madvise(Base + ((size_t)FreeBlocks[i] << BlockBits), (end - i) << BlockBits, MADV_FREE);
      for (size_t j = i; j < end; ++j) {
        Blocks[FreeBlocks[j]].returned = true;
      }
    }
    i = std::max(end, i + 1);
  }
}

} // namespace

HeapStats Stats;
bool GcStress = false;
bool GcFull = false;
std::atomic<bool> GcNextFull{false};
size_t HeapLimitMb = 0;

extern "C" {
char *edoxa_card_base = nullptr;
uint64_t edoxa_card_limit = 0;
uint8_t *edoxa_cards = nullptr;
uint8_t edoxa_card_sink = 0;
}

void heapMarkRoot(Marker &M, const void *p) {
  mark(M, p);
  drain(M);
}

__attribute__((no_sanitize("address"))) void heapMarkRange(Marker &M, const void *lo, const void *hi) {
  uintptr_t a = ((uintptr_t)lo + 7) & ~(uintptr_t)7;
  for (; a + sizeof(void *) <= (uintptr_t)hi; a += sizeof(void *)) {
    mark(M, *(void *const *)a);
    if (!M.stack.empty()) {
      drain(M);
    }
  }
}

bool heapIsLive(const void *p) {
  uint32_t b, ix;
  return !find(p, b, ix) || (Blocks[b].marks[ix / 64] >> (ix % 64) & 1);
}

// Trace an object that is marked already: it is old, and may point to young ones
static void traceOld(Marker &M, uint32_t b, uint32_t ix) {
  Block &B = Blocks[b];
  if (B.kind == H_DATA || !(B.marks[ix / 64] >> (ix % 64) & 1)) {
    return;
  }
  M.stack.push_back({Base + ((size_t)b << BlockBits) + (B.state == B_SMALL ? (size_t)ix * B.size : 0), b});
  drain(M);
}

void heapMarkOld(Marker &M, const void *p) {
  uint32_t b, ix;
  if (Minor && find(p, b, ix)) {
    traceOld(M, b, ix);
  }
}

// What old objects may point to: the H_PTRS objects, which the runtime changes
// in many places, and the objects in the cards that compiled code marked
// Is any of the objects first to last (inclusive) of B marked?
static inline bool anyMarked(const Block &B, uint32_t first, uint32_t last) {
  for (uint32_t w = first / 64; w <= last / 64; ++w) {
    uint64_t bits = B.marks[w];
    if (w == first / 64) {
      bits &= ~(uint64_t)0 << (first % 64);
    }
    if (w == last / 64 && last % 64 != 63) {
      bits &= ((uint64_t)1 << (last % 64 + 1)) - 1;
    }
    if (bits) {
      return true;
    }
  }
  return false;
}

// The old objects that may point to young ones, found before a minor collection
// marks anything: once marking has begun, a young object that it reached would
// look old, and be traced again (with a young list, all of it twice)
std::vector<std::pair<uint32_t, uint32_t>> OldToTrace;

static void findOld() {
  OldToTrace.clear();
  for (size_t b = 0; b < UsedBlocks; ++b) {
    Block &B = Blocks[b];
    if (B.kind != H_PTRS) {
      continue;
    }
    if (B.state == B_SMALL) {
      for (uint32_t w = 0; w < MarkWords; ++w) {
        for (uint64_t bits = B.marks[w]; bits; bits &= bits - 1) {
          OldToTrace.push_back({(uint32_t)b, w * 64 + (uint32_t)__builtin_ctzll(bits)});
        }
      }
    } else if (B.state == B_LARGE && (B.marks[0] & 1)) {
      OldToTrace.push_back({(uint32_t)b, 0});
    }
  }
  size_t cards = (UsedBlocks << BlockBits) >> EDOXA_CARD_BITS;
  uint32_t lastLarge = UINT32_MAX;
  for (size_t c = 0; c < cards; ++c) {
    if (c % 8 == 0 && c + 8 <= cards && !*(uint64_t *)(edoxa_cards + c)) {
      c += 7;
      continue;
    }
    if (!edoxa_cards[c]) {
      continue;
    }
    size_t off = c << EDOXA_CARD_BITS;
    uint32_t b = (uint32_t)(off >> BlockBits);
    Block &B = Blocks[b];
    if (B.state == B_SMALL && B.kind == H_CELL) {
      size_t in = off & (BlockSize - 1);
      uint32_t first = (uint32_t)(in / B.size), last = (uint32_t)((in + CardSize - 1) / B.size);
      last = std::min(last, B.count - 1);
      if (!anyMarked(B, first, last)) {
        continue; // only young objects: they are traced if they are reached
      }
      for (uint32_t ix = first; ix <= last; ++ix) { // the old ones
        if (B.marks[ix / 64] >> (ix % 64) & 1) {
          OldToTrace.push_back({b, ix});
        }
      }
    } else if (B.state == B_LARGE || B.state == B_CONT) {
      b -= B.state == B_CONT ? B.back : 0;
      if (b != lastLarge && Blocks[b].kind == H_CELL && (Blocks[b].marks[0] & 1)) {
        lastLarge = b;
        OldToTrace.push_back({b, 0});
      }
    }
  }
}

void heapRemembered(Marker &M) {
  if (!Minor) {
    return;
  }
  for (auto &O : OldToTrace) {
    traceOld(M, O.first, O.second);
  }
}

// Called by the scheduler with every process stopped
bool heapBeginMark(size_t roots, bool shared) {
  NumRoots = roots;
  NextRoot = 0;
  SharedMarking = shared;
  // Under stress, most collections are minor, to find what the barriers miss
  Minor = !GcNextFull.exchange(false) && !GcFull && Stats.collections > 0 &&
          (GcStress ? Stats.collections % 8 != 0 : Stats.live < MajorAt && SkipMinor == 0);
  if (!Minor && SkipMinor) {
    --SkipMinor;
  }
  if (Minor) {
    ++Stats.minor;
    findOld();
    return true;
  }
  for (size_t b = 0; b < UsedBlocks; ++b) {
    if (Blocks[b].state == B_SMALL) {
      memset(Blocks[b].marks, 0, sizeof Blocks[b].marks);
    } else if (Blocks[b].state == B_LARGE) {
      Blocks[b].marks[0] = 0;
    }
  }
  return false;
}

// Another round of marking, from roots groups of roots
void heapMoreRoots(size_t roots) {
  NumRoots = roots;
  NextRoot = 0;
}

// Take part in marking until everything is marked. markRoots(M, i) marks from the
// i-th group of roots, for i below the number given to heapBeginMark.
void heapMark(const std::function<void(Marker &, size_t)> &markRoots) {
  Marker M;
  M.shared = SharedMarking;
  std::unique_lock<std::mutex> L(PoolMu);
  for (int tries = 0;;) {
    if (NextRoot < NumRoots || !Pool.empty()) {
      ++Active;
      if (NextRoot < NumRoots) {
        size_t i = NextRoot++;
        L.unlock();
        markRoots(M, i);
      } else {
        M.stack = std::move(Pool.back());
        Pool.pop_back();
        PoolSize = Pool.size();
        L.unlock();
        drain(M);
      }
      L.lock();
      --Active;
      tries = 0;
      continue;
    }
    if (Active == 0) {
      return;
    }
    L.unlock();
    ++Idle;
    // short waits: there is work again soon, or the end is near
    while (PoolSize.load(std::memory_order_relaxed) == 0 && tries++ % 64 != 63) {
      std::this_thread::yield();
    }
    if (tries > 1024) {
      std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    --Idle;
    L.lock();
  }
}

void heapSweep(size_t scanned) {
  size_t live = 0;
  FreeBlocks.clear();
  for (auto &K : Partial) {
    for (auto &C : K) {
      C.clear();
    }
  }
  for (size_t b = 0; b < UsedBlocks;) {
    Block &B = Blocks[b];
    size_t n = 1;
    bool used = false;
    if (B.state == B_SMALL) {
      uint32_t c = 0;
      for (uint64_t w : B.marks) {
        c += __builtin_popcountll(w);
      }
      used = c > 0;
      live += (size_t)c * B.size;
      if (used && c < B.count) {
        Partial[B.kind][B.cls].push_back((uint32_t)b);
      }
    } else if (B.state == B_LARGE) {
      n = B.count;
      used = B.marks[0] & 1;
      live += used ? n << BlockBits : 0;
    }
    for (size_t i = 0; i < n && !used; ++i) {
      if (Blocks[b + i].state != B_FREE) {
        Blocks[b + i].state = B_FREE;
        Blocks[b + i].returned = false;
      }
      FreeBlocks.push_back((uint32_t)(b + i));
    }
    b += n;
  }
  ++Stats.collections;
  size_t promoted = live > Stats.live ? live - Stats.live : 0;
  Stats.live = live;
  Stats.peak = std::max<uint64_t>(Stats.peak, live);
  if (Minor) {
    // As much young data as there was live at the last major collection, or
    // more while the old data is still far from the next one
    Threshold = std::max(MinThreshold, std::max(LiveAtMajor, MajorAt - std::min(live, MajorAt)) + scanned);
    // Most of the young survived: they were all traced, and minor collections
    // save nothing until it changes: the next ones (Backoff) mark everything.
    if (promoted > SinceGc.load() / 2) {
      Backoff = std::min<size_t>(2 * Backoff + 1, 64);
      SkipMinor = Backoff;
      Threshold = std::max(MinThreshold, live + scanned); // as before a major one
    } else {
      Backoff = 0;
    }
  } else {
    LiveAtMajor = live;
    Threshold = std::max(MinThreshold, live + scanned);
    // old data may double before it is all marked again
    MajorAt = std::max(2 * MinThreshold, 2 * live);
    if (HeapLimitMb) {
      MajorAt = std::min(MajorAt, (HeapLimitMb << 20) / 2);
    }
  }
  // the cards: from now on only stores into objects that survived this collection count
  memset(edoxa_cards, 0, (UsedBlocks << BlockBits) >> EDOXA_CARD_BITS);
  returnPages();
  std::reverse(FreeBlocks.begin(), FreeBlocks.end());
  SinceGc = 0;
}

void heapInit(int workers) {
  size_t mb = HeapLimitMb;
  // Collections stop every worker, so with many of them there are fewer
  size_t more = MinThreshold * (size_t)std::min(std::max(workers / 4, 1), 4);
  MinThreshold = Threshold = std::max(MinThreshold, mb ? std::min(more, (mb << 20) / 8) : more);
  // Address space only; pages are used when they are first written
  for (size_t bytes = mb ? mb << 20 : (size_t)256 << 30; bytes >= BlockSize; bytes /= 2) {
    char *p = (char *)reserve(bytes + BlockSize);
    if (p) {
      Base = (char *)(((uintptr_t)p + BlockSize - 1) & ~(uintptr_t)(BlockSize - 1));
      MaxBlocks = bytes >> BlockBits;
      break;
    }
  }
  edoxa_card_base = Base;
  edoxa_card_limit = (uint64_t)MaxBlocks << BlockBits;
  edoxa_cards = Base ? (uint8_t *)reserve(edoxa_card_limit >> EDOXA_CARD_BITS) : nullptr;
  Blocks = Base ? (Block *)reserve(MaxBlocks * sizeof(Block)) : nullptr;
  if (!Blocks || !edoxa_cards) {
    dieWith("cannot reserve the heap");
  }
  for (size_t s = 16; s <= MaxSmall;) {
    ClassSize[NumClasses++] = (uint32_t)s;
    s += s < 256 ? 16 : s < 512 ? 64 : s < 1024 ? 128 : s < 2048 ? 256 : s < 4096 ? 512 : 1024;
  }
  for (size_t i = 0, c = 0; i <= MaxSmall / 16; ++i) {
    while (ClassSize[c] < i * 16) {
      ++c;
    }
    ClassOf[i] = (uint8_t)c;
  }
}

// Defined here, with a constant initial value, so that reading it is a plain
// access to thread-local memory, not a call of a C++ wrapper
static thread_local Worker *ThisWorker = nullptr;
void heapSetWorker(Worker *W) { ThisWorker = W; }

// The fast path: a free slot of the block that this worker allocates from.
// ThisWorker is read once, here, before anything can switch to another
// process; after the slow path it is read again (currentWorker).
// The slow path: the budget ran out, a large object, or the block is full.
// The budget has been counted already.
__attribute__((noinline)) static void *allocSlow(HeapKind kind, size_t n) {
  Worker *W = currentWorker();
  if (W->budget < 0) {
    budgetExhausted();
    W = currentWorker();
  }
  if (n > MaxSmall) {
    return allocLarge(kind, n);
  }
  int cls = ClassOf[(n + 15) / 16];
  for (;;) {
    AllocCache &c = W->cache[kind][cls];
    if (c.bits) {
      int i = __builtin_ctzll(c.bits);
      c.bits &= c.bits - 1;
      void *p = c.block + ((size_t)c.word * 64 + i) * c.size;
      if (kind == H_PTRS) {
        memset(p, 0, c.size);
      }
      return p;
    }
    if (c.word + 1 < c.words) {
      ++c.word;
      c.bits = ~c.marks[c.word];
      uint32_t count = (uint32_t)(BlockSize / c.size);
      if (c.word + 1 == c.words && count % 64) {
        c.bits &= ((uint64_t)1 << (count % 64)) - 1;
      }
      continue;
    }
    c = AllocCache();
    maybeCollect();
    W = currentWorker();
    if (W->cache[kind][cls].block == nullptr) {
      refill(W->cache[kind][cls], kind, cls);
    }
  }
}

__attribute__((always_inline)) static inline void *allocate(HeapKind kind, size_t n) {
  Worker *W = ThisWorker;
  if (--W->budget >= 0 && n <= MaxSmall) {
    AllocCache &c = W->cache[kind][ClassOf[(n + 15) / 16]];
    if (c.bits) {
      int i = __builtin_ctzll(c.bits);
      c.bits &= c.bits - 1;
      void *p = c.block + ((size_t)c.word * 64 + i) * c.size;
      if (kind == H_PTRS) {
        memset(p, 0, c.size);
      }
      return p;
    }
  }
  return allocSlow(kind, n);
}

void *heapAlloc(HeapKind kind, size_t n) { return allocate(kind, n); }

// For compiled code, which fills in every field of the cell
extern "C" void *edoxa_alloc_cell(int64_t n) { return allocate(H_CELL, (size_t)n); }
