# AGENTS.md — Solace_trinket-mi_kernel (Linux 4.14 / trinket-ginkgo)

Dokumen ini adalah konstitusi kerja untuk AI agent di repositori `https://github.com/Lamprozx/Solace_trinket-mi_kernel` (berbasis upstream FloppyKernel `floppy-unity`, target perangkat Xiaomi Redmi Note 8 / `ginkgo` / `trinket`, Linux `4.14`).

## 1. Status Branch & Aturan Git (CASE-SENSITIVE)
- **Branch default:** `floppy-unity` — **READ-ONLY** (jangan di-commit / di-push).
- **Branch stabil:** `Stable` — **READ-ONLY** (jangan di-commit / di-push).
- **Branch kerja aktif:** `Experiment` (huruf `E` besar; **bukan** `experiment`) — seluruh perubahan, dokumen `.md`, dan commit hanya boleh masuk ke sini.
- **Anti-kehilangan workspace:** 1 milestone = 1 commit terpisah = langsung `git push origin Experiment`. Dilarang menumpuk perubahan uncommitted setelah milestone selesai.
- **Keamanan kredensial:** Gunakan kredensial Git/SSH/GitHub CLI yang sudah tersedia di VPS. Dilarang meminta, mencetak, menyimpan, atau meng-commit token/password ke file mana pun.

## 2. Sistem 4 File Memori (Wajib untuk Menjaga Presisi DeepSeek)
Model tetap bisa mengalami *context drift* saat sesi panjang berisi log kernel/diff besar. Karena itu, proyek ini memakai 4 file di root repo:

| File | Peran | Kapan Dibaca / Diperbarui |
| :--- | :--- | :--- |
| **`AGENTS.md`** | Konstitusi, arsitektur, alur commit, dan aturan global | Dibaca pertama kali tiap sesi baru |
| **`decision.md`** | **KIBLAT / Single Source of Truth**: tujuan akhir, keputusan arsitektur terkunci (ADR), baseline repo aktual, status commit terbaru + hash, hasil audit angka nyata, dan *open questions* | Dibuat tepat setelah clone & audit awal; **wajib dibaca ulang sebelum mulai setiap commit** dan **wajib diperbarui setiap selesai milestone** |
| **`do.md`** | **SOP Eksekusi & Checklist Presisi**: daftar langkah terkecil, file target eksak, perintah build/verifikasi persis, dan kriteria lulus (*pass criteria*) | Dibuat tepat setelah clone & audit awal; centang `[x]` hanya jika ada bukti output terminal |
| **`do-not.md`** | **Pagar Merah / Daftar Larangan**: seluruh jebakan teknis, kesalahan sesi sebelumnya, dan batasan file agar agent tidak mengulang bug yang sama | Dibuat tepat setelah clone & audit awal; **wajib dicek sebelum setiap edit file dan sebelum setiap commit** |

**Aturan hemat konteks:** Simpan log panjang (`make`, `llvm-nm`, diff besar) ke `/data/tmp/*.log`, lalu tampilkan/baca hanya ringkasan dan baris error relevan agar *context window* tidak cepat kotor.

## 3. Spesifikasi Target & Upstream Referensi
- **Repo target:** `https://github.com/Lamprozx/Solace_trinket-mi_kernel` (branch `Experiment`).
- **Upstream referensi (READ-ONLY di `/tmp`, jangan copy-paste mentah patch 5.10):**
  - NoMount: `https://github.com/maxsteeel/nomount` — tag `v2.4.0` (17 Des 2026) -> `/data/upstream/nomount-upstream`.
  - SuSFS: `https://gitlab.com/simonpunk/susfs4ksu` — branch `gki-android12-5.10`, ref commit `088fd87`, `dd96013`, `5c126c2`, `cfa08c3` (s/d 18 Des 2026; wajib cek bila ada commit lebih baru) -> `/data/upstream/susfs-upstream`.
- **Pilihan driver root di repo (verifikasi ulang di `drivers/su_variants.Kconfig` & `drivers/Makefile`):**
  - `CONFIG_KSU_NEXT` -> `drivers/kernelsu/kernel/` (fragment: `ksu.config`) — **target utama `ginkgo`**.
  - `CONFIG_KSU_SUKI` -> `drivers/sukisu/kernel/` (fragment: `sukisu.config`).
  - `CONFIG_KSU_XXKSU` -> `drivers/xxksu/kernel/` (fragment: `xxksu.config`).
  - Ketiga varian menghasilkan objek gabungan bernama `kernelsu.o`. Repo ini tidak memakai folder `KernelSU/` resmi.
- **Konfigurasi & Toolchain Build Resmi (verifikasi ulang di `build/scripts/build.sh`):**
  - Defconfig dasar: `vendor/trinket-perf_defconfig`.
  - Fragment wajib: `vendor/xiaomi-trinket.config` (`BASE_FRAGMENT`) + `vendor/ginkgo.config` (opsi lain di script: `vendor/laurel_sprout.config`, `vendor/unified.config`) + `ksu.config` (opsional lainnya: `sukisu.config`, `xxksu.config`, `droidspaces.config`, `crash_key.config`).
  - Toolchain & linker: `LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld` (referensi sebelumnya memakai Clang 19, `KBUILD_CFLAGS += -fuse-ld=lld`).
  - LTO default aktif: `CONFIG_LTO=y`, `CONFIG_THINLTO=y`, `CONFIG_LTO_CLANG=y`.
  - Baseline sebelumnya di perangkat `ginkgo`: `CONFIG_CFI_CLANG` dan `CONFIG_SHADOW_CALL_STACK` tidak aktif (wajib cek ulang di `out/.config`).
  - Opsi wajib aktif pada `out/.config` akhir: `CONFIG_NOMOUNT=y`, `CONFIG_KEYS=y`, `CONFIG_KSU_NEXT=y`, `CONFIG_KSU_SUSFS=y`, `CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS=y`.

## 4. Rencana Milestone Berurutan (Branch `Experiment`)

### Tahap 0 — Bootstrap, Clone, Audit Awal, & Dokumen Kiblat
- Cek resource VPS (`df -h`, `free -h`, `nproc`), toolchain (`clang`, `ld.lld`, `llvm-nm`, `gcc`, `make`, `python3`, `git`), dan status autentikasi Git remote (tanpa mencetak rahasia).
- Clone repo ke workspace kerja, pastikan berada di branch `Experiment`.
- Clone kedua upstream referensi secara read-only ke `/data/upstream/nomount-upstream` dan `/data/upstream/susfs-upstream`.
- Audit menyeluruh tree lokal vs upstream (tanpa mengedit file kernel apa pun!).
- Buat `AGENTS.md` (jika belum ada), `decision.md`, `do.md`, dan `do-not.md` berdasarkan **fakta output clone aktual**.
- Commit & push hanya ke-4 file `.md` tersebut: `docs: bootstrap AGENTS, decision, do, and do-not guides`.
- **STOP dan tunggu persetujuan pengguna sebelum memulai Commit 1.**

### Commit 1 — `nomount: backport v2.4.0`
- **File target (hanya `fs/nomount/*`):** `nomount.c`, `nomount.h`, `Kconfig` (tambahkan `select KEYS`), `Makefile` (deteksi API lama).
- **Sumber:** `/data/upstream/nomount-upstream` tag `v2.4.0`.
- **Verifikasi:** Pastikan `fs/namei.c`, `fs/stat.c`, `fs/readdir.c`, `fs/open.c` tidak punya pemanggil `nomount_*`/`nm_*`. Compile `fs/nomount/nomount.o` dengan `CONFIG_NOMOUNT=y` & `CONFIG_KEYS=y` aktif.
- **Selesai:** Update `decision.md` & `do.md` -> commit -> `git push origin Experiment`.

### Commit 2 — `susfs: sync 2.4.0 and fix compile-time symbol hide for compiler clones`
- **File target (7 file):** `fs/susfs.c`, `kernel/kallsyms.c`, `scripts/kallsyms.c`, `scripts/link-vmlinux.sh`, `drivers/kernelsu/kernel/Kconfig`, `drivers/sukisu/kernel/Kconfig`, `drivers/xxksu/kernel/Kconfig`.
- **Detail wajib (ref upstream `088fd87`, `dd96013`, `5c126c2`, `cfa08c3` — sesuaikan jika audit menemukan commit lebih baru):**
  1. `fs/susfs.c`: rename variabel monitor sdcard menjadi `susfs_fsnotify_group` dan `susfs_watch_dir_data_media_0` (`cfa08c3`). Hapus fungsi mati `susfs_starts_with` jika hasil grep memastikan tidak ada pemanggil lain.
  2. `kernel/kallsyms.c`: hapus filter runtime `KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS` lama (`088fd87`).
  3. `scripts/link-vmlinux.sh`: tambahkan flag secara kondisional:
     ```sh
     if [ -n "${CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS}" ]; then
         kallsymopt="${kallsymopt} --ksu-susfs-symbol-hide"
     fi
     ```
  4. `scripts/kallsyms.c`:
     - Gabungkan daftar simbol upstream (`50_add_susfs_in_gki-android12-5.10.patch`, ~564 simbol) + simbol dari `fs/susfs.c` dan `drivers/{kernelsu,sukisu,xxksu}` lokal (referensi sebelumnya total ~1225 simbol).
     - Pastikan `susfs_fsnotify_group` dan `susfs_watch_dir_data_media_0` **masuk** daftar, dan `susfs_starts_with` **dihapus**.
     - Pertahankan prefix match untuk `__initcall__kmod_kernelsu`.
     - Gunakan pencocokan **exact-or-dot-stem** untuk daftar simbol utama:
       ```c
       size_t len = strlen(*p);
       if (strncmp(name, *p, len) == 0 && (name[len] == '\0' || name[len] == '.'))
           return 1;
       ```
  5. `drivers/{kernelsu,sukisu,xxksu}/kernel/Kconfig`: perbarui teks bantuan `KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS` saja (jangan ubah `.c` fork driver).
- **Verifikasi:**
  - Host-compile `scripts/kallsyms.c` + uji map palsu (simbol normal seperti `vfs_statx`, `ksu_handle_stat_fake_neighbor`, `do_sys_open` tetap ada; klon `.llvm.123456`, `.isra.0`, `.constprop.0`, `.part.1`, `.cold`, `susfs_fsnotify_group.llvm`, `susfs_watch_dir_data_media_0.isra`, `__initcall__kmod_kernelsu` hilang).
  - `bash -n scripts/link-vmlinux.sh`.
  - Compile dengan fragment `ksu.config` aktif: `fs/susfs.o`, `kernel/kallsyms.o`, `fs/namei.o`, `fs/stat.o`, `fs/readdir.o`, `drivers/kernelsu/kernel/kernelsu.o` (sanity check varian lain bila diperlukan).
- **Selesai:** Update `decision.md` & `do.md` -> commit -> `git push origin Experiment`.

### Full Build Resmi & Audit `.tmp_kallsyms2.S` (Wajib Sebelum Commit 3)
- Jalankan full build resmi (`vendor/trinket-perf_defconfig` + `vendor/xiaomi-trinket.config` + `vendor/ginkgo.config` + `ksu.config`, `LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld`, `THINLTO=y`). Simpan `out/vmlinux` dan `out/.tmp_kallsyms2.S`.
- Decode `kallsyms_names` + `kallsyms_token_table` di `out/.tmp_kallsyms2.S` (pastikan jumlah decoded == `kallsyms_num_syms` dan seluruh byte habis).
- Referensi hasil build terdahulu (hanya pembanding, jangan dipalsukan): `Image.gz-dtb` ~15.5 MB, `139464` simbol decoded, `ksu_` 258 -> 0, `susfs_` 104 -> 0, `kernelsu` 5 -> 1 (`__initcall_234_253_kernelsu_init6`), `nomount` 3 -> 3 (`nomount_init`, `nomount_exit`, `__initcall_183_2808_nomount_init5`), `\bnm_` 86 -> 86.
- Audit simbol non-prefix tanpa tebak regex: cocokkan stem `llvm-nm --defined-only` dari `out/drivers/kernelsu/kernel/kernelsu.o`, `out/fs/susfs.o`, dan `out/fs/nomount/nomount.o` terhadap hasil decode `.tmp_kallsyms2.S`. Cek juga `__initcall_.*susfs` serta kepemilikan setiap simbol `\bnm_` di `out/vmlinux`.

### Commit 3 — `kallsyms: hide 4.14 initcall names, nomount symbols, and any remaining leaks`
- **File target:** hanya `scripts/kallsyms.c` (laporkan dulu jika perlu menyentuh file lain).
- **Perubahan:**
  1. Tambah filter dinamis initcall 4.14 (tanpa hardcode angka counter/baris):
     ```c
     if (strncmp(name, "__initcall_", 11) == 0 &&
         (strstr(name, "_kernelsu_init") ||
          strstr(name, "_nomount_init") ||
          strstr(name, "_susfs_init")))
         return 1;
     ```
     (Sesuaikan `_susfs_init` dengan hasil audit; pertahankan `__initcall__kmod_kernelsu`.)
  2. Tambah simbol non-prefix KSU/SuSFS yang terbukti bocor dari audit `.o` (jika ada).
  3. Tambah simbol `fs/nomount/` (`nomount_init`, `nomount_exit`, dan simbol `nm_*` yang terbukti 100% milik `fs/nomount/`) secara eksplisit per nama — **bukan** prefix `nm_` buta.
- **Verifikasi:** Incremental relink `vmlinux`, decode ulang `out/.tmp_kallsyms2.S`, pastikan seluruh pola target (`ksu_`, `susfs_`, `kernelsu`, `sukisu`, `xxksu`, `nomount`, simbol `nm_*` NoMount, `__initcall_.*(ksu|kernelsu|susfs|nomount)`) = **0 bocor**, dan `out/System.map` tetap utuh.
- **Selesai:** Update `decision.md` & `do.md` -> commit -> `git push origin Experiment`.

## 5. Aturan Anti-Halusinasi & Stop Conditions
- **Evidence-gated:** Grep header/source lokal dulu sebelum mengedit. Pisahkan setiap laporan menjadi `[FAKTA DARI OUTPUT]` dan `[ASUMSI / PERLU CEK]`.
- **Berhenti dan tanya pengguna jika:**
  1. Ditemukan commit baru di `floppy-unity` atau `Experiment` atau `/data/upstream/susfs-upstream` (setelah 18 Des 2026) yang mengubah asumsi rencana Commit 1–3.
  2. Build atau compile objek gagal lebih dari 2 kali berturut-turut.
  3. Ada error `-Werror`, mismatch struct/API Linux 4.14, atau simbol `\bnm_` yang berpotensi bentrok dengan driver kernel non-NoMount.
  4. Ada kebutuhan menyentuh file di luar daftar target commit saat ini, atau butuh `sudo`/akses push yang belum dikonfigurasi.
  5. Ada risiko melemahkan stealth (`HIDE_KSU_SUSFS_SYMBOLS`) demi meloloskan compile.
