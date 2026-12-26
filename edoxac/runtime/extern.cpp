// What extern blocks need at run time: pointers of C that are freed when no term
// refers to them, and calls from C back to Edoxa. The glue that edoxac writes
// uses it through edoxa_extern.h.
#include "rt.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

// ---------------------------------------------------------------------------
// Pointers with a function that frees them (kind k = "T *" free "f")
//
// A term is a handle that points to an Owned object. All handles of a pointer
// share it, so it is the object whose life counts. Table knows the objects
// without keeping them alive: after marking, the collector moves the dead ones
// to Dead (externSweep), and they are freed when the collection is over.

struct Owned {
  void *p;              // null once it has been freed
  void (*free)(void *); // null: it belongs to C, and is only lent
  const char *kind;
  uint64_t number;
  edoxaTerm *parents[1]; // what it was made from, which must live longer
};

struct DeadPointer {
  uint64_t number;
  void *p;
  void (*free)(void *);
};

static std::mutex OwnedMu;
static std::unordered_map<void *, Owned *> Table;
static std::vector<DeadPointer> Dead;
static uint64_t OwnedCount = 0;
static size_t OwnedLimit = 128; // C may run out (of files, say) long before the heap is full
static std::atomic<bool> AnyDead{false};

// After marking, with every process stopped
void externSweep() {
  for (auto I = Table.begin(); I != Table.end();) {
    Owned *O = I->second;
    if (heapIsLive(O)) {
      ++I;
      continue;
    }
    Dead.push_back({O->number, O->p, O->free});
    AnyDead = true;
    I = Table.erase(I);
  }
}

static void freeAll(std::vector<DeadPointer> &Ds) {
  // the newest first: a statement before the database that it was made from
  std::sort(Ds.begin(), Ds.end(), [](const DeadPointer &A, const DeadPointer &B) { return A.number > B.number; });
  for (auto &D : Ds) {
    D.free(D.p);
  }
}

// Not while C code of this process waits for a callback: it may hold a lock
void externFreeDead() {
  if (!AnyDead) {
    return;
  }
  std::vector<DeadPointer> Ds;
  {
    std::lock_guard<std::mutex> L(OwnedMu);
    Ds.swap(Dead);
    AnyDead = false;
  }
  freeAll(Ds);
}

// At the end of the program
void externFreeEverything() {
  externFreeDead();
  std::vector<DeadPointer> Ds;
  for (auto &E : Table) {
    Ds.push_back({E.second->number, E.second->p, E.second->free});
  }
  Table.clear();
  freeAll(Ds);
}

static size_t tableSize() {
  std::lock_guard<std::mutex> L(OwnedMu);
  return Table.size();
}

extern "C" edoxaTerm *edoxa_owned(void *p, void (*free)(void *), const char *kind, edoxaTerm **parents, int32_t n) {
  if (free && tableSize() >= OwnedLimit) {
    gcSafepoint(true);
    if (tableSize() > OwnedLimit / 2) { // old ones may be dead too
      GcNextFull = true;
      gcSafepoint(true);
    }
    size_t Live = tableSize();
    std::lock_guard<std::mutex> L(OwnedMu);
    OwnedLimit = std::max<size_t>(128, 2 * Live);
  }
  Owned *O = (Owned *)edoxa_alloc(sizeof(Owned) + (size_t)n * sizeof(edoxaTerm *));
  O->p = p;
  O->free = free;
  O->kind = kind;
  std::copy(parents, parents + n, O->parents);
  {
    std::lock_guard<std::mutex> L(OwnedMu);
    auto I = Table.find(p);
    if (I != Table.end()) {
      O = I->second; // C gave a pointer that is known: one owner
    } else {
      O->number = ++OwnedCount;
      if (free) {
        Table[p] = O;
      }
    }
  }
  return newHandle(HD_EXTERN, (int64_t)O->number, O);
}

extern "C" void *edoxa_owned_pointer(edoxaTerm *t, int32_t take) {
  t = deref(t);
  if (t->tag != T_HANDLE || t->ctor() != HD_EXTERN) {
    edoxa_fatal("instantiation error: a pointer of an extern block is needed");
  }
  Owned *O = (Owned *)t->name();
  std::lock_guard<std::mutex> L(OwnedMu);
  void *p = O->p;
  if (take && p) {
    O->p = nullptr;
    Table.erase(p);
  }
  return p;
}

std::string showOwned(edoxaTerm *t) {
  Owned *O = (Owned *)t->name();
  return std::string(O->kind) + " " + std::to_string(t->i) + (O->p ? "" : " (freed)");
}

extern "C" edoxaTerm *edoxa_value(const void *bytes, size_t n) {
  static std::atomic<int64_t> Count{0};
  void *p = heapAlloc(H_DATA, std::max<size_t>(n, 1));
  memcpy(p, bytes, n);
  return newHandle(HD_VALUE, ++Count, p);
}

extern "C" const void *edoxa_value_bytes(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_HANDLE || t->ctor() != HD_VALUE) {
    edoxa_fatal("instantiation error: a value of an extern block is needed");
  }
  return t->name();
}

// ---------------------------------------------------------------------------
// Callbacks
//
// While C code runs that was given a closure, a frame on the C stack of the
// process holds it. The C function that stands for it is known by its tag and
// looks for the newest frame with that tag, so C need not pass anything on.

extern "C" void edoxa_callback_push(edoxaCallback *f) {
  edoxaCallback **Top = callbackFrames();
  f->up = *Top;
  *Top = f;
}
extern "C" void edoxa_callback_pop(edoxaCallback *f) { *callbackFrames() = f->up; }

extern "C" int32_t edoxa_callback(const void *tag, edoxaTerm **args, int32_t n, int32_t func) {
  edoxaCallback **Top = callbackFrames();
  if (!Top) {
    fprintf(stderr, "Edoxa runtime error: C called back from a thread of its own\n");
    abort();
  }
  edoxaCallback *f = *Top;
  while (f && f->tag != tag) {
    f = f->up;
  }
  if (!f) {
    edoxa_fatal("C called back after the function that was given the callback had returned");
  }
  int64_t m = edoxa_mark();
  // C code may hold locks of this thread: no preemption, which could move the
  // process to another one
  pinProcess(1);
  int32_t ok = func ? edoxa_apply(f->closure, args, n) : edoxa_call_once(f->closure, args, n);
  ok = ok && (!edoxa_delayed || edoxa_settled(m));
  pinProcess(-1);
  if (!ok) {
    edoxa_undo(m);
  }
  return ok;
}
