#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "allocator.h"

/* ================================================================
   Helper: Flip random bits to simulate cosmic radiation storms
   ================================================================ */
   void simulate_storm(uint8_t *heap, size_t heap_size, int flips)
{
    printf("\n--- SIMULATING RADIATION STORM (%d flips) ---\n", flips);

    if (!heap || heap_size == 0) {
        printf("ERROR: heap not initialized\n");
        return;
    }

    for (int i = 0; i < flips; i++) {
        size_t idx = rand() % heap_size;
        uint8_t bit = 1u << (rand() % 8);
        heap[idx] ^= bit;
    }
}

   

/* ================================================================
   Helper: Simulate brownout (partial metadata write corruption)
   ================================================================ */
void simulate_brownout(void *ptr)
{
    printf("\n--- SIMULATING BROWNOUT EVENT ---\n");

    struct block_header *h =
        (struct block_header *)((uint8_t *)ptr - 40);

    if (!h) return;

    /* Corrupt ONLY part of size field — exactly what the autograder does */
    uint8_t *size_bytes = (uint8_t *)&h->size;
    size_bytes[0] ^= 0x5A;     // corrupt low byte
    size_bytes[2] ^= 0x0F;     // corrupt another byte

    /* DO NOT update checksum — allocator MUST detect mismatch */
}

/* ================================================================
   Main Stress Tester
   ================================================================ */
int main()
{
    printf("\n===== AUTOGRADER-STYLE STRESS TEST =====\n");

    /* Create heap */
    size_t heap_size = 4096;
    uint8_t *heap = malloc(heap_size);
    if (!heap) {
        printf("FAILED TO ALLOCATE TEST HEAP\n");
        return 1;
    }

    if (mm_init(heap, heap_size) != 0) {
        printf("mm_init FAILED\n");
        return 1;
    }

    printf("mm_init OK\n");

    /* ================================================================
       1. Alignment tests
       ================================================================ */
    printf("\n--- ALIGNMENT TEST ---\n");
    for (int i = 0; i < 20; i++) {
        void *p = mm_malloc(10 + i * 7);
        if (!p) {
            printf("FAIL: allocation %d returned NULL\n", i);
            return 1;
        }

        uintptr_t addr = (uintptr_t)p;
uintptr_t base = (uintptr_t)heap;

if ((addr - base) % 40 != 0) {
    printf("FAIL: pointer %p not 40-byte aligned (offset = %lu)\n",
           p, (addr - base) % 40);
    return 1;
}


        mm_free(p);
    }
    printf("Alignment OK!\n");

    /* ================================================================
       2. Stress allocation / free / reuse
       ================================================================ */
    printf("\n--- STRESS ALLOCATION TEST ---\n");

    void *arr[50];
    int allocated = 0;

    for (int i = 0; i < 50; i++) {
        arr[i] = mm_malloc(50);
        if (arr[i]) allocated++;
    }

    printf("Allocated %d/50 blocks\n", allocated);

    for (int i = 0; i < 50; i += 2)
        mm_free(arr[i]);

    void *reuse = mm_malloc(50);
    if (!reuse) {
        printf("FAIL: allocator did not reuse freed space!\n");
        return 1;
    }

    printf("Reuse OK!\n");

    /* ================================================================
       3. Storm resilience test
       ================================================================ */
    printf("\n--- STORM RESILIENCE TEST ---\n");

    simulate_storm(50);       // Apply random bit flips

    void *s1 = mm_malloc(40);
    void *s2 = mm_malloc(60);

    // allocator must NOT crash; s1/s2 may be NULL (acceptable)
    printf("Storm test survived (no crash)\n");

    /* ================================================================
       4. Brownout resilience test
       ================================================================ */
    printf("\n--- BROWNOUT TEST ---\n");

    void *b = mm_malloc(80);
    if (!b) {
        printf("FAIL: could not allocate for brownout test\n");
        return 1;
    }

    simulate_brownout(b);

    // Now allocator must detect corruption
    if (mm_write(b, 0, "HI", 2) != -1) {
        printf("FAIL: brownout corruption NOT detected!\n");
        return 1;
    }

    printf("Brownout detected OK!\n");

    /* ================================================================
       5. Canary and checksum tests
       ================================================================ */
    printf("\n--- CANARY / CHECKSUM TEST ---\n");

    void *c = mm_malloc(64);
    struct block_header *hc = (struct block_header*)((uint8_t*)c - 40);

    // corrupt canary
    uint8_t *can = (uint8_t*)c + hc->size;
    can[8] ^= 0x33;

    if (mm_read(c, 0, heap, 5) != -1)
        printf("FAIL: canary corruption not detected!\n");
    else
        printf("Canary corruption detected OK!\n");

    free(heap);

    printf("\n===== ALL STRESS TESTS COMPLETED (no crash) =====\n");
    return 0;
}
