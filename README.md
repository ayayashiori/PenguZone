# PenguZone

> **Fork from WZM-RC for Linux**

> [!WARNING]
> **Disclaimer:** Proyek ini adalah *fork* independen untuk menjalankan `WZM-RC65` secara native di Linux dan **tidak ada hubungannya dengan pengembang atau repositori versi upstream (Windows)**. Segala *bug*, masalah performa, atau ketidakcocokan konfigurasi di sini merupakan tanggung jawab proyek *fork* ini—mohon **jangan** melaporkan *issue* dari build Linux ini ke pihak upstream.

## What's Fixed (Linux Snapshot `v0.1-rc65-linux-stable`)

* **SSL Certificate Verification Error (`unable to get local issuer certificate`):** Sertifikat CA sistem Linux (Fedora) diekstrak ke `data/fs/system/etc/security/cacerts/` dan di-*rehash* agar terbaca oleh OpenSSL 1.1.1n.
* **Severe Lag / Frame Drop & Stdout Flooding:** Menghapus flag debug `WZM_PROT_SKIP` bawaan RC64 saat boot normal, menyamakan *environment variable* 1:1 dengan `tools/launcher/wzm_launcher.c` via `launch_wzm.sh`, menyetel `WZM_CONSOLE=0`, serta mengalihkan log ke `wzm_stdout.txt` agar tidak membebani I/O terminal.
* **Missing UI & Broken Map Rendering:** Sinkronisasi ulang konfigurasi `launch_wzm.sh` memperbaiki UI yang sempat hilang dan map yang gagal ter-render utuh.
* **UAV Deadlock Bug:** Bug *freeze/deadlock* saat scorestreak UAV dipanggil sudah teratasi tanpa membuat UI hilang atau game kembali menjadi *slideshow*.

## Known Issues

* **Blue-tinted / Inverted Color Textures:** Beberapa tekstur dalam game saat ini tampil kebiruan (kemungkinan *inverted color* / urutan channel RGB–BGR tertukar saat *decode* atau *present* di Vulkan). Untuk saat ini baru terkonfirmasi di **Mesa (AMD Vega)**—belum diuji apakah driver lain (NVIDIA/Intel) ikut terdampak atau tidak.
