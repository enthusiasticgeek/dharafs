# Reading, writing, renaming, deleting

| Call | Does | Returns |
|---|---|---|
| `dharafs_append(path, data)` | create or replace a file | 0 ok, non-zero error (1 = bad path or too long) |
| `dharafs_read(path, buf)` | read the newest version | length, or negative if absent |
| `dharafs_delete(path)` | delete (writes a tombstone) | 0 ok |
| `dharafs_rename(old, new)` | rename, atomically | 0 ok |
| `dharafs_stat(path, meta)` | owner, group, mode, length | 0 ok |
| `dharafs_list(prefix)` | print every path starting with `prefix` | 0 |

While a background boot scan is still running, calls that write return
**-3** ("recovery active"), and a "not found" read may only mean the scan
has not reached that path yet.

## Buffers

`dharafs_read` copies the whole file into your buffer: give it one of
`dharafs_file_max_len()` bytes (4096). When your buffer is smaller, use
`dharafs_read_raw_cap(path_buf, path_len, buf, cap)` or
`dharafs_read_raw_checked_cap(..., cap, uid, gid)`: a record longer than
`cap` is refused (-1) instead of overrunning your buffer.

## Str and raw forms

Each operation exists in layers:

- `dharafs_append(path: Str, data: Str)` — convenient, for literals.
- `dharafs_append_raw(path_buf, path_len, data_buf, data_len, uid, gid, mode)`
  — byte buffers and explicit lengths, for binary data. **Unchecked.**
- `dharafs_*_checked(..., req_uid, req_gid)` — the same with permission
  checks; returns **-2** when the caller may not do it. Use these for
  anything a user asked for
  ([Permissions](../intermediate/02_permissions.md)).

## Rename is atomic

`dharafs_rename` writes the new name and the old name's tombstone as one
transaction: after a power cut you find the file under exactly one of the
two names. The safe way to replace a file "all or nothing" with data you
produce in steps: write it to a temporary path, then rename over the
target.

That completes the beginner part. Next:
[logs and snapshots](../intermediate/01_logs_snapshots.md).
