# decision.md — Kiblat / Single Source of Truth

**Tujuan proyek:** Backport NoMount v2.4.0 + sinkron SuSFS (symbol-hide compile-time) ke kernel Linux 4.14 Xiaomi Redmi Note 8 (`ginkgo` / `trinket`), lalu pastikan tidak ada simbol KSU/SuSFS/NoMount yang bocor di `kallsyms`.
**Repo:** `https://github.com/Lamprozx/Solace_trinket-mi_kernel`
**Branch kerja:** `Experiment` (case-sensitive) — `floppy-unity` dan `Stable` = READ-ONLY.
**Worktree lokal:** `/data/home/kernel/Solace_trinket-mi_kernel`
**Tanggal pembaruan:** 2026-12-21
**HEAD awal (`Experiment`):** `6fc28c03cbc30aa0c78f207eb25478bfc4bb5c7d` — "kernel: module: Do not free code that is still running"

---

## 1. Fakta Baseline Terverifikasi `[FAKTA DARI OUTPUT]`

### 1.1 Host / VPS
| Item | Nilai |
| :--- | :--- |
| OS / kernel host | Linux 6.18.60-instabox, x86_64 |
| CPU | 4 vCPU (`nproc`) |
| RAM | 7.8 GiB (5.7 GiB free) + swap 4.0 GiB |
| Disk `/` | 16 G, 9.9 G avail |
| Disk `/data` | 20 G, 16 G avail (worktree di sini) |
| Disk `/tmp` | **tmpfs 985 M** — dipindah keluar (lihat §1.6); dipakai hanya untuk hal kecil |
| Disk `/data/tmp` | direktori log/tmp build (`TMPDIR`) |
| Disk `/data/kout` | build output out-of-tree (`O=`) |
| Toolchain ada | `git 2.47.3`, `gcc 14.2.0` (x86_64), `make 4.4.1`, `python3 3.13.5`, `bc 1.07.1`, `gh` (login `Lamprozx`) |
| Toolchain LLVM | **TERPASANG 2026-12-21** di `/usr/lib/llvm-19/bin` (paket Debian trixie): `clang 19.1.7`, `ld.lld 19.1.7`, `llvm-nm`/`llvm-ar`/`llvm-objcopy`/`llvm-strip`/`llvm-readelf`/`llvm-objdump`/`llvm-as` 19.1.7 |
| Dependensi build | ditambahkan: `bison 3.8.2`, `flex 2.6.4`, `libelf-dev`, `cpio`, `zstd`, `lz4`, `device-tree-compiler 1.7.2`, `rsync`, `ccache`, `kmod` |
| Env sesi | `source /data/toolchains/env.sh` → `PATH=/usr/lib/llvm-19/bin:$PATH`, `TMPDIR=/data/tmp`, `ODIR=/data/kout` |
| sudo | tersedia passwordless (`sudo -n whoami` → `root`) |
| Identitas Git | `user.name` = `Lamprozx`; `user.email` = noreply GitHub (lihat §1.6) |
| Auth push | `gh auth login` selesai (HTTPS + credential helper); uji push nyata dilakukan di Tahap 3 sesi ini |

### 1.6 Layout disk & toolchain `[FAKTA DARI OUTPUT]`
| Path | Isi |
| :--- | :--- |
| `/data/home/kernel/Solace_trinket-mi_kernel` | worktree repo (branch `Experiment`) |
| `/data/upstream/nomount-upstream` | referensi read-only NoMount (tag `v2.4.0`) |
| `/data/upstream/susfs-upstream` | referensi read-only SuSFS (`gki-android12-5.10`, HEAD `6f9968f2`) |
| `/data/tmp` | `TMPDIR` + log build (`/data/tmp/*.log`) |
| `/data/kout` | build output out-of-tree (`O=/data/kout`) — worktree tetap bersih |
| `/data/toolchains/env.sh` | export PATH LLVM 19 + variabel build |
| `/tmp` | tmpfs 985 M, **kosong** setelah pembersihan |

### 1.2 Branch & commit
| Ref | Hash | Catatan |
| :--- | :--- | :--- |
| `origin/floppy-unity` | `6fc28c0` | sama persis |
| `origin/Stable` | `6fc28c0` | sama persis |
| `origin/Experiment` | `6fc28c0` | sama persis; `git log origin/floppy-unity..origin/Experiment` = **0**, arah sebaliknya = **0** |

Konsekuensi: tidak ada commit pembeda antar branch. Semua perbedaan milestone akan lahir dari branch `Experiment` ini.

### 1.3 NoMount lokal vs upstream
| Item | Lokal `fs/nomount/` | Upstream `/data/upstream/nomount-upstream` (tag `v2.4.0`) |
| :--- | :--- | :--- |
| Layout | 4 file di `fs/nomount/` | `kernel/src/{Kconfig,Makefile,nomount.c,nomount.h}` + `kernel/setup.sh` |
| Versi | `NOMOUNT_BASE_VERSION "23"` (`nomount.h`) | `NOMOUNT_BASE_VERSION "24"` (wire protocol v24) |
| `Kconfig` | **tanpa** `select KEYS` | ada `select KEYS` |
| `Makefile` | ada deteksi `NM_HAS_XATTR__GET`; **tidak ada** blok `NM_HAS_GETATTR_REQUEST_MASK` | ada keduanya |
| `nomount.c` | berbeda besar | `diff` ≈ **2971 baris** (bukan patch kecil; upstream menambah `static_key` UID gating, fast-path backing, `nm_node` unifikasi, dll) |
| Hook VFS manual | **tidak ada** pemanggil `nomount_*`/`nm_*` di `fs/namei.c`, `fs/stat.c`, `fs/readdir.c`, `fs/open.c` | standalone |
| Integrasi tree | `fs/Makefile:146 obj-$(CONFIG_NOMOUNT) += nomount/`; `fs/Kconfig:324 source "fs/nomount/Kconfig"` | via `setup.sh` |

### 1.4 SuSFS lokal vs upstream
| Item | Lokal | Upstream `/data/upstream/susfs-upstream` (`gki-android12-5.10`) |
| :--- | :--- | :--- |
| Versi | `SUSFS_VERSION "v2.4.0"` (`include/linux/susfs.h:13`) | `v2.4.0` |
| HEAD | `6fc28c0` (repo target) | `6f9968f2` — 2026-12-18 19:30:20 +0800 |
| Commit rujukan | — | `088fd87`, `dd96013`, `5c126c2`, `cfa08c3` semuanya ada |
| Monitor sdcard | `static struct fsnotify_group *g;` (`fs/susfs.c:2433`) + `static struct watch_dir g_watch` (`:2435`, 6 ref) | `susfs_fsnotify_group` + `susfs_watch_dir_data_media_0` |
| `susfs_starts_with` | ada (`fs/susfs.c:52`); **0 pemanggil internal**; 19 pemakaian di `kernel/kallsyms.c` | dihapus total (0 kemunculan di patch 50) |
| `kernel/kallsyms.c` | filter runtime `susfs_starts_with(...)` di dalam `s_show()` (≈ baris 594–651, `#ifdef/#ifndef CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS`) | filter runtime dihapus (`088fd87`) |
| `scripts/link-vmlinux.sh` | `kallsyms()` tanpa `--ksu-susfs-symbol-hide` | menambah flag bila `CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS` terisi |
| `scripts/kallsyms.c` | vanilla 4.14, 800 baris, parsing `argv` manual (bukan `getopt_long`), tanpa daftar simbol | daftar **565 simbol** + match `strcmp` + opsi `--ksu-susfs-symbol-hide` |

### 1.5 Driver root & konfigurasi build
| Item | Fakta |
| :--- | :--- |
| Driver dir | `drivers/kernelsu`, `drivers/sukisu`, `drivers/xxksu` — **tidak ada** `drivers/KernelSU/` |
| Pemetaan | `drivers/Makefile:197-199` → `CONFIG_KSU_NEXT/SUKI/XXKSU` → `<dir>/kernel/` |
| Pilihan varian | `drivers/su_variants.Kconfig` (choice `KSU_NEXT` / `KSU_SUKI` / `KSU_XXKSU`, semua `select OVERLAY_FS`) |
| Teks bantuan `KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS` | `drivers/kernelsu/kernel/Kconfig:135`, `drivers/sukisu/kernel/Kconfig:213`, `drivers/xxksu/kernel/Kconfig:187` — ketiganya `default y`, teks lama (masih menyebut runtime `/proc/kallsyms`) |
| Defconfig | `arch/arm64/configs/vendor/trinket-perf_defconfig` (+ `vendor/xiaomi-trinket.config` sebagai `BASE_FRAGMENT`) |
| Fragment | `arch/arm64/configs/vendor/ginkgo.config`, `arch/arm64/configs/{ksu,sukisu,xxksu,droidspaces,crash_key}.config` |
| Opsi kunci di defconfig | `CONFIG_NOMOUNT=y` (:5526), `CONFIG_KEYS=y` (:5757), `CONFIG_KEYS_COMPAT=y` |
| LTO / CFI / SCS | `CONFIG_LTO=y`, `CONFIG_THINLTO=y`, `CONFIG_LTO_CLANG=y` (:314–319); `CONFIG_CFI_CLANG` **off** (:320); `CONFIG_SHADOW_CALL_STACK` **off** (:323) |
| Fragment KSU | `ksu.config`: `CONFIG_KSU_NEXT=y`, `CONFIG_KSU_SUSFS=y`, `CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS=y` (:23) |
| Fragment lain | `sukisu.config:27` dan `xxksu.config:29` juga `...HIDE_KSU_SUSFS_SYMBOLS=y` |
| Build script | `build/ckbuild.sh` (DEFCONFIG :67, BASE_FRAGMENT :68, GINKGO_FRAGMENT :15) → `build/scripts/build.sh` (`LLVM=1 LLVM_IAS=1`, `CC=clang`, `LD=ld.lld`, `NM=llvm-nm`); `DO_FLTO` default `0` (build.sh:73–75 hanya mematikan THINLTO bila `DO_FLTO=1`) |

---

## 2. Keputusan Arsitektur Terkunci (ADR)

**ADR-01 — Hanya branch `Experiment`.**
`floppy-unity` dan `Stable` READ-ONLY. Semua commit & push ke `Experiment`. Alasan: instruksi pemilik repo; `Stable` adalah rilis, `floppy-unity` adalah cermin upstream.

**ADR-02 — NoMount standalone, tanpa hook VFS manual.**
Bukti: `fs/namei.c`, `fs/stat.c`, `fs/readdir.c`, `fs/open.c` bersih dari `nomount_*`/`nm_*`. Integrasi cukup `fs/Makefile` + `fs/Kconfig` (sudah ada). Alasan: versi upstream v2.4.0 memakai mekanisme internal sendiri; hook manual = risiko regresi VFS 4.14.

**ADR-03 — Backport NoMount = penggantian utuh `fs/nomount/*` dari `v2.4.0`, bukan patch bertarget.**
Bukti: diff `nomount.c` ≈ 2971 baris, versi lokal 23 vs upstream 24, upstream menambah `static_key` UID gating dan unifikasi `nm_node`. Alasan: patch parsial tidak realistis dan rawan setengah-implementasi.

**ADR-04 — Target utama `CONFIG_KSU_NEXT` (`drivers/kernelsu/kernel/`), tanpa patch resmi `KernelSU/`.**
Bukti: `ksu.config` menyetel `CONFIG_KSU_NEXT=y`; tidak ada `drivers/KernelSU/`. Alasan: repo memakai fork; patch `10_enable_susfs_for_ksu.patch` upstream tidak pernah diterapkan mentah.

**ADR-05 — Symbol-hide dipindah ke compile time (`scripts/kallsyms.c`), filter runtime dihapus.**
Bukti: upstream `088fd87` menghapus filter di `kernel/kallsyms.c`; `dd96013` mengganti `strncmp` → `strcmp` exact karena prefix match menyembunyikan simbol sah. Alasan: filter runtime meninggalkan nama simbol di `.rodata` kallsyms; compile-time menghapusnya dari image.

**ADR-06 — Pencocokan `exact-or-dot-stem`, bukan `strcmp` polos dan bukan `strncmp` buta.**
```c
size_t len = strlen(*p);
if (strncmp(name, *p, len) == 0 && (name[len] == '\0' || name[len] == '.'))
    return 1;
```
Alasan: klon compiler (`susfs_fsnotify_group.llvm.12345`, `x.isra.0`, `x.constprop.0`, `x.part.1`, `x.cold`) harus ikut hilang, tetapi `susfs_sus_path_app_strings_running` tidak boleh tertelan oleh `susfs_sus_path_app_strings`. `strncmp` buta di sini = bug `dd96013`.

**ADR-07 — Daftar simbol = 565 simbol upstream (patch 50) + simbol lokal `fs/susfs.c` + `drivers/{kernelsu,sukisu,xxksu}` (total historis ≈ 1225).**
Wajib masuk: `susfs_fsnotify_group`, `susfs_watch_dir_data_media_0`. Wajib keluar: `susfs_starts_with`, `g_watch`. Prefix `__initcall__kmod_kernelsu` dipertahankan. Alasan: build lokal punya simbol yang tidak ada di GKI 5.10.

**ADR-08 — Filter initcall 4.14 bersifat dinamis, tanpa hardcode angka.**
```c
if (strncmp(name, "__initcall_", 11) == 0 &&
    (strstr(name, "_kernelsu_init") ||
     strstr(name, "_nomount_init") ||
     strstr(name, "_susfs_init")))
    return 1;
```
Alasan: nama `__initcall_234_253_kernelsu_init6` berubah setiap build (counter/baris linker). Upstream malah meng-hardcode `__initcall__kmod_kernelsu__355_187_kernelsu_init6` — pola itu DILARANG dipakai di sini.

**ADR-09 — Bukti hide hanya dari decode `out/.tmp_kallsyms2.S` + `llvm-nm --defined-only` per `.o`, bukan `System.map`, bukan regex tebakan.**
`System.map` masih memuat simbol yang sudah dibuang dari `kallsyms_names`. Alasan: `System.map` dibuat dari `nm vmlinux`, bukan dari tabel kallsyms terkompresi.

**ADR-10 — Simbol `nm_*` milik NoMount di-hide lewat daftar eksplisit per nama, bukan prefix `nm_`.**
Bukti historis: 86 simbol `\bnm_` ada di beban kernel dan tetap 86 setelah hide. Alasan: `nm_` juga dipakai kode non-NoMount; prefix buta = risiko menyembunyikan simbol sah dan memutus modul lain.

**ADR-11 — `fs/nomount/Kconfig` harus `select KEYS`, dan `CONFIG_KEYS=y` wajib tetap aktif di `out/.config`.**
Bukti: `CONFIG_KEYS=y` sudah ada di defconfig, tetapi `Kconfig` lokal belum menyatakan dependensi.

---

## 3. Status Milestone

| Tahap | Status | Commit | Hasil uji |
| :--- | :--- | :--- | :--- |
| Tahap 0 — Env, clone, upstream, audit | **SELESAI** | `d35efce6fbe1` | toolchain + identitas OK; push **gagal 403** |
| Commit 1 — `nomount: backport v2.4.0` | **SELESAI (compile bersih)** | `effe010d3290` | `nomount.o` exit 0, 0 error, 0 warning, aarch64 |
| Commit 2 — `susfs: sync 2.4.0 + compile-time symbol hide` | belum mulai | — | butuh clang + host-gcc untuk `scripts/kallsyms.c` |
| Full build resmi + audit `.tmp_kallsyms2.S` | belum mulai | — | butuh clang/lld + ±? GB disk |
| Commit 3 — `kallsyms: hide initcall/nomount/leaks` | belum mulai | — | butuh full build |
| Commit dokumen ini | Tahap 4 sesi 2026-12-21 | `d35efce6fbe1` | push tertunda |

---

## 4. Perbedaan vs Asumsi `AGENTS.md` & Open Questions

**[FAKTA] Upstream SuSFS lebih baru dari asumsi.** HEAD = `6f9968f2` (2026-12-18 19:30 +0800). Dua commit di atas `cfa08c3`:
- `3fae6ad6` "KernelSU: Sync with upstream"
- `6f9968f2` "KernelSU: fix seccomp_filter_release WARN on 6.6 in disable_seccomp"
`git diff --stat cfa08c38..HEAD` → **hanya** `kernel_patches/KernelSU/10_enable_susfs_for_ksu.patch` (1 file, +22/−17). Tidak menyentuh 7 file target Commit 2, jadi **bukan** stop condition. Tetap dicatat.

**[FAKTA] Branch tidak berbeda.** Ketiga branch = `6fc28c0`. Tidak ada "commit baru di `Experiment`/`floppy-unity`" yang mengubah asumsi.

**[SELESAI] Toolchain LLVM.** Dipasang 2026-12-21 (`clang`/`ld.lld`/`llvm-*` 19.1.7). Bloker ini tertutup.

**[SELESAI] Identitas & auth push.** `gh auth login` selesai sebagai `Lamprozx` (HTTPS + credential helper); identitas Git lokal diset ke `Lamprozx` + noreply GitHub. Kredensial tidak pernah dicetak/disimpan.

**[SELESAI] `/tmp` tmpfs 985 M hampir penuh.** Pada 2026-12-21 kedua clone upstream dipindah ke `/data/upstream/`, log/tmp build ke `/data/tmp/`, dan build output ke `/data/kout/`. `/tmp` kembali kosong (44 K).

**[SELESAI] Izin `sudo`.** Pengguna menyetujui pemasangan toolchain. Terpakai ±97 M di `/usr/lib/llvm-19`; `apt-get clean` sudah dijalankan.

**[BLOKER] Push ditolak 403.** `git push -u origin Experiment` → `remote: Permission to Lamprozx/Solace_trinket-mi_kernel.git denied to Lamprozx.` + `fatal: ... error: 403`. `gh api repos/Lamprozx/Solace_trinket-mi_kernel` mengembalikan `permissions.push = true`, jadi repo mengizinkan; yang kurang adalah izin pada token (fine-grained PAT `github_pat_*` tanpa `Contents: Read and write`). `git ls-remote` (baca) berhasil. Butuh token baru / refresh izin dari pengguna.

**[ASUMSI / PERLU CEK] Nomount lokal "v23" mungkin sudah dimodifikasi khusus 4.14 oleh pemilik repo.** Belum bisa dibuktikan tanpa compile. `Makefile` lokal juga belum punya deteksi `NM_HAS_GETATTR_REQUEST_MASK` yang ada di upstream — wajib masuk saat backport.

---

## 5. Pointer Sesi Berikutnya

Commit 1 selesai secara lokal (`effe010d3290`). Langkah berikut: (1) selesaikan izin tulis token GitHub lalu push `d35efce6fbe1` + `effe010d3290` ke `Experiment`; (2) mulai **Commit 2** sesuai `do.md` (7 file target), termasuk host-test `scripts/kallsyms.c` dengan `gcc`.

### 5.1 Hasil Commit 1 `[FAKTA DARI OUTPUT]`
- Sumber `fs/nomount/*`: `/data/upstream/nomount-upstream/kernel/src/` tag `v2.4.0` (`950d2ca`, 2026-12-17), disalin utuh 4 file.
- `git status` sebelum commit hanya memuat 4 file `fs/nomount/*`.
- `NOMOUNT_BASE_VERSION "24"`; `select KEYS` ada; `NM_HAS_XATTR__GET` + `NM_HAS_GETATTR_REQUEST_MASK` ada.
- Tidak ada hook manual di `fs/{namei,stat,readdir,open}.c` (grep exit 1).
- Merge config `vendor/trinket-perf_defconfig + vendor/xiaomi-trinket.config + vendor/ginkgo.config + ksu.config` → `cfg_exit=0`; `NOMOUNT=y`, `KEYS=y`, `KSU_NEXT=y`, `KSU_SUSFS=y`, `HIDE_KSU_SUSFS_SYMBOLS=y`, LTO/THINLTO/LTO_CLANG=y, CFI_CLANG & SHADOW_CALL_STACK off.
- `make fs/nomount/nomount.o` (LLVM 19, `O=/data/kout`) → `exit=0`, 0 error, **0 warning**; objek 112120 B, triple `aarch64-unknown-linux-gnu`; 95 simbol defined, 86 di antaranya `nm_*`.
- `nomount.o` berupa LLVM bitcode karena LTO; codegen penuh terjadi saat link (full build).
- Commit `effe010d3290` (4 file, +1668/−1030).
