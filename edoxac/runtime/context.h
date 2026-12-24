// Switching between C stacks: the processes of a program are coroutines.
#ifndef EDOXART_CONTEXT_H
#define EDOXART_CONTEXT_H

#include <cstddef>
#include <cstdint>

// Save the registers a function must preserve on this stack, store the stack
// pointer in *from, and continue on the stack `to`.
extern "C" void edoxa_switch(void **from, void *to);

// A new stack [lo, hi) on which the first switch calls entry()
void *newContext(char *lo, char *hi, void (*entry)());

struct Stack {
  char *lo = nullptr, *hi = nullptr; // lo is the guard page
};
Stack allocStack(size_t size); // address space; pages are used when touched
void freeStack(Stack s);
size_t guardSize();

#endif
