# Introduction

<p align="center"><img src="images/logo.png" alt="DharaFS logo" width="240"></p>

DharaFS is a small filesystem for embedded devices, written in
[vāṇī](https://github.com/enthusiasticgeek/vani-compiler). It keeps the data
a device must never lose — configuration, keys, logs, crash records, small
firmware and data files — and keeps it **crash-safe**: pull the power at any
moment and every file is afterwards either its old version or its new one,
never half-written.

It runs on any 512-byte-block medium (SD cards, raw flash behind a block
layer, a RAM disk in tests) and in any environment that can read and write
a block: the [DhruvaOS](https://github.com/enthusiasticgeek/dhruvaos) kernel,
another RTOS, bare metal, or a host program.

**What it is not:** a filesystem for large media. One file holds a few KB
and the whole log region is about a megabyte (see the
[FAQ](faq.md)) — small on purpose, so that boot recovery and real-time
behaviour stay bounded.

[What DharaFS is for](applications.md) lists the jobs it fits, and the ones
it does not.

## How the tutorials are organised

- **Beginner** — the idea behind a log-structured filesystem, a first
  program, the file API.
- **Intermediate** — logs and snapshots, permissions, space and garbage
  collection, what happens at boot.
- **Advanced** — porting to your hardware, choosing encryption / verified
  I/O / a priority queue, the hardening features, testing.
- **FAQ**.

Every example program is in `tutorials/examples/` and runs on your PC
against an in-memory disk:

```sh
vanic run tutorials/examples/01_hello.vani --backend=c
```
