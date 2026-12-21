# Rolling logs and snapshots

`tutorials/examples/02_logs_snapshots.vani`

## Rolling logs

For "measure, append, measure, append" data — sensor readings, events —
use a log instead of rewriting one file:

```vani
assert dharafs_log_append("temp", "21.5;") == 0;
assert dharafs_log_append("temp", "21.7;") == 0;
assert dharafs_log_append("temp", "22.0;") == 0;
```

A log named `temp` lives in numbered files `/logs/temp-0001.log`,
`/logs/temp-0002.log`, ... plus a small header `/logs/temp.hdr`. A file
rolls over when it would pass 3,584 bytes, and only the newest 5
generations are kept, so a log that runs forever uses bounded space.

Records are joined as they are — add your own separator (`;` above) or
fixed-width framing. One record is at most 512 bytes.

## Snapshots

A snapshot remembers the whole filesystem at one moment, cheaply (it stores
a sequence number, not a copy):

```vani
assert dharafs_append("/config/mode", "safe") == 0;
assert dharafs_snapshot_create("before-update") == 0;
assert dharafs_append("/config/mode", "experimental") == 0;

dharafs_read("/config/mode", buf);                          // "experimental"
dharafs_snapshot_read("/config/mode", "before-update", buf); // "safe"
```

Output:

```text
/logs/temp-0001.log:
  21.5;21.7;22.0;
/config/mode now:
  experimental
/config/mode in snapshot before-update:
  safe
```

Use one before a risky configuration change, and read the old values back
if the new ones misbehave. There are 8 snapshot slots;
`dharafs_snapshot_delete(name)` frees one. Snapshots last until the next
boot.

Next: [permissions](02_permissions.md).
