# camoufox-termux-native

[![platform: Termux/Android](https://img.shields.io/badge/platform-Termux%2FAndroid-3DDC84?logo=android&logoColor=white)](https://termux.dev)
[![arch: aarch64](https://img.shields.io/badge/arch-aarch64-blue)](#)
[![no proot / no root](https://img.shields.io/badge/no%20proot-no%20root-success)](#)
[![license: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

> **Part of a two-repo set:**
> **camoufox-termux-native** (this repo — the browser engine) ·
> [**hermes-camofox-termux**](https://github.com/Thr45hx/hermes-camofox-termux) (the Hermes agent integration)
>
> [![companion: hermes-camofox-termux →](https://img.shields.io/badge/companion-hermes--camofox--termux%20%E2%86%92-8A2BE2)](https://github.com/Thr45hx/hermes-camofox-termux)

Run **[Camoufox](https://github.com/daijro/camoufox)** (a Firefox-class, anti-detect browser)
**natively in Termux on Android — no proot, no root** — and drive it with Playwright's Juggler
protocol.

Camoufox ships a `linux-arm64` **glibc** build. Termux is a **Bionic** environment, so the trick
is the same one the native-Termux CLI agents use: run the glibc binary under a private glibc
loader + a Debian `aarch64` lib tree. That part is "just" library plumbing — but two deeper
issues make an untouched Camoufox **crash on Android** regardless. This repo fixes both.

> Status (2026-07): Camoufox `150.0.2-beta.25` runs headless, renders real pages, and speaks the
> full Juggler automation protocol (Playwright-compatible) on a Pixel 9 Pro XL (Android 14+,
> aarch64), **non-root**. `--version`, `--headless --screenshot`, and a live
> `Browser.enable` + navigate round-trip all pass.

---

## The real bugs (it is **not** "Firefox is unsupported on Android")

### 1. `libxul.so` RELR relocations → SIGSEGV in static init

Upstream `libxul.so` ships its **RELR** (packed relative relocation) dynamic tags with bit 27
set — `0x08000024 / 0x08000023 / 0x08000025` instead of the standard
`DT_RELR / DT_RELRSZ / DT_RELRENT = 0x24 / 0x23 / 0x25`. A mainline glibc loader doesn't
recognise the tag, so it **silently skips ~12,700 relative relocations**. Every global
pointer/vtable keeps its link-time (base-0) value, and the process dies the instant a static
constructor calls through one — right at `calling init: libxul.so` (confirmed with `LD_DEBUG`).

**`fix_relr.py`** (patches `libxul.so` in place):
1. Normalises the three RELR tags to `0x24 / 0x23 / 0x25`.
2. glibc then enforces its guard — *"DT_RELR without GLIBC_ABI_DT_RELR dependency"* — which we
   satisfy by injecting a `GLIBC_ABI_DT_RELR` version dependency (the string already exists in
   `.dynstr`; we repurpose the duplicate `GLIBC_2.28` vernaux in libc's verneed group, so there's
   no structural resize).

```bash
python3 fix_relr.py /path/to/camoufox/libxul.so
```

### 2. Android app seccomp → SIGSYS on `set_robust_list` + `rseq`

Even after RELR, a **non-root** run dies with SIGSYS. glibc's dynamic loader/libc registers a
robust-futex list and an rseq area during **early TLS setup — before any `init_array`**, so an
`LD_PRELOAD` constructor can't observe it. Android's app-process seccomp filter SIGSYS-**traps**
two syscalls that aren't in its allowlist:

| syscall | nr (aarch64) | site |
|---------|--------------|------|
| `set_robust_list` | 99 | `ld.so` TLS init |
| `rseq` | 293 | `ld.so` + `libc.so.6` |

(The `glibc.pthread.rseq=0` tunable does **not** help — `ld.so` self-registers rseq before
tunables are parsed.)

Both are **best-effort** in glibc, so **`patch_glibc_seccomp.py`** neutralises their `svc #0`
sites in your **private** Debian glibc copies: `set_robust_list` → `nop`; `rseq` → `movn w0,#0`
(returns −1 so glibc takes its clean rseq-unavailable fallback).

```bash
# point it at the debian-lib dir that holds ld-linux-aarch64.so.1 + libc.so.6
python3 patch_glibc_seccomp.py /path/to/debian-lib
```

`tools/catch_syscall.c` is the tiny custom **ptracer** used to find those syscalls (Termux
`strace` can't trace this glibc process). It's a reusable primitive for *any*
glibc-binary-on-Android SIGSYS hunt: exec the child, catch the SIGSYS signal-delivery-stop, read
`x8` via `PTRACE_GETREGSET`, map the PC to a module+offset via `/proc/<pid>/maps`.

```bash
clang -O2 -o catch_syscall tools/catch_syscall.c
./catch_syscall ./your-glibc-binary --args
```

### 3. DNS times out: Android has no `/etc/resolv.conf`

glibc reads its nameservers from `/etc/resolv.conf`. On Android `/etc` points to the read-only `/system/etc`, which has no such file, so glibc asks
`127.0.0.1:53` and nobody answers. In Camoufox every page ends in "Problem loading page", while `curl` in Termux works, because it uses Android's own resolver.

**The fix:** `/etc/resolv.conf` and `/sdcard/res.conf` are both 16 characters long, so the path inside `libc.so.6` can be swapped in place, without moving anything.

```bash
python3 patch_libc_resolv.py debian-lib/libc.so.6
```

The launcher creates `/sdcard/res.conf` if it is missing. That needs storage permission (`termux-setup-storage`).
The same trick on a static musl binary: [grok-cli-termux-native](https://github.com/Thr45hx/grok-cli-termux-native).

---

## Setup

1. **Loader + libs.** Unzip a Camoufox `lin.arm64` release, and assemble a Debian `bookworm`
   `aarch64` lib tree (`debian-lib/`) containing `ld-linux-aarch64.so.1`, `libc.so.6`, GTK3, X11,
   etc. (extract the `.deb`s; keep **one** libc/loader — don't mix termux-glibc with Debian). The
   `camoufox-bin` interpreter should point at your `debian-lib/ld-linux-aarch64.so.1`.
2. `python3 fix_relr.py libxul.so`
3. `python3 patch_glibc_seccomp.py debian-lib`
4. `python3 patch_libc_resolv.py debian-lib/libc.so.6` *(DNS fix)*
5. Launch with `camoufox-native.sh` (edit the paths at the top). Key env: unset `LD_PRELOAD`
   (Termux's `libtermux-exec` demands versioned Bionic `libc.so`), set
   `LD_LIBRARY_PATH=run-bin:debian-lib`, run the binary directly so `/proc/self/exe` is
   `camoufox-bin` (Firefox finds `libxul`/`omni.ja`/`dependentlibs.list` next to it).

```bash
./camoufox-native.sh --version
./camoufox-native.sh --headless --screenshot ~/shot.png https://example.com
```

## GPU: WebGL in Camoufox, Vulkan and OpenGL in Termux (Tensor G6)

Tested on a Pixel 11 Pro XL (PowerVR C-Series CXTP-48-1536), Android 17 build `CP4A.261205.008.B2`, driver 26.1. No root. Other phones need changes, see below.

A 1024×1024 shader test (`gpu/tests/egltest.c`), milliseconds per frame, same picture:

| | CPU (llvmpipe) | GPU |
|---|---|---|
| Termux program | 398 | **13 to 17** |
| Camoufox's Debian libraries | 82 | **13** |

**Termux programs** (native, bionic). Android ships its Vulkan driver as a HAL module that the normal Vulkan loader cannot use, so Termux falls back to the CPU. `gpu/termux/` is a small driver bridge:

```bash
gpu/build.sh termux
gpu                    # shows the GPU
gpu <program>          # Vulkan on the GPU, OpenGL / OpenGL ES through Mesa zink
```

**On screen with [Termux:GUI](https://github.com/termux/termux-gui):** `gpu/termux/demo` draws a ray-marched 3D scene at 1008×1344 and shows it live, about 50 fps on battery. Termux:GUI hands out Android hardware buffers and the GPU renders straight into them, with no copies.

```bash
pkg install termux-gui-c shaderc vulkan-loader-generic vulkan-headers      # and the Termux:GUI app
sh gpu/termux/demo/build.sh && gpu gpu/termux/demo/demo 30
```

<img src="docs/termux_gui_g6.jpg" width="270" alt="3D scene drawn by a Termux program on the G6 GPU, shown in Termux:GUI">

Compute and offscreen rendering work too. There is no X11 or Wayland window support.

**Camoufox** (glibc). WebGL 2 on the GPU, also headless:

```bash
gpu/build.sh camoufox
```

![WebGL cube in headless Camoufox on the G6 GPU](docs/webgl_g6.png)

- `mini_linker.c` + `vk_powervr_shim.c`: load Android's linker and the vendor driver inside a glibc process and offer it as a Vulkan driver.
- `glxtest.c`: Firefox asks a helper of this name whether the GPU is usable. The Camoufox release does not include it, so WebGL was always off.
- If the build lists missing libraries, put them into `gl-lib/` next to `debian-lib/`. For Debian bookworm we needed `libgbm1 libsensors5 libelf1 libz3-4 libtinfo6 libxml2 libicu72`.
- WebGPU stays off: this Firefox build blocks it on Linux.

**Porting.** The addresses inside Android's linker are looked up at run time, so Android updates should not break that part. Still specific to this driver: the path `vulkan.powervr.so`, the HAL id `"vk0"` and the function pointers at `+0x78 / +0x80 / +0x88` of the device struct.

---

## Automation (Playwright / Juggler)

Use **`--juggler-pipe`** (this build has no TCP `-juggler <port>`). Transport = Playwright pipe:
fd 3 = browser-in, fd 4 = browser-out, JSON `{id, method, params}` messages **`\0`-delimited**;
first command is `Browser.enable {attachToDefaultContext:true}`. `tools/juggler_probe.py` is a
minimal, dependency-free client that proves a full round-trip.

To drive it from Playwright / the `camoufox` package, point `executablePath` at your patched
binary and launch with the env above. On Termux, `playwright-core` rejects `process.platform ==
"android"` — force it to `"linux"` via a Node preload (see the companion repo
**hermes-camofox-termux** for the full Node-side wiring).

---

## What this repo does **not** include

The Camoufox binary, `libxul.so`, `omni.ja`, and the Debian lib tree are **not** committed (they're
large and belong to upstream). Grab a [Camoufox release](https://github.com/daijro/camoufox/releases)
and run the scripts on it.

## Credits

Camoufox by [daijro](https://github.com/daijro/camoufox). The RELR + seccomp diagnosis and the
Termux native-glibc approach were worked out on-device. Contributed as part of the `*-termux-native`
family of ports.

## License

MIT
