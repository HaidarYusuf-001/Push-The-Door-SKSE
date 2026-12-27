# Adaptive Doors: panduan dari nol sampai jadi mod

Pintu otomatis terbuka **menjauh** dari siapa pun yang membukanya (player atau NPC).

> **Status:** versi 0.1.0. Matematika arah ayun sudah dites. DLL **belum pernah dikompilasi dengan MSVC dan belum dites di dalam game**. Anggap ini beta sampai lolos checklist di bagian 6. Jangan dibagikan sebelum itu.

## 1. Yang perlu diinstal (sekali saja)

1. **Visual Studio 2026** (Community cukup). Di Visual Studio Installer, centang workload **Desktop development with C++**, lalu pastikan komponen ini ikut:
   - MSVC v145 x64/x86 build tools
   - Windows 11 SDK
   - C++ CMake tools for Windows (CMake harus 4.2 atau lebih baru)
   - vcpkg package manager
2. **Git for Windows**: https://git-scm.com
3. **Untuk tes di game:** Skyrim SE/AE, SKSE64 yang cocok dengan versi gamemu (https://skse.silverlock.org), dan **Address Library for SKSE Plugins** (Nexus, mod 32444).

| Versi game | SKSE64 | Address Library |
|---|---|---|
| 1.5.97 | 2.0.20 | paket SE |
| 1.6.1170 (Steam) | 2.2.6 | paket AE |
| 1.6.1179 (GOG) | 2.2.6 build GOG | paket AE |
| 1.7.104 | 2.3.1 | All in One v13 atau lebih baru |

## 2. Siapkan project

1. Ekstrak `AdaptiveDoors-source.zip` ke path pendek **tanpa spasi**, misalnya `C:\dev\AdaptiveDoors`.
2. Buka **Developer PowerShell for VS 2026** dari Start Menu.
3. Jalankan:

```powershell
cd C:\dev\AdaptiveDoors
git clone --recurse-submodules --branch v22.5.0 https://github.com/alandtse/CommonLibSSE-NG extern/CommonLibSSE-NG
cmake --version        # harus 4.2+
echo $env:VCPKG_ROOT   # harus berisi path
```

Kalau `VCPKG_ROOT` kosong, pasang vcpkg sendiri:

```powershell
git clone https://github.com/microsoft/vcpkg C:\dev\vcpkg
C:\dev\vcpkg\bootstrap-vcpkg.bat
$env:VCPKG_ROOT = "C:\dev\vcpkg"
```

Isi project:

| File | Fungsi |
|---|---|
| `src/main.cpp` | entry point SKSE |
| `src/DoorSwing.cpp` | hook pintu, pelacakan, co-save |
| `src/SwingMath.h` | hitungan arah ayun |
| `src/Settings.h` | baca INI |
| `tests/swing_test.cpp` | tes hitungan |
| `dist/...ini` | setting bawaan |
| `package.ps1` | buat ZIP rilis |

Sebelum rilis, ganti `AUTHOR "Ganti Nama Kamu"` di `CMakeLists.txt`.

## 3. Build DLL

```powershell
cmake --preset vs2026
cmake --build --preset release
ctest --preset release
```

Build pertama lama, karena vcpkg dan CommonLibSSE ikut dikompilasi. Hasilnya `build\Release\AdaptiveDoors.dll`. Satu DLL ini ditujukan untuk keempat versi game.

Kalau muncul error compile, salin **error pertama** beserta beberapa baris di sekitarnya, lalu kirim ke saya.

## 4. Buat paket mod

```powershell
powershell -ExecutionPolicy Bypass -File .\package.ps1
```

Hasilnya `AdaptiveDoors-0.1.0.zip` berisi `SKSE\Plugins\AdaptiveDoors.dll` dan `.ini`. Pasang lewat MO2 atau Vortex, lalu jalankan game lewat SKSE.

## 5. Cara kerja

1. Saat aktor mengaktifkan pintu yang tertutup, plugin mencatat posisi aktor dan pose tertutup node yang digerakkan animasi `Open`.
2. Begitu animasi mulai bergerak, plugin mengecek apakah daun pintu menuju aktor. Kalau ya, gerakannya dicerminkan sampai pintu tertutup lagi.
3. Pencerminan terjadi sebelum posisi world dan collision dihitung, sehingga collision **seharusnya** ikut. Ini wajib dibuktikan lewat tes.
4. Pintu yang sedang terbuka terbalik dicatat di co-save SKSE (`.skse`).

**Safe-save:** tidak ada ESP, script Papyrus, atau record baru. Pasang di tengah save: langsung jalan. Copot di tengah save: data co-save diabaikan, dan pintu yang tadinya terbalik kembali ke arah vanilla.

**Kompatibilitas:** tidak ada mesh atau record yang diedit, dan hook meneruskan ke fungsi asli sehingga bisa berdampingan dengan mod lain. Yang sengaja atau mungkin tidak terpengaruh:
- pintu yang dibuka lewat tuas atau script
- pintu geser, trapdoor, portcullis
- pintu tanpa sequence `Open` biasa (misalnya berbasis Havok behavior)
- load door (bisa diaktifkan di INI, eksperimental)

Tidak ada jaminan cocok dengan **semua** mod pintu. Mod yang mengambil alih gerakan pintu (misalnya pintu fisik) bisa bentrok.

**Performa:** tidak ada script atau polling. Pekerjaan hanya terjadi saat animasi node berjalan, jadi dukungan NPC aktif secara default. Bisa dimatikan dengan `bAffectNPCs=0`.

**Plug and play:** user lain tidak perlu setting apa pun. Mereka tetap butuh SKSE64, Address Library, dan Microsoft Visual C++ Redistributable x64 terbaru. Tulis itu di halaman mod.

## 6. Checklist tes (pakai save cadangan)

- [ ] Game menyala, dan `Documents\My Games\Skyrim Special Edition\SKSE\AdaptiveDoors.log` berisi "Hook terpasang" (GOG: folder `Skyrim Special Edition GOG`)
- [ ] Buka pintu dari sisi depan: menjauh
- [ ] Buka dari sisi belakang: menjauh
- [ ] Berdiri menempel pintu saat membuka: tidak terdorong atau stuck
- [ ] Setelah terbuka, **collision** ada di posisi daun pintu yang terlihat
- [ ] Menutup pintu: tidak ada loncatan
- [ ] Pintu ganda: kedua daun menjauh
- [ ] NPC membuka pintu dari kedua sisi
- [ ] Save saat pintu terbuka terbalik, lalu load: posisinya tetap
- [ ] Sama seperti di atas, setelah game direstart total
- [ ] Keluar masuk cell dengan pintu terbuka (log harus memuat "Memulihkan pintu"; kalau tidak muncul, kirim log ke saya)
- [ ] Trapdoor dan gagang pintu bergerak normal
- [ ] Copot mod, load save yang sama: tidak ada masalah
- [ ] Pintu dari mod retekstur atau pengganti mesh
- [ ] Ulangi di tiap versi game yang mau kamu klaim didukung

## 7. Kalau bermasalah

| Gejala | Kemungkinan penyebab |
|---|---|
| `Visual Studio 18 2026` tidak dikenal | CMake lama; pakai Developer PowerShell VS 2026 |
| Gagal di toolchain `vcpkg.cmake` | `VCPKG_ROOT` kosong |
| Perlu konfigurasi ulang | hapus folder `build` |
| SKSE menolak plugin | SKSE atau Address Library tidak cocok dengan versi game |
| Pintu tetap vanilla | cek `bEnabled`; pintunya mungkin termasuk yang dikecualikan |

## 8. Lisensi

CommonLibSSE-NG berlisensi GPL-3.0 dengan exception untuk modding. Kalau mod ini dibagikan, sertakan source code-nya (atau tautannya) serta `LICENSE.txt` dan `EXCEPTIONS.md`.
