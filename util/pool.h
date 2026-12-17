/**
 * @file pool.h
 * @author you
 * @brief Fixed-size pool allocator exercise.
 *
 * If you've tackled arenas, this one should
 * come naturally to you also. With an arena
 * we handed out variable sized chunks. Well,
 * a memory pool is conceptually similar, except
 * we hand out fixed-size chunks. We can also free
 * chunks and re-use them later!
 *
 * You can't do this in an arena because there is
 * no bookkeeping; no way to know the individual
 * object allocation size, and the pointer just
 * increments. But with memory pools we add an
 * extra bit of bookkeeping called a 'free list'
 * to keep track of the chunks which have been
 * freed. Because everything is fixed-size,
 * this is rather easy and avoids
 * memory fragmentation.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef enum {
    POOL_ERR_OK,
    POOL_ERR_ALLOC,
    POOL_ERR_IVARG,
    POOL_ERR_INTERNAL,
    POOL_ERR_NOTFOUND
} pool_err_e;

/**
 * @brief Fixed number of slots that can be returned and reused individually.
 * @req
 * - `pool_err_e err`: Status of the last call, including `POOL_ERR_OK`.
 */
typedef struct pool_s {
    size_t num_chunks;
    size_t chunk_size;

    unsigned char *mem_chunks;
    unsigned char *chunk_occupation;

    pool_err_e err;
} pool_t;

/**
 * @brief Initialize a pool in caller-provided storage.
 * @param[out] pool Uninitialized or destroyed pool.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @post Reject zero sizes or overflow of n slots or n slot pointers with
 * POOL_ERR_IVARG.
 * @post On allocation failure, release partial storage and set err to
 * POOL_ERR_ALLOC.
 */
static inline void pool_pinit(pool_t *const pool, const size_t n,
                              const size_t chunk) {
    if (pool == NULL) {
        return;
    }

    if (n == 0 || chunk == 0) {
        pool->err = POOL_ERR_IVARG;
        return;
    }

    if (n > SIZE_MAX / chunk) {
        pool->err = POOL_ERR_IVARG;
        return;
    }

    unsigned char *mem_chunks = (unsigned char *)calloc(n, chunk);
    unsigned char *free_chunks =
        (unsigned char *)malloc(sizeof(unsigned char) * n);
    if (mem_chunks == NULL || free_chunks == NULL) {
        pool->err = POOL_ERR_ALLOC;
        return;
    }

    pool->num_chunks = n;
    pool->chunk_size = chunk;
    pool->mem_chunks = mem_chunks;
    pool->chunk_occupation = free_chunks;
    for (size_t i = 0; i < n; i++) {
        pool->chunk_occupation[i] = 0;
    }
    pool->err = POOL_ERR_OK;
}

/**
 * @brief Allocate and initialize a pool with all slots available.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @return Pool with status from pool_pinit, or NULL if the object cannot be
 * allocated.
 */
static inline pool_t *pool_init(const size_t n, const size_t chunk) {
    pool_t *pool = (pool_t *)malloc(sizeof(pool_t));
    if (pool == NULL) {
        return NULL;
    }

    pool_pinit(pool, n, chunk);

    return pool;
}

/**
 * @brief Release all pool storage, including slots still in use.
 * @param[in,out] pool Initialized pool or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 */
static inline void pool_destroy(pool_t *const pool, const bool free_self) {
    if (pool == NULL) {
        return;
    }

    if (pool->err != POOL_ERR_IVARG) {
        free(pool->mem_chunks);
        free(pool->chunk_occupation);
    }
    pool->err = POOL_ERR_OK;

    if (free_self) {
        free(pool);
    }
}

/**
 * @brief Reserve one distinct writable slot without moving other slots.
 * @param[in,out] pool Initialized pool.
 * @return A slot of chunk bytes, or NULL with POOL_ERR_INTERNAL if exhausted.
 * @post For chunk equal to sizeof(T), each slot must meet the alignment of T
 * for types up to and including max_align_t.
 */
static inline void *pool_alloc(pool_t *const pool) {
    if (pool == NULL) {
        return NULL;
    }

    size_t chunk_idx = 0;
    while (chunk_idx < pool->num_chunks && pool->chunk_occupation[chunk_idx]) {
        chunk_idx++;
    }

    if (chunk_idx == pool->num_chunks) {
        pool->err = POOL_ERR_INTERNAL;
        return NULL;
    }

    pool->chunk_occupation[chunk_idx] = 1;
    pool->err = POOL_ERR_OK;
    return pool->mem_chunks + chunk_idx * pool->chunk_size;
}

/**
 * @brief Validate a slot in constant time and release it without disturbing
 * other live slots.
 * @param[in,out] pool Initialized pool.
 * @param[in] obj Start of a live slot returned by pool_alloc.
 * @post Foreign and interior pointers set POOL_ERR_NOTFOUND without making a
 * slot available.
 */
static inline void pool_free(pool_t *const pool, void *const obj) {
    if (pool == NULL || obj == NULL) {
        return;
    }

    uintptr_t base = (uintptr_t)pool->mem_chunks;
    uintptr_t address = (uintptr_t)obj;
    uintptr_t offset = address - base;

    // pointer out of bounds
    if (address < base || pool->num_chunks * pool->chunk_size <= offset) {
        pool->err = POOL_ERR_NOTFOUND;
        return;
    }

    // otherwise invalid pointer
    if (offset % pool->chunk_size != 0) {
        pool->err = POOL_ERR_NOTFOUND;
        return;
    }

    size_t chunk_idx = offset / pool->chunk_size;
    pool->chunk_occupation[chunk_idx] = 0;
    pool->err = POOL_ERR_OK;
}
