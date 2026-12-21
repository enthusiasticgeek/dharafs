# Owners, permissions and attributes

`tutorials/examples/03_permissions.vani`

Every file has an owner uid, a group gid and a Unix mode (owner / group /
other, read / write / execute). Root (uid 0) bypasses the checks.

## Checked calls

The `_checked` calls take the uid and gid of whoever asked and return
**-2** when that user may not do it:

```vani
assert dharafs_append("/home/alice/key", "s3cret") == 0;
assert dharafs_chown("/home/alice/key", 1000 as u32, 100 as u32) == 0;
assert dharafs_chmod("/home/alice/key", 384 as u32) == 0;      // 0600

dharafs_read_raw_checked(path, pl, buf, 1000 as u32, 100 as u32);  // alice: 6
dharafs_read_raw_checked(path, pl, buf, 2000 as u32, 100 as u32);  // bob: -2
```

Use the checked forms for every operation a user requested; the unchecked
`Str` forms are for your own trusted code.

## Attributes

Stored in the mode's high bits:

| Attribute | Effect |
|---|---|
| immutable (`dharafs_attr_immutable()`) | no write, delete or rename — the owner included |
| append-only (`dharafs_attr_append_only()`) | content may only grow; no delete |
| system | marks a system file |

```vani
dharafs_set_attr_raw(path, pl, dharafs_attr_immutable(), 1000 as u32, 100 as u32);
dharafs_delete_raw_checked(path, pl, 1000 as u32, 100 as u32);   // refused (-4)
```

Output:

```text
alice reads: 00000006 bytes; bob reads: fffffffe (0xFFFFFFFE = -2, permission denied)
alice deletes the immutable file: fffffffc (refused)
```

Owners may set attributes; only root clears them.

Next: [space and garbage collection](03_gc.md).
