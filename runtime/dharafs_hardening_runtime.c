/* DharaFS hardening-round runtime: the scratch/state accessors backing
 * src/ecc.vani, src/badblock.vani, src/suspect.vani, and
 * src/checkpoint.vani -- ported from DhruvaOS's own boot/dharafs_ecc_
 * state.S, boot/dharafs_suspect_state.S, boot/dharafs_wear_state.S, and
 * the write-cursor/checkpoint fields of boot/dharafs_state.S. Every one
 * of these is a pure mechanical one-liner (load/store, no branch/loop),
 * matching runtime/dharafs_runtime.c's own convention exactly -- see
 * that file's own header comment for what this package expects a real
 * consumer to provide instead (block I/O, allocator, logging).
 */
#include <stdint.h>
#include <string.h>

/* ---- ECC: one-sector RAM cache + the one-shot skip-protect flag. */

static uint32_t g_ecc_cache_sector_num = 0;
static uint32_t g_ecc_cache_dirty = 0;
static int64_t g_ecc_cache_buf[512 / 8];
static uint32_t g_ecc_skip_next_protect = 0;

uint32_t dharafs_ecc_cache_get_sector_num(void) { return g_ecc_cache_sector_num; }
uint32_t dharafs_ecc_cache_set_sector_num(uint32_t v) { g_ecc_cache_sector_num = v; return 0; }
uint32_t dharafs_ecc_cache_get_dirty(void) { return g_ecc_cache_dirty; }
uint32_t dharafs_ecc_cache_set_dirty(uint32_t v) { g_ecc_cache_dirty = v; return 0; }
int64_t *dharafs_ecc_cache_buf_get(void) { return g_ecc_cache_buf; }

uint32_t dharafs_ecc_skip_next_protect_set(uint32_t v) { g_ecc_skip_next_protect = v; return 0; }
uint32_t dharafs_ecc_skip_next_protect_get_and_clear(void) {
    uint32_t v = g_ecc_skip_next_protect;
    g_ecc_skip_next_protect = 0;
    return v;
}

/* ---- Bad-block bitmap: 256-byte RAM buffer (2048 bits, one per
 * block of this package's own log region) + dirty/generation/pool-
 * slot bookkeeping for its N-way rotating pool. */

static int64_t g_badblock_bitmap_buf[256 / 8];
static uint32_t g_badblock_bitmap_dirty = 0;
static uint32_t g_badblock_bitmap_last_generation = 0;
static uint32_t g_badblock_bitmap_last_pool_slot = 0;

int64_t *dharafs_badblock_bitmap_buf_get(void) { return g_badblock_bitmap_buf; }
uint32_t dharafs_badblock_bitmap_dirty_get(void) { return g_badblock_bitmap_dirty; }
uint32_t dharafs_badblock_bitmap_dirty_set(uint32_t v) { g_badblock_bitmap_dirty = v; return 0; }
uint32_t dharafs_badblock_bitmap_last_generation_get(void) { return g_badblock_bitmap_last_generation; }
uint32_t dharafs_badblock_bitmap_last_generation_set(uint32_t v) { g_badblock_bitmap_last_generation = v; return 0; }
uint32_t dharafs_badblock_bitmap_last_pool_slot_get(void) { return g_badblock_bitmap_last_pool_slot; }
uint32_t dharafs_badblock_bitmap_last_pool_slot_set(uint32_t v) { g_badblock_bitmap_last_pool_slot = v; return 0; }

/* ---- Suspect table: 120-entry RAM table (same sizing as DhruvaOS's
 * own -- a policy cap, not tied to device geometry) + dirty/count/
 * generation/pool-slot bookkeeping. */

static int64_t g_suspect_buf[512 / 8];
static uint32_t g_suspect_dirty = 0;
static uint32_t g_suspect_count = 0;
static uint32_t g_suspect_last_generation = 0;
static uint32_t g_suspect_last_pool_slot = 0;

int64_t *dharafs_suspect_buf_get(void) { return g_suspect_buf; }
uint32_t dharafs_suspect_dirty_get(void) { return g_suspect_dirty; }
uint32_t dharafs_suspect_dirty_set(uint32_t v) { g_suspect_dirty = v; return 0; }
uint32_t dharafs_suspect_count_get(void) { return g_suspect_count; }
uint32_t dharafs_suspect_count_set(uint32_t v) { g_suspect_count = v; return 0; }
uint32_t dharafs_suspect_last_generation_get(void) { return g_suspect_last_generation; }
uint32_t dharafs_suspect_last_generation_set(uint32_t v) { g_suspect_last_generation = v; return 0; }
uint32_t dharafs_suspect_last_pool_slot_get(void) { return g_suspect_last_pool_slot; }
uint32_t dharafs_suspect_last_pool_slot_set(uint32_t v) { g_suspect_last_pool_slot = v; return 0; }

/* ---- Checkpoint + write-cursor: one shared 512-byte scratch buffer
 * (see src/checkpoint.vani's own header comment for why sharing it is
 * safe) plus write-cursor's own RAM-cached generation/pool-slot. */

static int64_t g_checkpoint_buf[512 / 8];
static uint32_t g_write_cursor_last_generation = 0;
static uint32_t g_write_cursor_last_slot = 0;

int64_t *dharafs_checkpoint_buf_get(void) { return g_checkpoint_buf; }
uint32_t dharafs_write_cursor_last_generation_get(void) { return g_write_cursor_last_generation; }
uint32_t dharafs_write_cursor_last_generation_set(uint32_t v) { g_write_cursor_last_generation = v; return 0; }
uint32_t dharafs_write_cursor_last_slot_get(void) { return g_write_cursor_last_slot; }
uint32_t dharafs_write_cursor_last_slot_set(uint32_t v) { g_write_cursor_last_slot = v; return 0; }

/* ---- Wear table: one-sector RAM cache, same shape as the ECC
 * cache above. */

static uint32_t g_wear_cache_sector_num = 0;
static uint32_t g_wear_cache_dirty = 0;
static int64_t g_wear_cache_buf[512 / 8];

uint32_t dharafs_wear_cache_get_sector_num(void) { return g_wear_cache_sector_num; }
uint32_t dharafs_wear_cache_set_sector_num(uint32_t v) { g_wear_cache_sector_num = v; return 0; }
uint32_t dharafs_wear_cache_get_dirty(void) { return g_wear_cache_dirty; }
uint32_t dharafs_wear_cache_set_dirty(uint32_t v) { g_wear_cache_dirty = v; return 0; }
int64_t *dharafs_wear_cache_buf_get(void) { return g_wear_cache_buf; }

/* ---- Recovery-scan RAM state (src/recovery.vani): never persisted
 * by design -- a restart mid-scan just restarts cleanly. */

static uint32_t g_recovery_active = 0;
static uint32_t g_recovery_scan_cursor = 0;
static uint32_t g_recovery_next_free_blk_found = 0;
static uint32_t g_recovery_highest_seq_found = 0;

uint32_t dharafs_recovery_active_get(void) { return g_recovery_active; }
uint32_t dharafs_recovery_active_set(uint32_t v) { g_recovery_active = v; return 0; }
uint32_t dharafs_recovery_scan_cursor_get(void) { return g_recovery_scan_cursor; }
uint32_t dharafs_recovery_scan_cursor_set(uint32_t v) { g_recovery_scan_cursor = v; return 0; }

/* Read failures seen by the current Tier-3 recovery scan. Non-zero: the
 * directory index rebuilt by that scan may omit a path's newest record
 * (or point at an older version), so it must not be persisted as a
 * trusted snapshot and compaction must not judge liveness from it. */
static uint32_t g_recovery_read_fail = 0;
uint32_t dharafs_recovery_read_fail_get(void) { return g_recovery_read_fail; }
uint32_t dharafs_recovery_read_fail_set(uint32_t v) { g_recovery_read_fail = v; return 0; }
uint32_t dharafs_recovery_next_free_blk_found_get(void) { return g_recovery_next_free_blk_found; }
uint32_t dharafs_recovery_next_free_blk_found_set(uint32_t v) { g_recovery_next_free_blk_found = v; return 0; }
uint32_t dharafs_recovery_highest_seq_found_get(void) { return g_recovery_highest_seq_found; }
uint32_t dharafs_recovery_highest_seq_found_set(uint32_t v) { g_recovery_highest_seq_found = v; return 0; }

/* Persistent scratch for dharafs_badblock_bitmap_persist (ported from
 * DhruvaOS, 2026-11-27): it allocated 512 bytes on EVERY call -- and
 * dharafs_badblock_clear persists immediately, i.e. on every append onto
 * a previously marked block. With a never-freeing consumer allocator (as
 * DhruvaOS's) that is an unbounded leak; on real HW it exhausted the heap. */
static int64_t *g_bb_persist_scratch = 0;
int64_t *dharafs_bb_persist_scratch_get(void) { return g_bb_persist_scratch; }
int64_t dharafs_bb_persist_scratch_set(int64_t *p) { g_bb_persist_scratch = p; return 0; }
/* Persistent dirindex-snapshot buffers (0 = data, 1 = header); see
 * dharafs_snap_buf in src/recovery.vani. */
static int64_t *g_snap_buf[2] = {0, 0};
int64_t *dharafs_snap_buf_get(uint32_t which) { return which < 2u ? g_snap_buf[which] : 0; }
int64_t dharafs_snap_buf_set(uint32_t which, int64_t *p) { if (which < 2u) g_snap_buf[which] = p; return 0; }
uint32_t dharafs_ptr_is_null(int64_t *p) { return p == 0 ? 1u : 0u; }
