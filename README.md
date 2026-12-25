# Monitoring PLTA — Generator & Propeller IoT Dashboard

Proyek ini adalah antarmuka web (*web dashboard*) dan sistem monitoring berbasis IoT untuk memantau kinerja generator turbin *propeller* secara *real-time*.

🔗 **Live Demo (UI Preview):**  
[https://bintangadiartha.github.io/Monitoring--PLTA/](https://bintangadiartha.github.io/Monitoring--PLTA/)

---

## Status Proyek Saat Ini
- [x] Reset memori (*erase-flash*) dan setup ulang **ESP32** di Linux Mint.
- [x] Pembuatan dan *deployment* tampilan awal antarmuka web (`index.html`) ke **GitHub Pages**.
- [ ] Pemetaan dan pengecekan ulang seluruh jalur pin sensor pada PCB.
- [ ] Pengujian pembacaan sensor satu per satu (LCD I2C, INA219, Water Flow, RPM).
- [ ] Integrasi database *cloud* (**Supabase**) untuk penyimpanan riwayat data monitoring secara permanen.

---

## Perangkat Keras (Hardware)
- **Mikrokontroler:** ESP32 DevKit (30-pin)
- **Sensor Arus & Tegangan:** INA219
- **Sensor Lainnya:** Sensor *Water Flow*, Sensor RPM / Torsi
- **Display:** LCD I2C
- **Pendukung:** Modul step-down LM2596, Relay 5V (`SRD-05VDC-SL-C`), PCB kustom

## Perangkat Lunak & Tools
- **Firmware:** Arduino IDE 2.3.4 (Linux Mint)
- **Frontend:** HTML, CSS, JavaScript (digabung dalam satu file `index.html`)
- **Hosting Web:** GitHub Pages
- **Rencana Database:** Supabase (PostgreSQL *real-time*)

---

## Cara Menggunakan
1. **Melihat Tampilan Web:** Buka langsung melalui link [GitHub Pages di atas](https://bintangadiartha.github.io/Monitoring--PLTA/) menggunakan browser di HP atau laptop.
2. **Menjalankan Secara Lokal:** Unduh atau *clone* repository ini, lalu klik dua kali file `index.html`.

```bash
git clone [https://github.com/Bintangadiartha/Monitoring--PLTA.git](https://github.com/Bintangadiartha/Monitoring--PLTA.git)
