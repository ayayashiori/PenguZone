# PenguZone

> **Fork from WZM-RC dari DevCatLink for Linux**

> [!WARNING]
> **Disclaimer:** Proyek ini adalah *fork* independen untuk menjalankan `WZM-RC65` secara native di Linux dan **tidak ada hubungannya dengan pengembang atau repositori upstream (versi Windows)**. Bug, masalah performa, atau ketidakcocokan konfigurasi di sini adalah tanggung jawab *fork* ini. Mohon **jangan** melaporkan *issue* dari build Linux ini ke pihak upstream.

## Requirements

- **OS:** Linux (diuji di Fedora Linux 45 KDE Plasma; distro lain sesuaikan nama paketnya)
- **GPU:** mendukung Vulkan (diuji di AMD Ryzen 5 5650U / Radeon Vega dengan driver Mesa)
- **RAM:** minimal 16–20 GB
- **Storage:** sekitar 35–40 GB ruang kosong (APKS, hasil build, dan data game ~30 GB)
- **Tools & library:** `git`, `clang`/`clang++`, `python3`, `SDL2`, `vulkan-loader`, `mesa-vulkan-drivers`, `openssl`, `unzip`, `bash`
- **File game:** `WZM 3.10 LAB RECOMP.apks` (tidak disertakan di repositori ini)

## Instalasi

### 1. Clone repository

```bash
git clone https://github.com/ayayashiori/PenguZone.git
cd PenguZone
```

### 2. Install dependencies (contoh: Fedora)

```bash
sudo dnf install -y git clang python3 SDL2-devel vulkan-loader mesa-vulkan-drivers openssl unzip
```

Untuk Debian/Ubuntu atau Arch, sesuaikan dengan package manager masing-masing.

### 3. Ekstrak library dari APKS dan build binary

#### a. Ekstrak library ARM64 (`lib/arm64-v8a/*.so`)

Ekstrak dari file `WZM 3.10 LAB RECOMP.apks`:

```bash
mkdir -p ~/Games/WZM-RC65/apk_libs /tmp/wzm_apks
unzip "/path/ke/WZM 3.10 LAB RECOMP.apks" -d /tmp/wzm_apks
unzip -j /tmp/wzm_apks/*arm64_v8a*.apk "lib/arm64-v8a/*.so" -d ~/Games/WZM-RC65/apk_libs
ls -lh ~/Games/WZM-RC65/apk_libs/
```

Pastikan `libgame.so`, `libzgslppm.so`, dan `libvmpc.so` ada di `~/Games/WZM-RC65/apk_libs/`.

#### b. Jalankan `build.py` dari dalam folder repo PenguZone (Mungkin akan memakan waktu lama tergantung spek yang digunakan untuk rebuild)

```bash
cd ~/Documents/PenguZone
mkdir -p ~/Games/WZM-RC65/build-rc65

python3 build.py \
  --game ~/Games/WZM-RC65/apk_libs/libgame.so \
  --out ~/Games/WZM-RC65/build-rc65 \
  --extra ~/Games/WZM-RC65/apk_libs/libzgslppm.so:1 \
  --extra ~/Games/WZM-RC65/apk_libs/libvmpc.so:2
```

> [!IMPORTANT]
> Kedua argumen `--extra` wajib ada. Tanpa keduanya, game crash saat boot.

### 4. Siapkan data game dan tekstur (~30 GB)

**Opsi A: unduh dari CDN**

```bash
python3 tools/content_setup.py
```

**Opsi B: salin data yang sudah ada**

Kalau sudah pernah mengunduh data WZM-RC, salin folder `data/` ke `~/Games/WZM-RC65/data/`.

### 5. Pasang sertifikat CA sistem (fix error SSL)

Langkah ini mencegah error `unable to get local issuer certificate` pada OpenSSL 1.1.1n. Perintah berikut untuk Fedora:

```bash
CADIR=~/Games/WZM-RC65/data/fs/system/etc/security/cacerts
mkdir -p "$CADIR"
csplit -s -z -f "$CADIR/ca-" -b '%03d.pem' \
  /etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem \
  '/-----BEGIN CERTIFICATE-----/' '{*}'
openssl rehash "$CADIR"
```

### 6. Jalankan game

```bash
cp launch_wzm.sh ~/Games/WZM-RC65/
chmod +x ~/Games/WZM-RC65/launch_wzm.sh
~/Games/WZM-RC65/launch_wzm.sh
```

Mode offline (memakai cache CDN lokal):

```bash
~/Games/WZM-RC65/launch_wzm.sh --offline
```

Log runtime ditulis ke `~/Games/WZM-RC65/build-rc65/wzm_stdout.txt` (`WZM_CONSOLE=0`) agar tidak membebani I/O terminal.

### 7. Pengaturan grafis (opsional)

Opsi seperti `render_scale` atau `visual_quality` ada di `~/Games/WZM-RC65/build-rc65/wzm_settings.ini`.

## Yang sudah diperbaiki (v0.1-rc65-linux-stable)

- **Error verifikasi SSL:** sertifikat CA sistem dipasang ke `data/fs/system/etc/security/cacerts/` dan di-rehash agar terbaca oleh OpenSSL 1.1.1n.
- **Lag parah dan banjir stdout:** flag debug `WZM_PROT_SKIP` bawaan RC64 dihapus dari boot normal, environment variable di `launch_wzm.sh` disamakan dengan `tools/launcher/wzm_launcher.c`, `WZM_CONSOLE=0`, dan log dialihkan ke `wzm_stdout.txt`.
- **UI hilang dan map tidak ter-render utuh:** teratasi setelah konfigurasi `launch_wzm.sh` disinkronkan.
- **Freeze saat UAV dipanggil:** teratasi tanpa membuat UI hilang atau game menjadi patah-patah.

## Known issues

- **Tekstur kebiruan:** sebagian tekstur tampil kebiruan, kemungkinan urutan channel RGB/BGR tertukar saat decode atau present di Vulkan. Baru terkonfirmasi di Mesa (AMD Vega); NVIDIA dan Intel belum diuji.
