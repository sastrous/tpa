# Tanah Para Arwah - prototipe PS Vita (tahap 1)

Isinya: berjalan, melompat, dan menebas di Hutan Para Arwah, dengan parallax dan cahaya malam.
Belum ada monster, dialog, atau menu.

## Membuat file .vpk

### Cara A: lewat GitHub (tanpa memasang apa pun)
1. Buat repository baru di GitHub.
2. Unggah seluruh isi folder ini, termasuk folder tersembunyi `.github`.
3. Buka tab **Actions**, tunggu "Bangun VPK" selesai.
4. Unduh `tanah-para-arwah-vpk` di bagian Artifacts, lalu ekstrak untuk mendapat `.vpk`.

### Cara B: di komputer (Linux, macOS, atau WSL di Windows)
    git clone https://github.com/vitasdk/vdpm
    cd vdpm && ./bootstrap-vitasdk.sh --install-dir ~/vitasdk
    export VITASDK=~/vitasdk PATH=~/vitasdk/bin:$PATH
    vdpm install sdl2
    cd /path/ke/folder/ini
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
    cmake --build build

## Memasang di Vita
1. Salin `.vpk` ke Vita dengan VitaShell (USB atau FTP).
2. Pilih file-nya di VitaShell, lalu pasang.

## Tombol
| Tombol | Fungsi |
|---|---|
| D-pad / analog kiri | jalan |
| X (silang) | lompat |
| Kotak | tebas |
| Segitiga | nyalakan/matikan cahaya malam (untuk uji performa) |
| Select | tampilkan/sembunyikan angka FPS |

Angka di kiri atas adalah FPS. Targetnya 60.
