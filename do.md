# do.md — SOP Eksekusi & Checklist Presisi

Aturan centang: `[x]` **hanya** jika ada output terminal sebagai bukti. Tanpa bukti = tetap `[ ]`.
Semua perintah dijalankan dari root repo: `/data/home/kernel/Solace_trinket-mi_kernel`.
Log panjang selalu ke `/data/tmp/*.log` (bukan `/tmp`: tmpfs hanya 985 M).
Build selalu out-of-tree di `/data/kout` agar working tree repo tetap bersih.

Variabel kerja (export di setiap shell baru):
```bash
export KDIR=/data/home/kernel/Solace_trinket-mi_kernel
export FRAGS="vendor/xiaomi-trinket.config vendor/ginkgo.config ksu.config"
export ODIR=/data/kout
export TMPDIR=/data/tmp
```

---

## TAHAP 0 — Bootstrap, Clone, Audit, Dokumen

- [x] Cek host: `pwd`, `df -h`, `free -h`, `nproc`, `uname -a` — disk `/data` 16 G avail, RAM 7.8 G, 4 vCPU.
- [x] Cek toolchain: `git --version`, `gcc --version`, `make --version`, `python3 --version`, `bc --version` — ada.
- [x] Cek toolchain LLVM: `clang --version`, `ld.lld --version`, `llvm-nm --version` — **SELESAI 2026-12-21**: `/usr/lib/llvm-19/bin`, semua 19.1.7.
- [x] Cek auth: `git config --list --show-origin`, `gh auth status`, `ls -la ~/.ssh` — **tidak siap push**.
- [x] Clone repo: `git clone https://github.com/Lamprozx/Solace_trinket-mi_kernel.git` → 2.9 G.
- [x] `git checkout Experiment` + `git branch --show-current` → `Experiment`.
- [x] `git ls-remote --heads origin` → ketiga branch = `6fc28c0`.
- [x] Clone upstream NoMount: `git clone --depth 1 --branch v2.4.0 https://github.com/maxsteeel/nomount.git /data/upstream/nomount-upstream` → tag `v2.4.0`.
- [x] Clone upstream SuSFS: `git clone --branch gki-android12-5.10 https://gitlab.com/simonpunk/susfs4ksu.git /data/upstream/susfs-upstream` → HEAD `6f9968f2`.
- [x] Tulis `AGENTS.md` di root repo (repo belum punya; salinan identik dari instruksi proyek, `md5 fe9ca1a3cb08fa0f3654dad9ed23d19a`).
- [x] Audit tahap 2 selesai (lihat `decision.md` §1).
- [x] Tulis `decision.md`, `do.md`, `do-not.md`.
- [ ] Commit + push dokumen (Tahap 4). — commit dokumen lokal `d35efce6fbe1` sudah ada (amended, author `Lamprozx`), **push GAGAL: HTTP 403 permission denied** (token GitHub tidak punya izin tulis).

---

## PRASYARAT BLOKER (harus selesai sebelum Commit 1)

- [x] **Toolchain LLVM terpasang.** Verifikasi:
  ```bash
  clang --version && ld.lld --version && llvm-nm --version && llvm-ar --version
  ```
  *Bukti 2026-12-21:* `clang 19.1.7`, `ld.lld 19.1.7`, `llvm-nm`/`llvm-ar`/`llvm-objcopy`/`llvm-strip`/`llvm-readelf` 19.1.7 → exit 0. Konfirmasi: ada `source /data/toolchains/env.sh` (menambah `/usr/lib/llvm-19/bin` ke `PATH`) di setiap shell baru.
- [x] **Dependensi build:** `bison 3.8.2`, `flex 2.6.4`, `libelf-dev`, `cpio`, `zstd`, `lz4`, `device-tree-compiler 1.7.2`, `rsync`, `ccache`, `kmod`; `sudo apt-get clean` sudah dijalankan.
- [x] **Identitas git diset:** `user.name = Lamprozx`, `user.email = 190228883+Lamprozx@users.noreply.github.com` (via `gh api users/Lamprozx`). Commit `d35efce6fbe1` di-amend dengan `--reset-author`.
- [x] **Auth push siap.** Sesi ini: `git push origin Experiment` → `6fc28c03cbc3..fdc51106606f` , `push_exit=0` (izin token sudah diperbaiki pengguna). `git ls-remote --heads origin` → `Experiment = fdc51106606f`.
- [x] **Ruang `/tmp` cukup** — upstream dipindah ke `/data/upstream/`, `TMPDIR=/data/tmp`, build `O=/data/kout`. `/tmp` kosong (44 K terpakai).

---

## COMMIT 1 — `nomount: backport v2.4.0`

**File target (hanya 4 file ini):** `fs/nomount/nomount.c`, `fs/nomount/nomount.h`, `fs/nomount/Kconfig`, `fs/nomount/Makefile`.

Langkah:
```bash
cd $KDIR
SRC=/data/upstream/nomount-upstream/kernel/src
cp -f $SRC/nomount.c $SRC/nomount.h $SRC/Kconfig $SRC/Makefile fs/nomount/
git status --short          # harus hanya 4 file fs/nomount/*
```
Wajib dicek sesudah salin:
```bash
grep -n 'CONFIG_KEYS\|select KEYS' fs/nomount/Kconfig
grep -n 'NM_HAS_GETATTR_REQUEST_MASK\|NM_HAS_XATTR__GET' fs/nomount/Makefile
grep -n 'NOMOUNT_BASE_VERSION' fs/nomount/nomount.h     # harus "24"
```

Verifikasi (tidak boleh ada hook manual):
```bash
grep -rn -E 'nomount_|nm_' fs/namei.c fs/stat.c fs/readdir.c fs/open.c   # harus kosong
grep -n 'nomount' fs/Makefile fs/Kconfig                                # harus tetap ada
```

Cek `.config` + compile objek:
```bash
make O=/data/kout ARCH=arm64 vendor/trinket-perf_defconfig vendor/xiaomi-trinket.config vendor/ginkgo.config ksu.config > /data/tmp/cfg1.log 2>&1
grep -E '^CONFIG_(NOMOUNT|KEYS|KSU_NEXT|KSU_SUSFS|KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS)=y' /data/kout/.config
make -j4 O=/data/kout ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld fs/nomount/nomount.o > /data/tmp/nm_build.log 2>&1; echo "exit=$?"
```
*Pass criteria:*
- `/data/kout/.config` memuat `CONFIG_NOMOUNT=y`, `CONFIG_KEYS=y`, `CONFIG_KSU_NEXT=y`, `CONFIG_KSU_SUSFS=y`, `CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS=y`.
- `/data/kout/fs/nomount/nomount.o` ada, `exit=0`, tanpa `error:`/`-Werror` di `/data/tmp/nm_build.log`.
- `grep -c 'warning:' /data/tmp/nm_build.log` dicatat (bukan pemblokir, tapi jangan ada warning baru dari `nomount.c`).

Commit:
```
nomount: backport v2.4.0
```

### Hasil nyata Commit 1 (2026-12-21) `[FAKTA DARI OUTPUT]`
- [x] Sumber: `/data/upstream/nomount-upstream/kernel/src/` (tag `v2.4.0`, commit `950d2ca`, 2026-12-17). Empat file disalin utuh.
- [x] `git status --short` sebelum commit = **hanya** `M fs/nomount/{Kconfig,Makefile,nomount.c,nomount.h}`; tidak ada file lain.
- [x] `select KEYS` ada (`fs/nomount/Kconfig:6`); `NM_HAS_XATTR__GET` (:24) dan `NM_HAS_GETATTR_REQUEST_MASK` (:29) ada di Makefile; `NOMOUNT_BASE_VERSION "24"` (`nomount.h:25`).
- [x] Tidak ada hook manual: `grep -rn -E 'nomount_|nm_' fs/{namei,stat,readdir,open}.c` → exit 1 (kosong). `fs/Makefile:146` dan `fs/Kconfig:324` tetap utuh.
- [x] Merge config: `cfg_exit=0`. `/data/kout/.config` → `CONFIG_NOMOUNT=y`, `CONFIG_KEYS=y`, `CONFIG_KSU_NEXT=y`, `CONFIG_KSU_SUSFS=y`, `CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS=y`, `CONFIG_LTO/THINLTO/LTO_CLANG=y`, `CFI_CLANG` & `SHADOW_CALL_STACK` **off**.
- [x] Compile: `make ... fs/nomount/nomount.o` → `exit=0`, `error:` = 0 baris, `warning:` = **0** baris, objek 112120 byte, target triple `aarch64-unknown-linux-gnu`. Log: `/data/tmp/commit1_nomount.log`.
- Catatan: karena `CONFIG_LTO_CLANG=y`, `nomount.o` berupa LLVM bitcode (codegen di tahap link). `llvm-nm --defined-only` = 95 simbol, `nm_*` = **86** (angka ini dipakai di Commit 3).
- [x] Commit: `effe010d3290 nomount: backport v2.4.0` (4 file, +1668/−1030).
- [ ] Push: **GAGAL 403** (lihat prasyarat bloker).

---

## COMMIT 2 — `susfs: sync 2.4.0 and fix compile-time symbol hide for compiler clones`

**File target (7 file):**
1. `fs/susfs.c`
2. `kernel/kallsyms.c`
3. `scripts/kallsyms.c`
4. `scripts/link-vmlinux.sh`
5. `drivers/kernelsu/kernel/Kconfig`
6. `drivers/sukisu/kernel/Kconfig`
7. `drivers/xxksu/kernel/Kconfig`

### 2a. `fs/susfs.c` — rename monitor sdcard
```bash
grep -n 'struct fsnotify_group \*g;\|g_watch' fs/susfs.c     # baseline: :2433 dan :2435 (6 ref)
```
- `static struct fsnotify_group *g;` → `susfs_fsnotify_group`
- `static struct watch_dir g_watch` → `susfs_watch_dir_data_media_0` (semua 6 referensi, termasuk `watch_one_dir(&g_watch)` di :2579)
- Hapus `susfs_starts_with` (`fs/susfs.c:52`) — sudah dibuktikan 0 pemanggil internal, 19 pemanggil eksternal ada di `kernel/kallsyms.c` yang ikut dihapus di 2b.

### 2b. `kernel/kallsyms.c` — hapus filter runtime
Hapus blok `#ifdef CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS ... #else ... #endif` di sekitar `s_show()` (≈ baris 594–651) beserta `extern bool susfs_starts_with(...)`.
```bash
grep -n 'susfs_starts_with\|HIDE_KSU_SUSFS_SYMBOLS' kernel/kallsyms.c   # harus kosong
```

### 2c. `scripts/link-vmlinux.sh` — flag kondisional di `kallsyms()`
Sisipkan setelah blok `CONFIG_KALLSYMS_ALL`:
```sh
if [ -n "${CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS}" ]; then
    kallsymopt="${kallsymopt} --ksu-susfs-symbol-hide"
fi
```
Verifikasi: `bash -n scripts/link-vmlinux.sh; echo "exit=$?"` → `exit=0`.

### 2d. `scripts/kallsyms.c` — daftar simbol + matching
- `static int ksu_susfs_symbol_hide;`
- `static const char * const ksu_susfs_prefixes[] = { ...565 simbol upstream..., ...simbol lokal..., NULL };`
  Sumber upstream: `awk '/^diff --git a\/scripts\/kallsyms.c/,/^diff --git a\/scripts\/link-vmlinux.sh/' /data/upstream/susfs-upstream/kernel_patches/50_add_susfs_in_gki-android12-5.10.patch`
- Wajib **masuk**: `susfs_fsnotify_group`, `susfs_watch_dir_data_media_0`.
- Wajib **keluar**: `susfs_starts_with`, `g_watch`.
- **JANGAN** salin `__initcall__kmod_kernelsu__355_187_kernelsu_init6` hardcoded — pakai prefix.
- Matching wajib `exact-or-dot-stem` (ADR-06):
  ```c
  size_t len = strlen(*p);
  if (strncmp(name, *p, len) == 0 && (name[len] == '\0' || name[len] == '.'))
      return 1;
  ```
- Parsing argumen: 4.14 memakai loop `argv` manual (`scripts/kallsyms.c:~772`), **bukan** `getopt_long`. Tambahkan cabang `else if (strcmp(argv[i], "--ksu-susfs-symbol-hide") == 0) ksu_susfs_symbol_hide = 1;`.
- `usage()` diperbarui.

Uji host (gcc, tanpa kernel):
```bash
gcc -O2 -Wall -o /data/tmp/kallsyms_test scripts/kallsyms.c
printf '%016x T vfs_statx\n%016x t ksu_handle_stat_fake_neighbor\n%016x T do_sys_open\n%016x t ksu_handle_stat_fake_neighbor.llvm.123456\n%016x t susfs_fsnotify_group.llvm.99\n%016x t susfs_watch_dir_data_media_0.isra\n%016x t foo.isra.0\n%016x t foo.constprop.0\n%016x T __initcall__kmod_kernelsu6\n%016x t __initcall_234_253_kernelsu_init6\n' 0 0 0 0 0 0 0 0 0 0 > /data/tmp/map.txt
/data/tmp/kallsyms_test --ksu-susfs-symbol-hide < /data/tmp/map.txt > /data/tmp/map.S
```
*Pass criteria (wajib semua):*
- tetap ada: `vfs_statx`, `do_sys_open`
- hilang: semua klon `.llvm.*`, `.isra.*`, `.constprop.*`, `.part.*`, `.cold`, `susfs_*`, `ksu_*`, `__initcall__kmod_kernelsu*`, `__initcall_*_kernelsu_init*`
- kode keluar 0.

### 2e. Tiga `Kconfig` driver — teks bantuan saja
`drivers/{kernelsu,sukisu,xxksu}/kernel/Kconfig` baris :135 / :213 / :187 — perbarui teks `help` agar menyebut penghapusan saat compile (`scripts/kallsyms`), bukan filter runtime. Jangan sentuh `.c` fork driver.

### Verifikasi compile Commit 2
```bash
make -j4 O=/data/kout ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld \
  fs/susfs.o kernel/kallsyms.o fs/namei.o fs/stat.o fs/readdir.o \
  drivers/kernelsu/kernel/kernelsu.o > /data/tmp/c2_build.log 2>&1; echo "exit=$?"
```
*Pass criteria:* `exit=0`; tidak ada `error:`; ketujuh file target berubah di `git status`.

Commit:
```
susfs: sync 2.4.0 and fix compile-time symbol hide for compiler clones
```

### Hasil nyata Commit 2 (2026-12-21) `[FAKTA DARI OUTPUT]`
- [x] `git status --short` sebelum commit = **tepat 7 file** target; `git diff --stat` +1029/−64.
- [x] 2a: `susfs_starts_with` dihapus; `g`/`g_watch` → `susfs_fsnotify_group`/`susfs_watch_dir_data_media_0`. Grep sisa `susfs_starts_with` di `fs/ kernel/ include/ scripts/` = 0; `\bg_watch\b` = 0.
- [x] 2b: filter runtime + `extern susfs_starts_with` hilang dari `kernel/kallsyms.c` (`kernel/kallsyms.o` exit 0).
- [x] 2c: `bash -n scripts/link-vmlinux.sh` → exit 0.
- [x] 2d: array `ksu_susfs_symbols[]` = **966 entri + NULL**; host-test `gcc -O2 -Wall` exit 0:
  - PRESENT: `vfs_statx`, `ksu_handle_stat_fake_neighbor`, `do_sys_open`, `foo.isra.0`
  - HIDDEN: `ksu_handle_stat.{llvm.123456,isra.0,constprop.0,part.1,cold}`, `susfs_fsnotify_group.llvm.99`, `susfs_watch_dir_data_media_0.isra.0`, `__initcall__kmod_kernelsu__1_2_init6`
  - `__initcall_234_253_kernelsu_init6` sengaja **tidak** di daftar (milik Commit 3, filter dinamis).
  - Catatan: map palsu wajib memuat marker `_stext/_etext/_sinittext/_einittext`, kalau tidak → "No valid symbol."
- [x] 2e: tiga Kconfig teks bantuan diperbarui ("Remove ksu and susfs symbols during compile time ..."). Tidak ada `.c` fork driver disentuh.
- [x] Compile: `fs/susfs.o kernel/kallsyms.o fs/namei.o fs/stat.o fs/readdir.o drivers/kernelsu/kernel/` → exit 0, `error:`=0, `warning:`=0. Log `/data/tmp/commit2_build.log`.
  - Jebakan terpecahkan: target `drivers/kernelsu/kernel/kernelsu.o` → "No rule to make target"; pakai `drivers/kernelsu/kernel/`. Driver butuh `security/selinux/flask.h`; dibuat oleh `make security/selinux/` (bukan `make prepare`).
- [x] Commit: `589eb9fb5435` (7 file).

---

## FULL BUILD RESMI + AUDIT `.tmp_kallsyms2.S`

```bash
cd $KDIR
make O=/data/kout ARCH=arm64 vendor/trinket-perf_defconfig vendor/xiaomi-trinket.config vendor/ginkgo.config ksu.config > /data/tmp/cfg3.log 2>&1
grep -E '^CONFIG_(LTO|THINLTO|LTO_CLANG|CFI_CLANG|SHADOW_CALL_STACK|NOMOUNT|KEYS|KSU_NEXT|KSU_SUSFS|KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS)(=| is not set)' /data/kout/.config
make -j4 O=/data/kout ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld > /data/tmp/full_build.log 2>&1; echo "exit=$?"
ls -l /data/kout/vmlinux /data/kout/.tmp_kallsyms2.S /data/kout/System.map
```
*Pass criteria:* `exit=0`; `/data/kout/.tmp_kallsyms2.S` dan `/data/kout/vmlinux` ada; `CONFIG_CFI_CLANG` dan `CONFIG_SHADOW_CALL_STACK` **tidak** aktif.

Decode kallsyms (script kecil, simpan di `/data/tmp/decode.py`):
- Baca `kallsyms_num_syms`, `kallsyms_names`, `kallsyms_token_table` dari `/data/kout/.tmp_kallsyms2.S`.
- *Pass criteria:* jumlah nama ter-decode **==** `kallsyms_num_syms`; seluruh byte habis (tidak ada offset sisa).

Hitung pola pada hasil decode (`/data/tmp/decoded.txt`):
```bash
for p in ksu_ susfs_ kernelsu sukisu xxksu nomount; do echo -n "$p: "; grep -c "^$p" /data/tmp/decoded.txt; done
grep -cE '\bnm_' /data/tmp/decoded.txt
grep -E '^__initcall_.*(ksu|kernelsu|susfs|nomount)' /data/tmp/decoded.txt
```
*Pass criteria saat ini (sebelum Commit 3):* `ksu_` = 0, `susfs_` = 0, `kernelsu` = 1 (`__initcall_234_253_kernelsu_init6` — angka aktual ikut build), `nomount` = 3, `\bnm_` = 86.

Audit non-prefix (tanpa tebak regex):
```bash
for o in /data/kout/drivers/kernelsu/kernel/kernelsu.o /data/kout/fs/susfs.o /data/kout/fs/nomount/nomount.o; do
  llvm-nm --defined-only "$o" | awk '{print $3}' | sed -E 's/\.[a-z]+($|\.).*$//' | sort -u > "/data/tmp/$(basename $o).stem"
done
comm -12 /data/tmp/nomount.o.stem <(sort -u /data/tmp/decoded.txt)
```
*Pass criteria:* setiap simbol milik `nomount.o` yang muncul di `/data/tmp/decoded.txt` dicatat eksplisit untuk Commit 3. `System.map` **bukan** alat ukur.

---

## COMMIT 3 — `kallsyms: hide 4.14 initcall names, nomount symbols, and any remaining leaks`

**File target: hanya `scripts/kallsyms.c`** (laporkan dulu bila butuh file lain).

1. Filter initcall dinamis (ADR-08): `__initcall_` + `strstr` untuk `_kernelsu_init`, `_nomount_init`, `_susfs_init`.
2. Tambah simbol non-prefix hasil audit `.o` (hanya yang terbukti milik KSU/SuSFS).
3. Tambah `nomount_init`, `nomount_exit`, dan simbol `nm_*` milik `fs/nomount/` **per nama eksplisit**.

Verifikasi (incremental relink + decode):
```bash
cd $KDIR && touch scripts/kallsyms.c   # paksa regenerasi tabel kallsyms saat relink
make -j4 O=/data/kout ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld > /data/tmp/c3_build.log 2>&1; echo "exit=$?"
# decode ulang /data/kout/.tmp_kallsyms2.S -> /data/tmp/decoded2.txt
```
*Pass criteria:* `ksu_`=0, `susfs_`=0, `kernelsu`=0, `sukisu`=0, `xxksu`=0, `nomount`=0, `nm_*` NoMount=0, `__initcall_.*(ksu|kernelsu|susfs|nomount)`=0; `/data/kout/System.map` tetap terbentuk dan jumlah entri tidak anjlok tak wajar.

Commit:
```
kallsyms: hide 4.14 initcall names, nomount symbols, and any remaining leaks
```

### Hasil nyata Commit 3 (2026-12-21) `[FAKTA DARI OUTPUT]`
- [x] Uji keunikan ke `/data/tmp/commit3_uniqueness.log`: 37 KSU + 4 NoMount + 86 `nm_*` → semua `exact=1` di `/data/kout/System.map`, 0 definisi di luar `drivers/*ksu/` dan `fs/nomount/`. Pengecualian: `watch_one_dir` hanya ada di `fs/susfs.c` (milik SuSFS, aman); `selinux_hide_set._rs` + `sh_user_path.sh_path` dipangkas (tercakup stem); `is_exec_adbd.kAdbd` → `is_exec_adbd`.
- [x] Filter initcall di `System.map` hanya cocok 2 nama target; 0 initcall lain tersenggol (total `__initcall_` = 1102).
- [x] `scripts/kallsyms.c` +141 baris. `ksu_susfs_symbols[]` = 1091 entri, unik semua (`sort -u` = 1091), tanpa `g`/`count`/`_copy_from_user`/`_copy_to_user`/`__range_ok`/`uaccess_*`.
- [x] Host-test harness (`#define main` + `#include scripts/kallsyms.c`) → `cases=28 failures=0`, exit 0. Log `/data/tmp/c3_unit.out`.
- [x] Timestamp sebelum: `vmlinux` 09:46:58, `.tmp_kallsyms2.S` 09:46:57, `Image.gz-dtb` 09:47:02. Sesudah relink: 10:24:34 / 10:24:33 / 10:24:38 → berubah.
- [x] Relink incremental `make -j4 ... LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld` → `make_exit=0`, `error:` = 0. Log `/data/tmp/commit3_relink.log`.
- [x] Decode: `num_syms 139334 decoded 139334 leftover 0`.
- [x] Tabel: `^ksu_` 0→0, `^susfs_` 0→0, `kernelsu` 1→0, `sukisu` 0→0, `xxksu` 0→0, `nomount` 3→0, `\bnm_` 86→0, `__initcall_.*(ksu|kernelsu|susfs|nomount)` 2→0.
- [x] Selisih 129 = 127 (daftar) + 2 (initcall). 9 nama lain hanya ganti akhiran `.llvm.<hash>` (nama dasar tetap ada). Sisa stem: `kernelsu.o` 8 (7 inti + `g`), `nomount.o` 3 inti, `susfs.o` 0.
- [x] `System.map` tetap 140003 entri dengan simbol KSU/SuSFS/NoMount utuh.
- [x] Commit `1560d99a728e`.

---

## Protokol "Sebelum Edit / Setelah Commit"

**Sebelum edit file:**
1. Baca ulang `decision.md` (§2 ADR) dan `do-not.md`.
2. `git status` bersih (tidak ada sisa perubahan uncommitted).
3. `grep` bukti lokal dulu — jangan menebak isi file.

**Setelah edit + verifikasi lulus:**
1. Update `decision.md` (status milestone + hash) dan `do.md` (centang `[x]` + angka hasil nyata).
2. `git add` **hanya** file target milestone.
3. Commit dengan pesan eksak di atas.
4. `git push origin Experiment` — 1 milestone = 1 commit = 1 push.
5. Cek `git status` bersih dan `git log -1 --oneline`.

### Hasil keputusan `SUS_MEMFD` + packaging AnyKernel3 (2026-12-21) `[FAKTA DARI OUTPUT]`
Langkah (semua read-only terhadap source kernel dan `.config`; 0 file source diubah):
- [x] Inspeksi packaging: `grep -n -i "anykernel|ak3|zip|dtbo|dtb" build/scripts/*.sh build/ckbuild.sh` → `AK3_URL=https://github.com/Flopster101/AnyKernel3` (`ckbuild.sh:70`), `AK3_BRANCH=floppy-reborn` untuk `ginkgo` (`:30`), `AK3_DIR=$WP/AnyKernel3`, `ZIP_PATH=$KDIR/build/Floppy_$FK_VER-$CK_TYPE-$CODENAME-$DATE.zip` (`:216`).
- [x] `post.sh` menyalin `Image.gz-dtb` + `dtbo.img` + `dtb`, lalu `zip -r9 "$ZIP_PATH" * -x '*.git*' README.md *placeholder`. Gerbang kelulusan: `$OUT_IMAGE`, `$OUT_DTBO`, `$OUT_DTB` wajib ada → `dtbo.img`/`dtb` **wajib** disertakan.
- [x] `dtbo_build` (`ckbuild.sh:267`) tanpa syarat → `mkdtboimg.py create $OUT_DTBO --custom0=0 --custom1=0 --page_size=4096 $IN_DTBO_GINKGO`.
- [x] Clone `git clone -q --depth=1 -b floppy-reborn https://github.com/Flopster101/AnyKernel3 /data/upstream/AnyKernel3` → HEAD `508c835`.
- [x] `python3 scripts/dtc/libfdt/mkdtboimg.py create … --page_size=4096 /data/kout/arch/arm64/boot/dts/xiaomi/ginkgo-trinket-overlay.dtbo` → 342.927 B.
- [x] Staging `/data/tmp/ak3_stage`: AK3 tanpa `.git`/`README.md`/`*placeholder` + `Image.gz-dtb` + `dtbo.img` + `dtb` (`qcom-base/trinket.dtb`).
- [x] `zip -r9` → `/data/release/solace-ginkgo-7745b4d97ce6/Solace-ginkgo-Experiment-7745b4d97ce6.zip` (18.490.485 B, 27 entri, `unzip -t` OK).
- [x] Payload cocok: `Image.gz-dtb` `1d7ccca572ad389a72561a688bd98d4f9a858bcf3fc4d68ad8e16f96b16fb9d8`; `dtb` `c13b37372f6cb4e32b1b4f7b22deba695d34ea7a9ea0d1e27d2cc0cc2286a552`.
- [x] `gzip -9 -c /data/kout/System.map > System.map.gz` (1.215.859 B); `cp /data/kout/.config config-ginkgo-ksu-next` (164.687 B).
- [x] `sha256sum … > sha256sums.txt` lalu `sha256sum -c` → ketiga baris OK.
- [x] Tidak ada `.zip`/`.gz`/`.img`/`.dtb` di `git status`; hanya `decision.md` + `do.md`.

Perintah ulang (bila perlu rakit lagi, tanpa menyentuh repo):
```bash
RELDIR=/data/release/solace-ginkgo-<hash>; STAGE=/data/tmp/ak3_stage
mkdir -p "$RELDIR"; rm -rf "$STAGE"; cp -a /data/upstream/AnyKernel3 "$STAGE"
rm -rf "$STAGE/.git" "$STAGE/README.md"; find "$STAGE" -name '*placeholder' -delete
python3 scripts/dtc/libfdt/mkdtboimg.py create "$STAGE/dtbo.img" --custom0=0x0 --custom1=0x0 --page_size=4096 \
  /data/kout/arch/arm64/boot/dts/xiaomi/ginkgo-trinket-overlay.dtbo
cp /data/kout/arch/arm64/boot/Image.gz-dtb "$STAGE/"; cp /data/kout/arch/arm64/boot/dts/xiaomi/qcom-base/trinket.dtb "$STAGE/dtb"
cd "$STAGE" && zip -r9 "$RELDIR/Solace-ginkgo-Experiment-<hash>.zip" * -x '*.git*' README.md '*placeholder'
cd "$RELDIR" && gzip -9 -c /data/kout/System.map > System.map.gz && cp /data/kout/.config config-ginkgo-ksu-next
sha256sum *.zip System.map.gz config-ginkgo-ksu-next > sha256sums.txt && sha256sum -c sha256sums.txt && unzip -l *.zip
```
*Pass criteria:* `unzip -t` tanpa error, payload identik dengan `/data/kout` (sha256), `sha256sum -c` semua OK, `git status` bersih dari file biner.

Sisa pekerjaan: flash di perangkat (AnyKernel3 + matikan modul `rezygisk` dan `nextsusfs` dulu), lalu verifikasi runtime `SUS_MAP` dan stealth simbol.

### Hasil GitHub prerelease `exp-7745b4d97ce6` (2026-12-21) `[FAKTA DARI OUTPUT]`
- [x] `gh auth status` → `Logged in to github.com account Lamprozx`, protocol HTTPS, active.
- [x] `cd /data/release/solace-ginkgo-7745b4d97ce6 && sha256sum -c sha256sums.txt` → ketiga file `OK`, exit 0.
- [x] Cek compiler dari `out/include/generated/compile.h` → `Debian Clang version 19.1.7 (3+b1)` (bukan asumsi).
- [x] Release notes ditulis ke `/data/tmp/release_notes_exp-7745b4d97ce6.md` (di luar repo, tanpa kredensial).
- [x] `gh release create exp-7745b4d97ce6 --target 7745b4d97ce6990718d5e32b1e7ec168be594402 --title "Solace ginkgo Experiment (7745b4d97ce6)" --prerelease --notes-file … <4 aset>` → exit 0.
- [x] `gh release view exp-7745b4d97ce6 --json …` → `isPrerelease:true`, `isDraft:false`, `tagName:exp-7745b4d97ce6`, `targetCommitish:7745b4d97ce6…`, 4 aset dengan ukuran sama seperti folder rilis.
- [x] `git status` hanya `decision.md` + `do.md`; tidak ada file rilis/biner masuk Git.
- [x] Commit `docs: record GitHub prerelease exp-7745b4d97ce6`, push ke `Experiment`.

Perintah ulang (bila perlu rilis baru; ganti hash):
```bash
cd /data/release/solace-ginkgo-<hash> && sha256sum -c sha256sums.txt && gh auth status
gh release create exp-<hash> --target <full-commit> \
  --title "Solace ginkgo Experiment (<hash>)" --prerelease \
  --notes-file /data/tmp/release_notes_exp-<hash>.md \
  Solace-ginkgo-Experiment-<hash>.zip System.map.gz config-ginkgo-ksu-next sha256sums.txt
gh release view exp-<hash> --json url,tagName,isPrerelease,assets
```
*Pass criteria:* `isPrerelease=true`, 4 aset tampil, tag menunjuk commit `Experiment` yang benar, `sha256sum -c` OK.

Catatan: jangan mengubah isi `/data/release/…/` setelah rilis; bila ada build baru, buat folder + tag baru.
