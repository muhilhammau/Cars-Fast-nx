/* tasm_free.c -- delayed free for small blocks (use-after-free workaround). MIT.
 *
 * The game frees a cutscene object while the task manager still runs it on
 * the next frame (CCpuTaskHandler::run). On Android the freed block stays
 * intact for a while; here malloc reuses it at once and the object's vtable
 * is gone. The newest 4096 small blocks wait in a FIFO (contents untouched)
 * before the real free. Linked with -Wl,--wrap=free (Makefile), so every
 * caller in the binary goes through it, C++ delete included. */
#include <stddef.h>
#include <stdint.h>
#include <switch.h>

extern void __real_free(void *p);
void debugPrintf(const char *fmt, ...);

#define Q_ENTRIES 4096u
#define Q_MAX_CHUNK 8192u

static void *q_ptr[Q_ENTRIES];
static uint32_t q_head, q_count;
static Mutex q_lock;
static unsigned long long q_seen, q_held, q_direct;

/* newlib keeps the chunk size (flags in the low 3 bits) in the word just before
 * the block. Anything that does not look like a small chunk is freed at once. */
static size_t small_chunk(const void *p) {
  if (((uintptr_t)p & 0xFFFu) == 0)
    return 0;
  uint32_t w = ((const uint32_t *)p)[-1] & ~7u;
  return (w >= 16 && w <= Q_MAX_CHUNK) ? w : 0;
}

void __wrap_free(void *p);
void __wrap_free(void *p) {
  if (!p)
    return;
  __atomic_fetch_add(&q_seen, 1, __ATOMIC_RELAXED);
  if (!small_chunk(p)) {
    __atomic_fetch_add(&q_direct, 1, __ATOMIC_RELAXED);
    __real_free(p);
    return;
  }
  void *out = NULL;
  mutexLock(&q_lock);
  if (q_count == Q_ENTRIES)
    out = q_ptr[q_head];
  else
    q_count++;
  q_ptr[q_head] = p;
  q_head = (q_head + 1) % Q_ENTRIES;
  q_held++;
  mutexUnlock(&q_lock);
  if (out)
    __real_free(out);
}

void tasm_free_report(void) {
  mutexLock(&q_lock);
  unsigned n = q_count;
  mutexUnlock(&q_lock);
  debugPrintf("[free] quarantine: %u blocks held now, %llu frees seen, %llu quarantined, %llu freed at once\n",
              n, q_seen, q_held, q_direct);
}
