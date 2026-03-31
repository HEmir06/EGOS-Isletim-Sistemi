# EGOS Isletim Sistemi

Hibrit Masaustu Isletim Sistemi - Bare-Metal x86 Kernel + Modern GUI

---

## Proje Nedir?

EGOS iki katmandan olusur:

| Katman | Teknoloji | Aciklama |
|---|---|---|
| Kernel | Assembly + C | x86 bare-metal cekirdek, VBE grafik, GDT/IDT |
| Masaustu | C# + WebView2 + HTML/JS | Native uygulama olarak calisan tam GUI |

---

## Proje Yapisi

```
EGOS/
├── src/
│   ├── boot.S        # x86 Assembly onyukleyici (GRUB Multiboot)
│   ├── kernel.c      # Ana cekirdek v2.0 (grafik, PIT, suruculer)
│   ├── gdt.c/h       # Global Descriptor Table
│   ├── idt.c/h       # Interrupt Descriptor Table
│   ├── keyboard.c/h  # PS/2 Klavye surucusu (IRQ1)
│   ├── mouse.c/h     # PS/2 Fare surucusu (IRQ12)
│   └── io.h          # Port I/O yardimci fonksiyonlari
│
├── EGOS-App/
│   ├── Form1.cs      # WinForms + Cift WebView2 mimarisi
│   └── EGOS.csproj # .NET 10 proje dosyasi
│
├── index.html        # Tam OS GUI (1100+ satir HTML/CSS/JS)
├── Makefile          # Kernel derleme
├── linker.ld         # Bellek duzeni (kernel @ 0x100000)
├── grub.cfg          # GRUB2 yapilandirmasi
└── docs/RAPOR.md     # Teknik proje raporu
```

---

## Kernel Ozellikleri

- VBE Framebuffer 1024x768 @ 32bpp, cift tampon
- GDT - Kernel Code/Data segmentleri
- IDT - IRQ yonetimi, 8259A PIC yeniden esleme
- PIT Timer - Gercek zamanli tick, uptime sayaci
- PS/2 Klavye Surucusu - Scancode -> ASCII
- PS/2 Fare Surucusu - Delta hareket
- 5x7 Bitmap Font - Olceklenebilir karakter seti
- Animasyonlu Taskbar - Saat, bellek cubugu, heartbeat
- Kismi Buffer Swap - Performans optimizasyonu

---

## Masaustu Uygulamalari

| Uygulama | Ozellikler |
|---|---|
| Terminal | 20+ komut: neofetch, ls, ps, df, free, ifconfig... |
| Tarayici | Gercek WebView2 navigasyonu, DuckDuckGo arama |
| Dosya Yoneticisi | Koyu tema, breadcrumb, 5 sanal klasor |
| Hesap Makinesi | +/-/x/div/%, zincirleme islem |
| Gorev Yoneticisi | Canli CPU/RAM grafigi, islem listesi |
| Not Defteri | .txt kaydetme, font secimi, kelime sayaci |
| Kilit Ekrani | Tam ekran, sifreli acma, canli saat |
| Ayarlar | 6 duvar kagidi, ozel renk |

---

## Kurulum

### 1. GUI - Kolay
```
index.html dosyasini cift tiklayarak tarayicida ac
```

### 2. Native Uygulama (Windows)
```
Gereksinim: .NET 10 SDK + WebView2 Runtime

cd EGOS-App
dotnet publish -c Release -r win-x64 --self-contained false
# Cikti: EGOS-App/publish/EGOS.exe
```

### 3. Bare-Metal Kernel (QEMU)
```
Gereksinimler: i686-elf-gcc, nasm, grub2, qemu

make
qemu-system-i386 -cdrom EGOS.iso -m 256M -vga std
```

---

## Gelistirme Ortami

- Derleyici: GCC 13 (i686-elf), NASM, dotnet 10
- Emulator: QEMU 8.x
- Boot: GNU GRUB2 (Multiboot2)
- GUI: Microsoft WebView2 Runtime

---

## Yol Haritasi v3.0

- [ ] Sayfalama (Paging)
- [ ] Preemptive Round-Robin Scheduler
- [ ] RTC Surucusu (gercek tarih/saat)
- [ ] FAT12 Dosya Sistemi
- [ ] Sistem Cagrilari (int 0x80)
- [ ] ELF Yukleyici

---

EGOS v2.0 - Mart 2026
