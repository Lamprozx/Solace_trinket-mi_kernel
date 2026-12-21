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
| Tahap 0 — Env, clone, upstream, audit | **SELESAI & TER-PUSH** | `d35efce6fbe1` | toolchain + identitas OK; push `6fc28c0..fdc5110` exit 0 |
| Commit 1 — `nomount: backport v2.4.0` | **SELESAI & TER-PUSH** | `effe010d3290` | `nomount.o` exit 0, 0 error, 0 warning, aarch64 |
| Commit 2 — `susfs: sync 2.4.0 + compile-time symbol hide` | **SELESAI (compile bersih + host-test lulus)** | `589eb9fb5435` | 6 objek exit 0, 0 error, 0 warning; host-test hide lulus |
| Full build resmi + audit `.tmp_kallsyms2.S` | **SELESAI** | — | `exit=0`; 139463 nama, sisa 0 byte (`/data/tmp/full_build.log`) |
| Commit 3 — `kallsyms: hide initcall/nomount/leaks` | **SELESAI** | `1560d99a728e` | host-test 28/28; relink `exit=0`, 0 `error:`; 139334 nama |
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

**[SELESAI] Push ditolak 403 (sesi lalu).** Izin token sudah diperbaiki pengguna. `git push origin Experiment` pada sesi ini → `6fc28c03cbc3..fdc51106606f  Experiment -> Experiment`, `push_exit=0`. `git ls-remote --heads origin` → `Experiment = fdc51106606f`, `Stable` & `floppy-unity` tetap `6fc28c03cbc3`.

**[ASUMSI / PERLU CEK] Nomount lokal "v23" mungkin sudah dimodifikasi khusus 4.14 oleh pemilik repo.** Belum bisa dibuktikan tanpa compile. `Makefile` lokal juga belum punya deteksi `NM_HAS_GETATTR_REQUEST_MASK` yang ada di upstream — wajib masuk saat backport.

---

### 5.3 Hasil Commit 3 `[FAKTA DARI OUTPUT]`
- File diubah: **hanya** `scripts/kallsyms.c` (+141 baris, 0 hapus).
- Uji keunikan (`/data/tmp/commit3_uniqueness.log`): 37 kandidat KSU, 4 NoMount, dan 86 `nm_*` semuanya `exact=1` di `/data/kout/System.map`, tanpa definisi di luar `drivers/{kernelsu,sukisu,xxksu}/` dan `fs/nomount/`, kecuali `watch_one_dir` (satu-satunya definisi di `fs/susfs.c` = milik SuSFS, aman).
- Entri yang **sengaja tidak** dimasukkan: `g` (1 huruf, ambigu, 2 kemunculan), `selinux_hide_set._rs` dan `sh_user_path.sh_path` (sudah tercakup dot-stem), `is_exec_adbd.kAdbd` diganti `is_exec_adbd` (unik). 7 nama inti dari `kernelsu.o` (`_copy_from_user`, `_copy_to_user`, `count`, `get_user_arg_ptr`, `__range_ok`, `uaccess_disable_not_uao`, `uaccess_enable_not_uao`) dan 3 nama inti dari `nomount.o` (`__modver_attr`, `___modver_attr`, `__raw_spin_unlock`) tetap terlihat.
- Daftar akhir: `ksu_susfs_symbols[]` = 966 + **125** = 1091 entri, 0 duplikat, `NULL` terminator tetap ada.
- Filter initcall dinamis ditambahkan; di `System.map` hanya cocok 2 nama (`__initcall_183_2808_nomount_init5`, `__initcall_234_253_kernelsu_init6`), 0 initcall lain (`__initcall_.*` total 1102). `_susfs_init` 0 kemunculan saat ini (dipersiapkan untuk build lain).
- Host-test (`gcc -O2 -Wall`, harness `#include` langsung ke `is_ksu_susfs_symbol()`): **28 kasus, 0 gagal, exit 0**. HILANG: 3 initcall palsu, `__initcall__kmod_kernelsu__355_187_kernelsu_init6`, `nm_getattr.llvm.123`, `is_exec_adbd.kAdbd`, `selinux_hide_set._rs`. TETAP: `__initcall_100_50_vfs_caches_init6`, `g`, `path_mount_neighbor`, `nm_fake_other_driver`, `vfs_statx`, `count`, `_copy_from_user`, `__range_ok`.
- Tabel pola decode (`/data/tmp/decoded.txt`), sebelum 139463 → sesudah 139334: `^ksu_` 0→0, `^susfs_` 0→0, `kernelsu` 1→0, `sukisu` 0→0, `xxksu` 0→0, `nomount` 3→0, `\bnm_` 86→0, `__initcall_.*(ksu|kernelsu|susfs|nomount)` 2→0. Decode ulang: `num_syms 139334 decoded 139334 leftover 0`.
- Stem audit ulang: `susfs.o` 0 sisa; `kernelsu.o` sisa 8 (7 inti + `g`); `nomount.o` sisa 3 (3 inti).
- Pengurangan `kallsyms_num_syms` = 129, tepat sama dengan target: 127 hasil daftar (124 nama literal + 3 klon bertitik) + 2 initcall. Selisih nama lain hanya 9 simbol yang berganti akhiran `.llvm.<hash>` saat relink (nama dasar sama, masih ada di hasil decode) — bukan simbol kernel yang hilang.
- `/data/kout/System.map` **tetap tidak difilter** (140003 entri; `ksu_` 258, `susfs_` 104, `nomount` 3, `nm_getattr` 1, `dummy_key_instantiate` 1, `watch_one_dir` 1) — berguna untuk debug crash.
- Dua jebakan build yang tercatat: target `drivers/kernelsu/kernel/kernelsu.o` tidak bisa dipanggil langsung (pakai direktori `drivers/kernelsu/kernel/`), dan driver butuh `security/selinux/flask.h` yang dibuat oleh `make security/selinux/` (bukan `make prepare`).

## 5. Pointer Sesi Berikutnya

Commit 1 dan Commit 2 selesai serta ter-push. Langkah berikut: full build resmi ThinLTO di `/data/kout`, lalu audit decode `.tmp_kallsyms2.S` sebelum Commit 3.

### 5.2 Hasil Commit 2 `[FAKTA DARI OUTPUT]`
- 7 file diubah, persis daftar target: `fs/susfs.c`, `kernel/kallsyms.c`, `scripts/kallsyms.c`, `scripts/link-vmlinux.sh`, `drivers/{kernelsu,sukisu,xxksu}/kernel/Kconfig` (+1029/−64).
- `fs/susfs.c`: `susfs_starts_with()` dihapus; `g` → `susfs_fsnotify_group`, `g_watch` → `susfs_watch_dir_data_media_0` (semua 9 referensi, termasuk `fsnotify_init_mark()` dan `fsnotify_alloc_group()`).
- `kernel/kallsyms.c`: blok filter runtime `#ifdef/#ifndef CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS` + `extern susfs_starts_with` dihapus; `s_show()` kembali ke satu `seq_printf`.
- `scripts/link-vmlinux.sh`: flag kondisional `--ksu-susfs-symbol-hide` ditambahkan di `kallsyms()` (setelah `CONFIG_KALLSYMS_ALL`). `bash -n` → exit 0.
- `scripts/kallsyms.c`: array `ksu_susfs_symbols[]` berisi **966 entri** + `NULL`; `ksu_susfs_symbol_hide` + parsing `argv` manual 4.14; matching `exact-or-dot-stem` + prefix `__initcall__kmod_kernelsu`. Entri hardcode `__initcall__kmod_kernelsu__355_187_kernelsu_init6` dan `__initcall_234_253_kernelsu_init6` **tidak** dimasukkan.
- Isi daftar: 563 simbol upstream (564 dikurangi 1 hardcode initcall) + 720 nama lokal (97 dari `susfs.o`, 284 dari `kernelsu.o` ber-prefix KSU, 494 nama `ksu_*` dari `sukisu`/`xxksu`), digabung unik. `susfs_fsnotify_group` dan `susfs_watch_dir_data_media_0` **ada**; `susfs_starts_with`, `g`, `g_watch`, `count`, `_copy_from_user`, `_copy_to_user` **tidak ada**.
- Host-test (`gcc -O2 -Wall`, map palsu + marker `_stext/_etext/_sinittext/_einittext`): `vfs_statx`, `ksu_handle_stat_fake_neighbor`, `do_sys_open`, `foo.isra.0` **tetap ada**; `ksu_handle_stat.{llvm.123456,isra.0,constprop.0,part.1,cold}`, `susfs_fsnotify_group.llvm.99`, `susfs_watch_dir_data_media_0.isra.0`, `__initcall__kmod_kernelsu__1_2_init6` **hilang**; exit 0.
- Compile out-of-tree: `fs/susfs.o`, `kernel/kallsyms.o`, `fs/namei.o`, `fs/stat.o`, `fs/readdir.o`, `drivers/kernelsu/kernel/` → exit 0, 0 `error:`, 0 `warning:`. Log `/data/tmp/commit2_build.log`.
- Catatan operasional: target `drivers/kernelsu/kernel/kernelsu.o` tidak bisa dipanggil langsung; gunakan `drivers/kernelsu/kernel/`. Driver butuh `security/selinux/flask.h` yang dihasilkan saat `make security/selinux/` (bukan `make prepare`).
- Grep sisa: `susfs_starts_with` di `fs/ kernel/ include/ scripts/` = 0; `\bg_watch\b` di `fs/ kernel/ include/` = 0.

### 5.1 Hasil Commit 1 `[FAKTA DARI OUTPUT]`
- Sumber `fs/nomount/*`: `/data/upstream/nomount-upstream/kernel/src/` tag `v2.4.0` (`950d2ca`, 2026-12-17), disalin utuh 4 file.
- `git status` sebelum commit hanya memuat 4 file `fs/nomount/*`.
- `NOMOUNT_BASE_VERSION "24"`; `select KEYS` ada; `NM_HAS_XATTR__GET` + `NM_HAS_GETATTR_REQUEST_MASK` ada.
- Tidak ada hook manual di `fs/{namei,stat,readdir,open}.c` (grep exit 1).
- Merge config `vendor/trinket-perf_defconfig + vendor/xiaomi-trinket.config + vendor/ginkgo.config + ksu.config` → `cfg_exit=0`; `NOMOUNT=y`, `KEYS=y`, `KSU_NEXT=y`, `KSU_SUSFS=y`, `HIDE_KSU_SUSFS_SYMBOLS=y`, LTO/THINLTO/LTO_CLANG=y, CFI_CLANG & SHADOW_CALL_STACK off.
- `make fs/nomount/nomount.o` (LLVM 19, `O=/data/kout`) → `exit=0`, 0 error, **0 warning**; objek 112120 B, triple `aarch64-unknown-linux-gnu`; 95 simbol defined, 86 di antaranya `nm_*`.
- `nomount.o` berupa LLVM bitcode karena LTO; codegen penuh terjadi saat link (full build).
- Commit `effe010d3290` (4 file, +1668/−1030).

### 5.4 Keputusan `SUS_MEMFD`, status packaging AnyKernel3, dan audit `0x60030` `[FAKTA DARI OUTPUT]`

**ADR: `CONFIG_KSU_SUSFS_SUS_MEMFD` DITOLAK, tidak di-backport.** Ikuti upstream `susfs4ksu` v2.4.0. Slot supercall `0x60030` tetap milik `CMD_SUSFS_SET_PRIORITY_UID_FILTER`.

Bukti asal-usul (read-only, tanpa edit):
- `git merge-base --is-ancestor 89d0cfea8365 Experiment` → YES. Commit `89d0cfea8365` (2026-12-07) "FLOPPY: Remove deprecated custom SUSFS MEMFD feature", 10 file, 121 baris dihapus; pesan commit menyatakan fitur ini **tambahan lokal, tidak pernah diadopsi upstream**, dan penghapusannya membebaskan slot `0x60030` untuk `CMD_SUSFS_SET_PRIORITY_UID_FILTER` (v2.4.0).
- Kernel HP `8c65533b9f9c` (2026-11-22) **bukan** keturunan `89d0cfea8365` (jarak 13 commit) → itu sebabnya HP masih punya `SUS_MEMFD=y`.
- Upstream: `git log --all -S "SUS_MEMFD"` hanya 11 commit tahun 2024; `ef9bf416` (2024-07-03) menambah `sus_memfd (experimental)`. Hit `memfd`: tag `1.3.8` = 79, `1.4.2-*` = 0, `origin/master` = 22, `origin/kernel-4.14` (v1.5.5) = 0, worktree v2.4.0 = 0.
- `SUS_MAP` muncul terpisah setahun kemudian: `8a8a96c9` (2025-10-14) "Added new feature: SUS_MAP". Jadi **bukan rename**; `SUS_MEMFD` dihapus, `SUS_MAP` fitur berbeda.
- Kconfig `KSU_SUSFS_SUS_MAP` sendiri menyatakan *"It does NOT support hiding anon memory"* → `SUS_MAP` **tidak** menggantikan blokir `memfd_create`.
- Lokal `Experiment` (`7745b4d97ce6`): `memfd` = 0 hasil di `fs/susfs.c`, `include/linux/susfs.{h,def.h}`, `drivers/kernelsu/kernel/Kconfig`. `out/.config` memuat 12 opsi `KSU_SUSFS_*`, termasuk `SUS_MAP=y` dan `PRIORITY_UID_FILTER=y`.
- `include/linux/susfs_def.h:38 CMD_SUSFS_SET_PRIORITY_UID_FILTER 0x60030` dan `drivers/kernelsu/kernel/supercall/supercall.c:186` menanganinya. Bila pengguna lama mengirim `0x60030` sebagai `ADD_SUS_MEMFD`, ia akan menabrak handler `SET_PRIORITY_UID_FILTER`. [ASUMSI / PERLU CEK] modul `nextsusfs` di HP belum diperiksa.

**Status packaging (lokal, belum diunggah):**
- Repo AK3 resmi proyek: `https://github.com/Flopster101/AnyKernel3`, branch `floppy-reborn` (`build/ckbuild.sh:30`, `:70`); clone read-only di `/data/upstream/AnyKernel3` (HEAD `508c835`).
- `build/ckbuild.sh:267 dtbo_build` dipanggil tanpa syarat, `:268 post_build`; `build/scripts/post.sh` **gagal keluar** bila `$OUT_IMAGE`, `$OUT_DTBO`, atau `$OUT_DTB` tidak ada. Jadi `dtbo.img` + `dtb` **wajib** ikut; zip berisi `Image.gz-dtb` saja akan ditolak alur build resmi. `flash_dtbo` dipanggil di `anykernel.sh:159`.
- Nama zip resmi: `Floppy_$FK_VER-$CK_TYPE-$CODENAME-$DATE.zip` di `$KDIR/build/`.
- Artefak: `/data/release/solace-ginkgo-7745b4d97ce6/`
  - `Solace-ginkgo-Experiment-7745b4d97ce6.zip` — 18.490.485 B, sha256 `65e3d45077c0fe57fff82a81b3f1edfa3c0817a6a0d3284ae5d1a954162468ee`
  - `System.map.gz` — 1.215.859 B, sha256 `2ead84d2df1f84dce886fa22ab6b3983612313a4c111fff081e78c2dfc1a92c2`
  - `config-ginkgo-ksu-next` — 164.687 B, sha256 `e183b58839d3b6fa7bdbcc259031d16393e2307574e84e35a367f809b63f0b69`
  - `sha256sums.txt` — 3 baris, `sha256sum -c` → semua OK
- Isi zip: 27 entri; `Image.gz-dtb` 15.590.752 B (`1d7ccca5…b16fb9d8`, identik dengan `/data/kout`), `dtbo.img` 342.927 B (dibuat dari `ginkgo-trinket-overlay.dtbo` dengan `mkdtboimg.py … --page_size=4096`), `dtb` 285.934 B (`c13b3737…cc2286a552`, identik dengan `qcom-base/trinket.dtb`), plus `anykernel.sh` (`device.name1=ginkgo`, `do.devicecheck=1`, `do.modules=0`), `META-INF/`, `tools/`. `unzip -t` → no errors.
- Tidak ada file biner yang masuk Git; hanya `decision.md` + `do.md` yang di-commit.
- Belum dijalankan di perangkat. Stealth compile-time, boot, dan perilaku `SUS_MAP` **belum terbukti runtime**.

### 5.5 GitHub prerelease `exp-7745b4d97ce6` `[FAKTA DARI OUTPUT]`

- URL: `https://github.com/Lamprozx/Solace_trinket-mi_kernel/releases/tag/exp-7745b4d97ce6`
- Tag: `exp-7745b4d97ce6` → target commit `7745b4d97ce6990718d5e32b1e7ec168be594402` (branch `Experiment`, commit yang menghasilkan `Image.gz-dtb`).
- Judul: `Solace ginkgo Experiment (7745b4d97ce6)`; `isPrerelease: true`, `isDraft: false`, dipublikasikan `2026-12-21T12:32:06Z`.
- Aset terunggah (4, ukuran cocok dengan `/data/release/solace-ginkgo-7745b4d97ce6/`): `Solace-ginkgo-Experiment-7745b4d97ce6.zip` 18.490.485 B, `System.map.gz` 1.215.859 B, `config-ginkgo-ksu-next` 164.687 B, `sha256sums.txt` 277 B.
- Prasyarat lulus: `gh auth status` → login `Lamprozx` (HTTPS); `sha256sum -c sha256sums.txt` → 3/3 OK sebelum unggah.
- Sumber isi release notes: `/data/tmp/release_notes_exp-7745b4d97ce6.md` (di luar repo). Compiler terbukti dari `out/include/generated/compile.h`: `Debian Clang version 19.1.7 (3+b1)`, UTS `4.14.357-Floppy-g6ae7c1804c87-dirty`.
- Tidak ada token/kredensial di teks rilis. `Stable` dan `floppy-unity` tetap `6fc28c03cbc3`.
- Belum ada unduhan/instalasi dari rilis ini; perilaku runtime **belum terbukti**.
