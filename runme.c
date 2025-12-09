// Copyright 2025
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "allocator.h"

int main(int argc, char *argv[]) {
  size_t heap_size = 8192;
  int seed = 42;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
      heap_size = (size_t)atoi(argv[++i]);
    } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
      seed = atoi(argv[++i]);
    } else if (strcmp(argv[i], "-seed") == 0 && i + 1 < argc) {
      seed = atoi(argv[++i]);
    }
  }
  srand(seed);
  uint8_t *heap = malloc(heap_size);
  if (!heap) {
    return 1;
  }
  uint8_t pat[5] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE};
  for (size_t i = 0; i < heap_size; i++) {
    heap[i] = pat[i % 5];

  }
  if (mm_init(heap, heap_size) != 0) {
    printf("mm_init failed\n");
    free(heap);
    return 1;
  }
  printf("mm_init OK\n");
  void *ptrs[20];
  int count = 0;
  for (int i = 0; i < 20; i++) {
    ptrs[i] = mm_malloc(40 + (rand() % 100));
    if (ptrs[i]) {
      count++;
    }
  }
  printf("Allocated %d blocks\n", count);
  for (int i = 0; i < count; i++) {
    if (ptrs[i]) {
      mm_write(ptrs[i], 0, "test", 5);
    }
  }
  printf("Writes OK\n");
  for (int i = 0; i < count; i += 2) {
    if (ptrs[i]) {
      mm_free(ptrs[i]);
      ptrs[i] = NULL;
    }
  }
  printf("Frees OK\n");
  mm_heap_stats();
  free(heap);
  return 0;
}