# Tanah Para Arwah - PS Vita (tahap 3)

Isinya: layar muat, menu utama, prolog enam gambar, adegan bangun, Hutan Para Arwah dengan empat monster
dan Penunggu Mandala, adegan ingatan Dyah Kirana, jeda, pengaturan kegelapan, dan simpan otomatis.
Belum ada area gerbang/gua beserta Nyi Raras.

Simpanan ada di `ux0:/data/tanah-para-arwah/`.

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
| D-pad / analog kiri | jalan, pilih menu |
| X (silang) | lompat, pilih, lanjut |
| Kotak | tebas |
| Bulat | hindar, kembali |
| Segitiga | periksa cahaya ingatan |
| Start | jeda, lewati cerita |
| Select | tampilkan/sembunyikan angka FPS |
