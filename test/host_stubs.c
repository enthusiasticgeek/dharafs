/* Host test harness: implements the environment-specific seams every
 * entry point (Tier 1's src/lib.vani AND Tier 2's src/lib_tier2.vani)
 * needs regardless of tier -- block I/O, the allocator, logging.
 * Everything mechanical (buffer/scratch/dirindex/snapshot accessors)
 * is provided by runtime/dharafs_runtime.c and is NOT reimplemented
 * here.
 *
 * Deliberately does NOT implement the media-encryption hook
 * (dharafs_crypto_get_enabled/_encrypt_block/_decrypt_block): Tier 1
 * needs a consumer-provided stub for these (see
 * test/host_stubs_tier1_crypto_stub.c, linked ONLY by Tier 1's own
 * test), while Tier 2 provides a real implementation of the same
 * three names via runtime/dharafs_media_crypto_runtime.c -- the two
 * are mutually exclusive by design (see src/core.vani's own header
 * comment), so this shared file must stay out of that choice
 * entirely rather than picking one and silently breaking the other
 * tier's test.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---- Block I/O: an in-memory "disk" standing in for a real backend. */

/* 4480: covers dharafs_init's 0..2047 log-region scan, Tier 2's
 * media-encryption metadata region (blocks 4000-4127), and the
 * hardening round's own new metadata region (4224-4415: ECC table
 * 4224-4351, wear table 4352-4383, checkpoint pool 4384-4391,
 * write-cursor pool 4392-4399, bad-block bitmap pool 4400-4407,
 * suspect-table pool 4408-4415 -- see README.md for the full layout),
 * rounded up with margin. Tier 1 alone never touches anything past
 * ~2048. */
#define HOST_DISK_BLOCKS 4480
#define HOST_DISK_BLOCK_BYTES 512
static unsigned char g_virtual_disk[HOST_DISK_BLOCKS * HOST_DISK_BLOCK_BYTES];

/* Read-fault injection: one block whose reads fail (I/O error, data
 * untouched on "disk") until cleared with host_fail_read_block(-1). */
static int64_t g_fail_read_block = -1;
int64_t host_fail_read_block(int64_t block_num) { g_fail_read_block = block_num; return 0; }

/* Block-read counter, for performance regression tests (deterministic,
 * unlike timing). */
static int64_t g_read_count = 0;
int64_t host_read_count(void) { return g_read_count; }

int64_t dharafs_backend_read_block(int64_t block_num, int64_t *buf) {
    if (block_num < 0 || block_num >= HOST_DISK_BLOCKS) {
        return -1;
    }
    if (block_num == g_fail_read_block) {
        return -1;
    }
    g_read_count++;
    memcpy(buf, g_virtual_disk + (size_t)block_num * HOST_DISK_BLOCK_BYTES,
           HOST_DISK_BLOCK_BYTES);
    return 0;
}

int64_t dharafs_backend_write_block(int64_t block_num, int64_t *buf) {
    if (block_num < 0 || block_num >= HOST_DISK_BLOCKS) {
        return -1;
    }
    memcpy(g_virtual_disk + (size_t)block_num * HOST_DISK_BLOCK_BYTES, buf,
           HOST_DISK_BLOCK_BYTES);
    return 0;
}

int64_t host_virtual_disk_reset(void) {
    memset(g_virtual_disk, 0, sizeof(g_virtual_disk));
    return 0;
}

/* Bootstrap-only sibling of dharafs_backend_read_block (see
 * src/core.vani's own header comment on dharafs_backend_read_block_
 * once): this host stub has no retry ladder to skip in the first
 * place, so it's simply an alias. A real backend with its own retry
 * logic would give this one a single-attempt-only body instead. */
int64_t dharafs_backend_read_block_once(int64_t block_num, int64_t *buf) {
    return dharafs_backend_read_block(block_num, buf);
}

/* ---- Allocator: calloc, not malloc -- DharaFS relies on freshly
 * allocated scratch/data buffers starting zeroed (e.g. the
 * continuation-block path-bytes region), and calloc also puts ASAN's
 * redzones at the real allocation boundary. */

static int64_t g_alloc_count = 0;
int64_t host_alloc_count(void) { return g_alloc_count; }
int64_t *dharafs_alloc_bytes(int64_t n) {
    g_alloc_count++;
    return (int64_t *)calloc((size_t)n, 1);
}

/* ---- Logging: plain stdout. */

int64_t dharafs_log_puts(const char *s) {
    fputs(s, stdout);
    return 0;
}

int64_t dharafs_log_putc(int64_t c) {
    fputc((int)c, stdout);
    return 0;
}

int64_t dharafs_log_put_hex32(uint32_t v) {
    fprintf(stdout, "%08x", v);
    return 0;
}

/* ---- Wall-clock microseconds (src/recovery.vani's own per-call time
 * budget -- see that file's own header comment for why this replaces
 * DhruvaOS's BCM2835-specific TIMER_CLO). CLOCK_MONOTONIC, truncated
 * to 32 bits -- matches the wraparound-safe `wrapping_sub` arithmetic
 * src/recovery.vani already uses, same convention as a real free-
 * running hardware timer. */
uint32_t dharafs_backend_now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t us = (uint64_t)ts.tv_sec * 1000000ull + (uint64_t)ts.tv_nsec / 1000ull;
    return (uint32_t)us;
}
