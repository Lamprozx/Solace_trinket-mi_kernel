# do-not.md — Pagar Merah & Daftar Jebakan Anti-Regresi

Format tiap butir: **[DILARANG]** → **[ALASAN / BUKTI]** → **[LAKUKAN INI SEBAGAI GANTINYA]**.

---

### A. Git & branch

**1. [DILARANG]** Commit / edit / push ke `floppy-unity` atau `Stable`.
**[ALASAN]** Keduanya READ-ONLY per konstitusi `AGENTS.md`; keduanya adalah cermin upstream & rilis.
**[GANTI]** `git checkout Experiment` dulu; verifikasi `git branch --show-current` = `Experiment` sebelum setiap commit.

**2. [DILARANG]** Memakai branch `experiment` (huruf kecil).
**[ALASAN]** Nama branch case-sensitive; `experiment` bukan branch yang ada di remote (fakta: `git ls-remote` hanya keluarkan `Experiment`).
**[GANTI]** Selalu tulis `Experiment` dengan `E` besar, termasuk di `git push origin Experiment`.

**3. [DILARANG]** Menumpuk perubahan uncommitted setelah satu milestone selesai.
**[ALASAN]** Risiko kehilangan workspace; riwayat jadi tidak bisa dibedah per milestone.
**[GANTI]** 1 milestone = 1 commit = langsung `git push origin Experiment`, setelah itu `git status` harus bersih.

**4. [DILARANG]** Mencetak / menyimpan token, password, atau isi private key ke log, chat, atau file `.md`.
**[ALASAN]** Kebocoran kredensial permanen di riwayat git.
**[GANTI]** Cukup laporkan status ("auth push belum siap"), jangan nilainya. Cek `ls -la ~/.ssh` (nama file saja), jangan `cat`.

**5. [DILARANG]** `git push --force`, `git reset --hard`, atau menulis ulang riwayat branch bersama.
**[ALASAN]** Merusak kerja pihak lain dan tidak bisa dibatalkan dari sisi remote.
**[GANTI]** Ajukan ke pengguna bila ada konflik; selesaikan dengan commit tambahan.

---

### B. Konfigurasi & build

**6. [DILARANG]** Build hanya dengan `defconfig` polos (tanpa fragment).
**[ALASAN]** `CONFIG_KSU_NEXT`, `CONFIG_KSU_SUSFS*`, `CONFIG_NOMOUNT` tidak akan aktif; hasil build tidak mewakili target `ginkgo`.
**[GANTI]** Selalu: `vendor/trinket-perf_defconfig` + `vendor/xiaomi-trinket.config` + `vendor/ginkgo.config` + `ksu.config`.

**7. [DILARANG]** Compile dengan GCC sebagai compiler kernel atau tanpa `LLVM=1 LLVM_IAS=1`.
**[ALASAN]** `build/scripts/build.sh` memakai `CC=clang`, `LD=ld.lld`, `NM=llvm-nm`; simbol dan LTO berbeda bila compiler lain.
**[GANTI]** `make -j4 O=out ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang LD=ld.lld ...`

**8. [DILARANG]** Menganggap `CONFIG_CFI_CLANG` / `CONFIG_SHADOW_CALL_STACK` aktif tanpa cek `out/.config`.
**[ALASAN]** Baseline terverifikasi: keduanya **off** (`trinket-perf_defconfig:320` dan `:323`). Asumsi salah akan menggeser seluruh daftar simbol (`__kcfi_typeid_*`).
**[GANTI]** `grep -E 'CONFIG_(CFI_CLANG|SHADOW_CALL_STACK)' out/.config` setiap habis build.

**9. [DILARANG]** Mematikan `CONFIG_KSU_SUSFS_HIDE_KSU_SUSFS_SYMBOLS` atau melemahkan stealth agar build lolos.
**[ALASAN]** Itu tujuan akhir proyek. Ini juga stop condition di `AGENTS.md` §5.
**[GANTI]** Perbaiki penyebab compile; kalau mentok >2 kali, berhenti dan tanya pengguna.

**10. [DILARANG]** Mengabaikan `-Werror` atau menambah `-Wno-error` supaya lolos.
**[ALASAN]** Menyembunyikan bug nyata; driver `nomount.c` sudah punya flag sendiri (`-Wno-declaration-after-statement`), jangan ditambah lagi.
**[GANTI]** Perbaiki kodenya; kalau API 4.14 tidak cocok, pakai `#if LINUX_VERSION_CODE` seperti pola di `fs/nomount/nomount.c`.

**11. [DILARANG]** Memakai `/tmp` untuk log build panjang tanpa menghitung ruang.
**[ALASAN]** `/tmp` = tmpfs **985 M**; `/data/upstream/susfs-upstream` saja 745 M.
**[GANTI]** `du -sh /tmp` sebelum build; pindahkan log ke `/data/home/kernel/` bila perlu.

---

### C. NoMount

**12. [DILARANG]** Menambah hook VFS manual (`fs/namei.c`, `fs/stat.c`, `fs/readdir.c`, `fs/open.c`) untuk NoMount.
**[ALASAN]** Audit: keempat file itu **bersih** dari `nomount_*`/`nm_*`. Upstream v2.4.0 menangani sendiri lewat `fs/nomount/nomount.c`.
**[GANTI]** Integrasi cukup `fs/Makefile` + `fs/Kconfig`; ubah hanya `fs/nomount/*`.

**13. [DILARANG]** Menyalin `Kconfig` upstream tanpa `select KEYS`.
**[ALASAN]** `fs/nomount/Kconfig` lokal belum punya `select KEYS`; NoMount memakai keyring (`key-type.h` di `nomount.h`).
**[GANTI]** Pastikan `select KEYS` ada, dan `CONFIG_KEYS=y` tetap di `out/.config`.

**14. [DILARANG]** Menghide semua simbol berawalan `nm_`.
**[ALASAN]** `nm_` juga dipakai kode non-NoMount; baseline historis 86 simbol `\bnm_` harus **tetap** 86 sampai dibuktikan siapa pemiliknya.
**[GANTI]** Daftar eksplisit per nama; buktikan kepemilikan via `llvm-nm --defined-only out/fs/nomount/nomount.o`.

**15. [DILARANG]** Menerapkan backport NoMount sebagai patch parsial beberapa baris.
**[ALASAN]** Diff `nomount.c` lokal (v23) vs upstream (v24) ≈ 2971 baris; upstream menulis ulang arsitektur (`static_key` UID gating, unifikasi `nm_node`).
**[GANTI]** Ganti utuh 4 file dari `/data/upstream/nomount-upstream/kernel/src/`, lalu compile.

---

### D. SuSFS & symbol-hide

**16. [DILARANG]** Menempelkan patch resmi `KernelSU/` (`10_enable_susfs_for_ksu.patch`) ke fork driver.
**[ALASAN]** Repo memakai `drivers/{kernelsu,sukisu,xxksu}/kernel/`, tidak ada `drivers/KernelSU/`. Patch itu untuk tree KernelSU resmi.
**[GANTI]** Sentuh hanya `drivers/*/kernel/Kconfig` (teks bantuan). Perubahan `.c` fork = di luar scope.

**17. [DILARANG]** Memakai `strcmp` exact saja di `scripts/kallsyms.c`.
**[ALASAN]** Klon compiler (`susfs_fsnotify_group.llvm.12345`, `x.isra.0`, `x.constprop.0`, `x.part.1`, `x.cold`) akan lolos dan tetap bocor.
**[GANTI]** `exact-or-dot-stem` (ADR-06 di `decision.md`): `strncmp(name,*p,len)==0 && (name[len]=='\0' || name[len]=='.')`.

**18. [DILARANG]** Memakai `strncmp` prefix buta di `scripts/kallsyms.c`.
**[ALASAN]** Bug yang diperbaiki upstream `dd96013`: prefix match menyembunyikan simbol sah (mis. `susfs_sus_path_app_strings` vs `susfs_sus_path_app_strings_running`).
**[GANTI]** Pakai aturan `exact-or-dot-stem` di atas; atau `strcmp` hanya untuk entri yang memang unik.

**19. [DILARANG]** Menganggap simbol `static` otomatis tersembunyi dari `kallsyms`.
**[ALASAN]** `CONFIG_KALLSYMS_ALL=y` memasukkan simbol lokal. Bukti: `susfs_fsnotify_group`/`susfs_watch_dir_data_media_0` adalah `static` dan tetap masuk daftar hide upstream.
**[GANTI]** Masukkan ke daftar simbol eksplisit.

**20. [DILARANG]** Meng-hardcode nomor `__initcall_234_253_...` atau menyalin `__initcall__kmod_kernelsu__355_187_kernelsu_init6`.
**[ALASAN]** Angka itu berasal dari counter linker + nomor baris; berubah setiap build/rebuild.
**[GANTI]** Filter dinamis: prefix `__initcall_` + `strstr` untuk `_kernelsu_init`, `_nomount_init`, `_susfs_init`. Prefix `__initcall__kmod_kernelsu` tetap didukung.

**21. [DILARANG]** Memakai `System.map` sebagai bukti simbol sudah ter-hide.
**[ALASAN]** `System.map` dibangun dari `nm vmlinux`, masih memuat simbol yang sudah dibuang dari `kallsyms_names`.
**[GANTI]** Decode `out/.tmp_kallsyms2.S`; validasi jumlah nama == `kallsyms_num_syms`.

**22. [DILARANG]** Menyimpulkan kebocoran hanya dari `grep`/regex terhadap nama fungsi di source.
**[ALASAN]** Nama simbol berubah karena LTO (`.llvm.NNN`, `.isra`, `.constprop`, `.part`, `.cold`). Regex source tidak melihatnya.
**[GANTI]** `llvm-nm --defined-only <obj>` → ambil stem → bandingkan dengan hasil decode `kallsyms`.

**23. [DILARANG]** Menghapus fungsi yang masih dipakai (mis. `susfs_starts_with`) tanpa `grep` seluruh repo.
**[ALASAN]** Saat ini 19 pemanggil ada di `kernel/kallsyms.c` dan 1 definisi di `fs/susfs.c:52`. Hapus filter runtime dulu, baru hapus fungsinya.
**[GANTI]** `grep -rn 'susfs_starts_with' --include='*.c' --include='*.h' .` harus **kosong** sebelum fungsi dihapus.

**24. [DILARANG]** Mengganti nama `g` / `g_watch` sebagian.
**[ALASAN]** `fs/susfs.c` punya `static struct fsnotify_group *g;` (:2433) dan `g_watch` (6 referensi). Sisa referensi = compile error.
**[GANTI]** Rename semua sekaligus: `g` → `susfs_fsnotify_group`, `g_watch` → `susfs_watch_dir_data_media_0`.

**25. [DILARANG]** Menyalin daftar simbol upstream GKI 5.10 apa adanya lalu menganggap selesai.
**[ALASAN]** Build lokal punya simbol yang tidak ada di GKI (total historis ≈ 1225 vs 565 upstream) dan sebaliknya.
**[GANTI]** Gabungkan 565 simbol upstream + simbol `fs/susfs.c` + `drivers/{kernelsu,sukisu,xxksu}` lokal, lalu audit ulang hasil decode.

**26. [DILARANG]** Mengedit `.c` fork driver (`drivers/*/kernel/**/*.c`) pada Commit 2.
**[ALASAN]** Scope Commit 2 hanya 7 file (Kconfig saja untuk driver). Edit `.c` fork = risiko regresi dan keluar dari daftar target.
**[GANTI]** Berhenti dan tanya pengguna bila `.c` fork benar-benar perlu diubah.

---

### E. Proses kerja & konteks

**27. [DILARANG]** Menempelkan log build/`llvm-nm`/diff besar langsung ke konteks.
**[ALASAN]** `context drift` membuat model melupakan ADR dan mengulang bug lama.
**[GANTI]** Simpan ke `/data/tmp/*.log`, tampilkan hanya `head`/`tail` + baris `error:`.

**28. [DILARANG]** Menebak isi file tanpa membaca tree lokal.
**[ALASAN]** Aturan evidence-gated `AGENTS.md` §5. Contoh jebakan nyata: `vendor/*.config` **tidak ada**; fragment ada di `arch/arm64/configs/`.
**[GANTI]** `grep`/`ls` dulu, baru edit. Pisahkan laporan `[FAKTA]` vs `[ASUMSI]`.

**29. [DILARANG]** Melaporkan "berhasil" tanpa output terminal sebagai bukti.
**[ALASAN]** Klaim tanpa bukti = halusinasi; merusak kepercayaan pada seluruh laporan.
**[GANTI]** Tempel exit code + baris bukti. Kalau tidak dijalankan, tulis "belum diverifikasi".

**30. [DILARANG]** Mengedit file di luar daftar target commit yang sedang berjalan.
**[ALASAN]** Stop condition `AGENTS.md` §5.4; membuat review tidak mungkin.
**[GANTI]** Berhenti, laporkan file yang dibutuhkan, tunggu persetujuan.

---

## Jebakan tambahan hasil audit Tahap 2 (2026-12-21)

**31. [DILARANG]** Menganggap ketiga branch punya isi berbeda.
**[ALASAN]** `origin/Experiment`, `origin/Stable`, `origin/floppy-unity` semuanya di `6fc28c0` (0 commit pembeda).
**[GANTI]** Jangan pakai `git diff` antar branch sebagai bukti perubahan; pakai `git status` + hash commit Anda sendiri.

**32. [DILARANG]** Mengarang jalur `vendor/ksu.config` atau `vendor/ginkgo.config`.
**[ALASAN]** `ginkgo.config` ada di `vendor/`, tetapi `ksu.config`, `sukisu.config`, `xxksu.config` ada di `arch/arm64/configs/`. `build.sh` tetap menyebut nama pendek karena `make` mencari di `arch/arm64/configs/`.
**[GANTI]** Cek `ls arch/arm64/configs/*.config arch/arm64/configs/vendor/*.config` sebelum menulis jalur.

**33. [DILARANG]** Menjalankan full build sebelum `clang`/`ld.lld`/`llvm-nm` terbukti ada.
**[ALASAN]** Audit 2026-12-21: ketiganya **tidak terpasang** di host ini.
**[GANTI]** Selesaikan prasyarat di `do.md` dulu; jangan menafsirkan "command not found" sebagai kegagalan kode.

**34. [DILARANG]** Menjalankan `sudo apt install` besar tanpa izin pengguna.
**[ALASAN]** Menyentuh sistem; `/` hanya sisa 9.9 G.
**[GANTI]** Laporkan kebutuhan toolchain + estimasi ukuran, minta persetujuan.
