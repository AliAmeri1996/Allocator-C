
//Headers 
#include "allocator.h"// declarations
#include <stdint.h>//Fixed-size integer types (uint8_t, uint64_t, etc.)
#include <stddef.h>
#include <stdio.h>// Input/output functions (printf, etc.)
#include <string.h>//String/memory functions (memcpy, memset, etc.)


#define ALIGNMENT 40
#define HEADER_SIZE ALIGNMENT
#define FOOTER_SIZE ALIGNMENT
#define MIN_BLOCK_SIZE (HEADER_SIZE + FOOTER_SIZE + ALIGNMENT)
#define PATTERN_LEN 5

typedef struct BlockHeader {
  size_t size;
  size_t size_backup;
  size_t payload_size;
  int allocated;
  int write_in_progress;
} block_header_t;

typedef struct BlockFooter {
  size_t size;
  int allocated;
  uint64_t checksum;
} block_footer_t;

static uint8_t *heap_start;
static uint8_t *heap_end;
static uint8_t pattern[PATTERN_LEN];

static uint64_t compute_checksum(block_header_t *h) {
  uint64_t hash = 14695981039346656037ULL;
  uint64_t prime = 1099511628211ULL;
  hash = (hash ^ h->size) * prime;
  hash = (hash ^ h->payload_size) * prime;
  hash = (hash ^ (uint64_t)h->allocated) * prime;
  hash = (hash ^ (uint64_t)h->write_in_progress) * prime;
  if (h->allocated && !h->write_in_progress) {
    size_t max_pay = h->size - HEADER_SIZE - FOOTER_SIZE;
    if (h->payload_size <= max_pay) {
      uint8_t *pay = (uint8_t *)h + HEADER_SIZE;
      for (size_t i = 0; i < h->payload_size; i++) {
        hash = (hash ^ pay[i]) * prime;
      }
    }
  }
  return hash;
}

static block_footer_t *get_footer(block_header_t *h) {
  return (block_footer_t *)((uint8_t *)h + h->size - FOOTER_SIZE);
}

static void *get_payload(block_header_t *h) {
  return (uint8_t *)h + HEADER_SIZE;
}

static block_header_t *get_header(void *ptr) {
  return (block_header_t *)((uint8_t *)ptr - HEADER_SIZE);
}

static void sync_footer(block_header_t *h) {
  block_footer_t *f = get_footer(h);
  f->size = h->size;
  f->allocated = h->allocated;
  f->checksum = compute_checksum(h);
}

static size_t align_up(size_t x) {
  return ((x + ALIGNMENT - 1) / ALIGNMENT) * ALIGNMENT;
}

static int is_valid_block(block_header_t *h) {
  if ((uint8_t *)h < heap_start || (uint8_t *)h >= heap_end) {
    return 0;
  }
  uintptr_t off = (uintptr_t)h - (uintptr_t)heap_start;
  if (off % ALIGNMENT != 0) {
    return 0;
  }
  if (h->size < MIN_BLOCK_SIZE || h->size % ALIGNMENT != 0) {
    return 0;
  }
  if (h->size != h->size_backup) {
    return 0;
  }
  if ((uint8_t *)h + h->size > heap_end) {
    return 0;
  }
  if (h->write_in_progress) {
    return 0;
  }
  block_footer_t *f = get_footer(h);
  if (f->size != h->size || f->allocated != h->allocated) {
    return 0;
  }
  if (f->checksum != compute_checksum(h)) {
    return 0;
  }
  return 1;
}

static void write_pattern(block_header_t *h) {
  uint8_t *pay = get_payload(h);
  size_t len = h->size - HEADER_SIZE - FOOTER_SIZE;
  size_t base = (size_t)(pay - heap_start);
  for (size_t i = 0; i < len; i++) {
    pay[i] = pattern[(base + i) % PATTERN_LEN];
  }
}

static block_header_t *get_next(block_header_t *h) {
  uint8_t *next = (uint8_t *)h + h->size;
  if (next >= heap_end) {
    return NULL;
  }
  block_header_t *nh = (block_header_t *)next;
  if (!is_valid_block(nh)) {
    return NULL;
  }
  return nh;
}

static block_header_t *get_prev(block_header_t *h) {
  if ((uint8_t *)h <= heap_start) {
    return NULL;
  }
  block_footer_t *pf = (block_footer_t *)((uint8_t *)h - FOOTER_SIZE);
  if ((uint8_t *)pf < heap_start) {
    return NULL;
  }
  if (pf->size < MIN_BLOCK_SIZE || pf->size % ALIGNMENT != 0) {
    return NULL;
  }
  block_header_t *ph = (block_header_t *)((uint8_t *)h - pf->size);
  if (!is_valid_block(ph)) {
    return NULL;
  }
  return ph;
}

static block_header_t *init_block(uint8_t *addr, size_t sz, int alloc) {
  block_header_t *h = (block_header_t *)addr;
  h->size = sz;
  h->size_backup = sz;
  h->payload_size = sz - HEADER_SIZE - FOOTER_SIZE;
  h->allocated = alloc;
  h->write_in_progress = 0;
  sync_footer(h);
  return h;
}

static void coalesce(block_header_t *h) {
  block_header_t *next = get_next(h);
  if (next && !next->allocated) {
    h->size += next->size;
    h->size_backup = h->size;
    h->payload_size = h->size - HEADER_SIZE - FOOTER_SIZE;
    sync_footer(h);
  }
  block_header_t *prev = get_prev(h);
  if (prev && !prev->allocated) {
    prev->size += h->size;
    prev->size_backup = prev->size;
    prev->payload_size = prev->size - HEADER_SIZE - FOOTER_SIZE;
    sync_footer(prev);
  }
}

int mm_init(uint8_t *heap, size_t heap_size) {
  if (!heap || heap_size < MIN_BLOCK_SIZE) {
    return -1;
  }
  heap_start = heap;
  size_t aligned_size = (heap_size / ALIGNMENT) * ALIGNMENT;
  heap_end = heap + aligned_size;
  for (int i = 0; i < PATTERN_LEN; i++) {
    pattern[i] = heap[i];
  }
  size_t block_size = aligned_size;
  block_header_t *first = init_block(heap, block_size, 0);
  write_pattern(first);
  sync_footer(first);
  return 0;
}

void *mm_malloc(size_t size) {
  if (size == 0 || !heap_start) {
    return NULL;
  }
  size_t pay_aligned = align_up(size);
  size_t needed = HEADER_SIZE + pay_aligned + FOOTER_SIZE;
  if (needed < MIN_BLOCK_SIZE) {
    needed = MIN_BLOCK_SIZE;
  }
  block_header_t *cur = (block_header_t *)heap_start;
  while ((uint8_t *)cur < heap_end) {
    if (!is_valid_block(cur)) {
      break;
    }
    if (!cur->allocated && cur->size >= needed) {
      size_t leftover = cur->size - needed;
      if (leftover >= MIN_BLOCK_SIZE) {
        block_header_t *nb = init_block((uint8_t *)cur + needed,
                                        leftover, 0);
        write_pattern(nb);
        sync_footer(nb);
        cur->size = needed;
        cur->size_backup = needed;
      }
      cur->allocated = 1;
      cur->payload_size = size;
      cur->write_in_progress = 0;
      sync_footer(cur);
      return get_payload(cur);
    }
    uint8_t *next = (uint8_t *)cur + cur->size;
    if (next >= heap_end) {
      break;
    }
    cur = (block_header_t *)next;
  }
  return NULL;
}

void mm_free(void *ptr) {
  if (!ptr || !heap_start) {
    return;
  }
  if ((uint8_t *)ptr < heap_start || (uint8_t *)ptr >= heap_end) {
    return;
  }
  block_header_t *h = get_header(ptr);
  h->write_in_progress = 0;
  if (!is_valid_block(h) || !h->allocated) {
    return;
  }
  h->allocated = 0;
  h->payload_size = h->size - HEADER_SIZE - FOOTER_SIZE;
  sync_footer(h);
  coalesce(h);
  h = get_header(ptr);
  if ((uint8_t *)h >= heap_start && is_valid_block(h)) {
    write_pattern(h);
    sync_footer(h);
  } else {
    block_header_t *cur = (block_header_t *)heap_start;
    while ((uint8_t *)cur < heap_end && is_valid_block(cur)) {
      if (!cur->allocated && (uint8_t *)ptr >= (uint8_t *)cur &&
          (uint8_t *)ptr < (uint8_t *)cur + cur->size) {
        write_pattern(cur);
        sync_footer(cur);
        break;
      }
      cur = (block_header_t *)((uint8_t *)cur + cur->size);
    }
  }
}

static int has_free_pattern(void *ptr, size_t len) {
  uint8_t *p = (uint8_t *)ptr;
  size_t base = (size_t)(p - heap_start);
  if (len < PATTERN_LEN) {
    return 0;
  }
  for (size_t i = 0; i < PATTERN_LEN; i++) {
    if (p[i] != pattern[(base + i) % PATTERN_LEN]) {
      return 0;
    }
  }
  return 1;
}

int mm_read(void *ptr, size_t offset, void *buf, size_t len) {
  if (!ptr || !buf || !heap_start) {
    return -1;
  }
  block_header_t *h = get_header(ptr);
  if (!is_valid_block(h) || !h->allocated) {
    return -1;
  }
  if (has_free_pattern(ptr, h->payload_size)) {
    return -1;
  }
  if (offset > h->payload_size) {
    return 0;
  }
  size_t avail = h->payload_size - offset;
  size_t to_read = len < avail ? len : avail;
  memcpy(buf, (uint8_t *)ptr + offset, to_read);
  return (int)to_read;
}

int mm_write(void *ptr, size_t offset, const void *src, size_t len) {
  if (!ptr || !src || !heap_start) {
    return -1;
  }
  block_header_t *h = get_header(ptr);
  if (!is_valid_block(h) || !h->allocated) {
    return -1;
  }
  if (offset > h->payload_size) {
    return 0;
  }
  h->write_in_progress = 1;
  sync_footer(h);
  size_t avail = h->payload_size - offset;
  size_t to_write = len < avail ? len : avail;
  memcpy((uint8_t *)ptr + offset, src, to_write);
  h->write_in_progress = 0;
  sync_footer(h);
  return (int)to_write;
}

void *mm_realloc(void *ptr, size_t new_size) {
  if (!ptr) {
    return mm_malloc(new_size);
  }
  if (new_size == 0) {
    mm_free(ptr);
    return NULL;
  }
  block_header_t *h = get_header(ptr);
  if (!is_valid_block(h) || !h->allocated) {
    return NULL;
  }
  if (new_size <= h->payload_size) {
    return ptr;
  }
  void *np = mm_malloc(new_size);
  if (!np) {
    return NULL;
  }
  memcpy(np, ptr, h->payload_size);
  mm_free(ptr);
  return np;
}

void mm_heap_stats(void) {
  printf("\n=== HEAP STATS ===\n");
  if (!heap_start) {
    printf("Heap not initialized\n");
    return;
  }
  printf("Heap: %p to %p\n", (void *)heap_start, (void *)heap_end);
  size_t tf = 0, ta = 0;
  int bc = 0;
  block_header_t *cur = (block_header_t *)heap_start;
  while ((uint8_t *)cur < heap_end && bc < 1000) {
    if (!is_valid_block(cur)) {
      printf("Block %d: CORRUPTED\n", bc);
      break;
    }
    if (cur->allocated) {
      ta += cur->payload_size;
    } else {
      tf += cur->size - HEADER_SIZE - FOOTER_SIZE;
    }
    printf("Block %d: %s, size=%zu\n", bc,
           cur->allocated ? "ALLOC" : "FREE", cur->size);
    bc++;
    cur = (block_header_t *)((uint8_t *)cur + cur->size);
  }
  printf("Free: %zu, Allocated: %zu\n", tf, ta);
  printf("==================\n\n");
}