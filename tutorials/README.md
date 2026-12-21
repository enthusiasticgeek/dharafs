# DharaFS tutorials (mdBook)

Beginner → intermediate → advanced, then an FAQ. The example programs in
`examples/` are complete and run as they are (from the repository root):

```sh
vanic run tutorials/examples/01_hello.vani --backend=c
vanic run tutorials/examples/02_logs_snapshots.vani --backend=c
vanic run tutorials/examples/03_permissions.vani --backend=c
```

Preview the book with `mdbook serve --open` in this directory
(`cargo install mdbook` once). When an API changes, update the chapter and
re-run its example.
