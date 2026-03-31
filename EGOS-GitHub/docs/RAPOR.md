# EGOS İşletim Sistemi — Proje Raporu

---

## 1. Kapak Sayfası

| Alan | Bilgi |
|---|---|
| **Proje Başlığı** | EGOS: Hibrit Masaüstü İşletim Sistemi Simülatörü |
| **Alt Başlık** | Bare-Metal Kernel + GUI Katmanlı Tam İşlevli OS |
| **Hazırlayan** | Emir |
| **Tarih** | Mart 2026 |
| **Geliştirme Ortamı** | Windows 11, .NET 10, GCC (i686-elf), NASM, QEMU |
| **Versiyon** | EGOS v2.0 |

---

## 2. Özet (Abstract)

EGOS, iki katmandan oluşan hibrit bir işletim sistemi projesidir. İlk katman, Assembly ile yazılmış önyükleyici ve C diliyle geliştirilmiş bir **bare-metal kernel**'dan oluşmakta; VBE (VESA Bios Extensions) üzerinden grafik çıktısı vermektedir. İkinci katman ise **C# WinForms + Microsoft WebView2** teknolojisini kullanarak kernel'in görsel arayüzünü bir masaüstü uygulaması olarak simüle eden tam işlevli bir GUI ortamıdır.

Proje; GDT (Global Descriptor Table), IDT (Interrupt Descriptor Table), klavye/fare sürücüleri, PIT timer kesmesi, VBE framebuffer çift tampon sistemi ve modern bir masaüstü deneyimi sunan pencere yöneticisi içermektedir. GUI katmanında Terminal, Dosya Yöneticisi, Hesap Makinesi, Görev Yöneticisi, Not Defteri, İnternet Tarayıcısı ve Kilit Ekranı gibi bileşenler mevcuttur.

**Kullanılan Teknolojiler:** x86 Assembly (NASM), C (GCC i686-elf cross-compiler), C# (.NET 10), HTML5/CSS3/JavaScript, Microsoft WebView2, QEMU Emülatörü, GRUB2 Önyükleyici.

---

## 3. Giriş

### 3.1 Projenin Amacı

EGOS projesinin temel amacı, modern bir işletim sisteminin iç mimarisini anlayarak sıfırdan inşa etmektir. Proje iki paralel hedefi birden gerçekleştirmektedir:

1. **Bare-metal seviyede** x86 mimarisi üzerinde çalışan gerçek bir kernel geliştirmek (donanıma doğrudan erişim, önyükleme, kesme yönetimi)
2. **Kullanıcı deneyimi** açısından modern ve işlevsel bir masaüstü ortamı sunmak (GUI, uygulamalar, pencere yönetimi)

### 3.2 Kapsam

| Katman | Teknoloji | İşlev |
|---|---|---|
| Önyükleyici | GRUB2 + boot.S (Assembly) | x86 protected mode, multiboot |
| Kernel | C (bare-metal) | VBE grafik, GDT, IDT, sürücüler |
| Uygulama Katmanı | C# + WebView2 | Native masaüstü uygulaması |
| GUI İçeriği | HTML5 / CSS3 / JS | Pencere yöneticisi, uygulamalar |

### 3.3 Kullanılan Teknolojiler

- **Dil Seçimi:** Assembly (boot kodu), C (kernel), C# (native wrapper), JavaScript (GUI)
- **Derleyici:** GCC 13.x (`i686-elf-gcc` cross-compiler), `nasm`, `dotnet 10`
- **Emülatör:** QEMU 8.x (`qemu-system-i386`)
- **Önyükleyici:** GNU GRUB2 (Multiboot2 uyumlu)
- **Bağlayıcı Script:** Özel `linker.ld` (`.text` @ 0x100000)

---

## 4. Sistem Mimarisi

### 4.1 Genel Yapı

```
┌─────────────────────────────────────────────────────┐
│              EGOS — Sistem Mimarisi                │
├──────────────┬──────────────────────────────────────┤
│  DONANIM     │  x86 CPU, RAM, Framebuffer, Klavye   │
├──────────────┼──────────────────────────────────────┤
│  BOOT        │  GRUB2 → boot.S → kernel_main()      │
├──────────────┼──────────────────────────────────────┤
│  KERNEL      │  GDT │ IDT │ PIT │ Keyboard │ Mouse  │
│  (C)         │  VBE Framebuffer │ Çift Tampon        │
├──────────────┼──────────────────────────────────────┤
│  NATIVE APP  │  C# WinForms + WebView2 (Form1.cs)   │
├──────────────┼──────────────────────────────────────┤
│  GUI         │  HTML/CSS/JS — Pencere Yöneticisi    │
│              │  Terminal │ Tarayıcı │ Dosya Yön.    │
│              │  Hesap Makinesi │ Görev Yön. │ Kilit │
└──────────────┴──────────────────────────────────────┘
```

### 4.2 Çekirdek (Kernel) Yapısı

EGOS çekirdeği **Monolitik** mimariye sahiptir. Tüm çekirdek bileşenleri aynı adres uzayında çalışır. Yüksek performans ve basit iletişim sağlamaktadır.

**Bellek Haritası:**

| Adres Aralığı | Kullanım |
|---|---|
| `0x0000` – `0x7FFF` | BIOS, IVT, BDA |
| `0x7C00` – `0x7DFF` | Önyükleyici (GRUB tarafından yüklenir) |
| `0x100000` – `~` | Kernel kodu (`.text`, `.data`, `.bss`) |
| `0xA0000` – `0xBFFFF` | VGA / VBE Framebuffer |
| Stack | `kernel_main` yığını |

### 4.3 Önyükleme (Boot) Süreci

```
Güç açılır
    └─→ BIOS POST (Power-On Self Test)
    └─→ GRUB2 önyükleyici devreye girer
    └─→ grub.cfg okutulur, EGOS.elf yüklenir
    └─→ boot.S çalışır:
            • Multiboot header kontrolü
            • VBE grafik modu aktif edilir (1024×768×32bpp)
            • Stack kurulumu (0x9000)
            • kernel_main(magic, mb_info) çağrılır
    └─→ kernel_main():
            • gdt_init()   — Segment tanımları
            • idt_init()   — Kesme vektörleri
            • keyboard_init()
            • mouse_init()
            • Grafik sahne çizimi
            • Kesme etkinleştirme (STI)
            • Ana döngü (sonsuz)
```

### 4.4 Bellek Yönetimi

Proje bu versiyonunda **segmentasyon tabanlı** bellek yönetimi uygular:

- **GDT** üzerinden Kernel Code (Ring 0), Kernel Data (Ring 0) segmentleri tanımlanmıştır.
- Sayfalama (Paging) bu versiyonda aktif değildir — `CR0.PG` biti sıfırdır.
- **Backbuffer sistemi:** `uint32_t backbuffer[1024 * 768]` dizisi fiziksel framebuffer'a **çift tampon** tekniğiyle yazılır. Bu sayede ekran yırtılması (tearing) önlenir.

---

## 5. Temel Bileşenler ve Tasarım Kararları

### 5.1 GDT — Global Descriptor Table (`src/gdt.c`, `src/gdt.h`)

GDT, CPU'nun bellek segmentlerini nasıl yorumlayacağını tanımlar.

**Tanımlı Segment Girdileri:**
| Girdi | Taban | Limit | Tip |
|---|---|---|---|
| 0 | — | — | Null (zorunlu) |
| 1 | 0x0 | 0xFFFFFFFF | Kernel Code (Ring 0, Execute/Read) |
| 2 | 0x0 | 0xFFFFFFFF | Kernel Data (Ring 0, Read/Write) |

```c
// gdt_init() → lgdt komutu ile CPU'ya yüklenir
static void gdt_set_entry(int i, uint32_t base, uint32_t limit,
                           uint8_t access, uint8_t gran) { ... }
```

**Tasarım Kararı:** Flat memory model seçildi (tüm segmentler 0–4GB'ı kapsar). Bu, pointer aritmetiğini basitleştirir.

---

### 5.2 IDT — Interrupt Descriptor Table (`src/idt.c`, `src/idt.h`)

IDT, donanım ve yazılım kesmelerini karşılayan işleyicilerin adreslerini tutar.

**Kayıtlı Kesmeler:**

| IRQ | Numara | İşlev |
|---|---|---|
| Klavye | IRQ1 (0x21) | `keyboard_handler` |
| Fare | IRQ12 (0x2C) | `mouse_handler` |
| PIT Timer | IRQ0 (0x20) | `pit_handler` (v2.0) |
| Çift Yongalı PIC | 0x20–0x2F | 8259A PIC yeniden eşleme |

```c
// Örnek: PIC yeniden eşleme (remapping)
outb(0x20, 0x11); // Master PIC init
outb(0xA0, 0x11); // Slave PIC init
outb(0x21, 0x20); // Master offset → IRQ 0x20
outb(0xA1, 0x28); // Slave offset  → IRQ 0x28
```

**Tasarım Kararı:** 8259A PIC'in varsayılan vektörleri (0x08–0x0F) CPU istisnaları ile çakışmaktadır. Bu nedenle PIC `0x20` başlangıçlı olarak yeniden eşlenmiştir.

---

### 5.3 PIT Timer — Programlanabilir Aralık Sayacı (v2.0)

v2.0 ile eklenen PIT (8253/8254 Programmable Interval Timer) kernel'e gerçek zamanlı tick mekanizması sağlar.

```c
static void pit_init(uint32_t freq) {
    uint32_t divisor = 1193180 / freq; // 1.193 MHz referans saat
    outb(0x43, 0x36);   // Mode 3: Square wave
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}
```

PIT kesme her tetiklendiğinde `pit_ticks` sayacı artar. Bu değer saniye/dakika hesaplamasında kullanılır ve taskbar'daki saat güncellenir.

---

### 5.4 VBE Framebuffer Grafik Sistemi

Çekirdek grafik çıktısını VESA VBE modunda (Video BIOS Extension) üretir.

**Çalışma Prensibi:**

```
┌──────────────┐      put_pixel()      ┌──────────────┐
│  Backbuffer  │ ──────────────────→   │  Framebuffer │
│ (RAM'de)     │    swap_buffers()     │  (VRAM'da)   │
│ 1024×768×4B  │                       │ Ekrana gider │
└──────────────┘                       └──────────────┘
```

- **Çözünürlük:** 1024×768, 32 bpp (Bit per pixel)
- **Pitch:** Multiboot bilgi yapısından alınır
- **Optimizasyon (v2.0):** `swap_strip(y0, y1)` ile sadece değişen satır aralığı VRAM'a kopyalanır

---

### 5.5 5×7 Bitmap Font

Standart kütüphane olmadığı için metin çizimi özel bir bitmap font ile yapılmaktadır.

```c
static const uint8_t font5x7[][7] = {
    {0x0E,0x11,0x1F,0x11,0x11,0x11,0x11}, // A
    // ...
};
// Her harf 5 piksel genişlik × 7 piksel yükseklik
// Her satır bir byte → 5 MSB kullanılır
```

Ölçekli çizim desteklenir: `draw_string(x, y, "EGOS", 0x9988FF, 2)` → 2× büyütülmüş metin.

---

### 5.6 Klavye Sürücüsü (`src/keyboard.c`)

PS/2 klavye sürücüsü IRQ1 kesmesi üzerinden çalışır.

```
IRQ1 tetiklenir
    └─→ keyboard_handler() çağrılır
    └─→ inb(0x60) → scancode okunur
    └─→ scancode_to_ascii(sc) dönüşümü
    └─→ last_keycode global değişkeni güncellenir
    └─→ input_buf[] dizisine karakter eklenir
    └─→ PIC'e EOI (End of Interrupt) gönderilir
```

### 5.7 Fare Sürücüsü (`src/mouse.c`)

PS/2 fare, IRQ12 kesmesi üzerinden 3 baytlık paket yapısıyla çalışır:

| Bayt | İçerik |
|---|---|
| 0 | Durum (buton bitleri + işaret bitleri) |
| 1 | X hareket delta |
| 2 | Y hareket delta |

`mouse_x`, `mouse_y` değişkenleri güncellenir → kernel döngüsünde imleç yeniden çizilir.

---

### 5.8 GUI Katmanı — EGOS Masaüstü

C# `WinForms + WebView2` kombinasyonu, `index.html` dosyasını yerel bir uygulama gibi sunar.

#### Çift WebView2 Mimarisi (v2.0)

```
┌─────────────── MainForm ────────────────┐
│  webView (Ana OS Arayüzü)               │
│  ┌─────────────────────────────────┐   │
│  │  index.html (OS Simülatörü)     │   │
│  │  JS ↔ window.chrome.webview     │   │
│  └─────────────────────────────────┘   │
│                                         │
│  browserOverlay (Tarayıcı Katmanı)      │
│  ┌─────────────────────────────────┐   │
│  │  browserView (Gerçek WebView2)  │   │
│  │  youtube.com, google.com vs.    │   │
│  └─────────────────────────────────┘   │
└─────────────────────────────────────────┘
```

**JS ↔ C# İletişimi:**
```csharp
// C#: mesaj dinle
webView.CoreWebView2.WebMessageReceived += OnWebMessage;

// JS tarafı: mesaj gönder
window.chrome.webview.postMessage('BROWSER_OPEN|https://google.com');

// C# tarafı: işle
if(msg.StartsWith("BROWSER_OPEN|")) {
    browserOverlay.Visible = true;
    browserView.CoreWebView2.Navigate(url);
}
```

---

### 5.9 Masaüstü Uygulamaları

| Uygulama | Özellikler |
|---|---|
| 🖥 **Terminal** | 20+ komut: `neofetch`, `ls`, `ps`, `df`, `free`, `ifconfig`, `mkdir`, `rm`, `cat`, `reboot`, `open [url]`... |
| 🌐 **Tarayıcı** | Gerçek WebView2 navigasyonu, DuckDuckGo arama, URL çubuğu |
| 📁 **Dosya Yöneticisi** | Koyu tema, sol panel, breadcrumb, 5 sanal klasör |
| 🔢 **Hesap Makinesi** | Tam işlevsel: +/−/×/÷/%, işlem geçmişi göstergesi |
| 📊 **Görev Yöneticisi** | Canlı CPU/RAM çubukları, işlem listesi, Performans/İşlemler sekmeleri |
| 📝 **Not Defteri** | Font/boyut seçici, karakter/satır/kelime sayacı, .txt kaydetme |
| 🔒 **Kilit Ekranı** | Tam ekran kilitleme, şifreli açma (varsayılan: `1234`), gerçek zamanlı saat |
| ⚙ **Ayarlar** | 6 duvar kağıdı teması, özel renk seçici |
| ℹ **Sistem Bilgisi** | Uptime, CPU, RAM, sürüm bilgileri |

---

## 6. Uygulama ve Kod Yapısı

### 6.1 Klasör Hiyerarşisi

```
İşletim/
├── src/
│   ├── boot.S          # x86 Assembly önyükleme kodu (GRUB Multiboot)
│   ├── kernel.c        # Ana çekirdek (v2.0) — 400+ satır
│   ├── gdt.c / gdt.h   # Global Descriptor Table
│   ├── idt.c / idt.h   # Interrupt Descriptor Table
│   ├── keyboard.c      # PS/2 Klavye sürücüsü
│   ├── mouse.c         # PS/2 Fare sürücüsü
│   └── linker.ld       # Bellek düzeni
├── EGOS-App/
│   ├── Form1.cs        # C# WinForms + çift WebView2
│   ├── EGOS.csproj   # .NET 10 proje dosyası
│   └── publish/
│       ├── EGOS.exe  # Çalıştırılabilir uygulama
│       └── index.html  # OS GUI (kopyalanır)
├── index.html          # Tam OS simülatörü GUI (1100+ satır)
├── grub.cfg            # GRUB2 önyükleme yapılandırması
└── Makefile            # Derleme otomasyonu
```

### 6.2 Kritik Kod Parçaları

**Çift Tampon Swap (Kısmi):**
```c
// Sadece değişen şerit güncellenir → daha az VRAM yazımı
static void swap_strip(int y0, int y1) {
    for(int y=y0; y<y1; y++) {
        uint32_t *dst = (uint32_t*)(fb_addr + y*fb_pitch);
        uint32_t *src = &backbuffer[y*fb_width];
        for(uint32_t x=0; x<fb_width; x++) dst[x] = src[x];
    }
}
```

**Pencere Sürükleme (JS):**
```javascript
function startDrag(winId, e) {
    const win = document.getElementById('win-' + winId);
    const dx = e.clientX - win.offsetLeft;
    const dy = e.clientY - win.offsetTop;
    const move = ev => {
        win.style.left = (ev.clientX - dx) + 'px';
        win.style.top  = (ev.clientY - dy) + 'px';
    };
    document.addEventListener('mousemove', move);
    document.addEventListener('mouseup', () =>
        document.removeEventListener('mousemove', move), {once:true});
}
```

---

## 7. Test ve Analiz

### 7.1 Test Ortamları

| Ortam | Araç | Sonuç |
|---|---|---|
| Bare-metal kernel | QEMU 8 (`qemu-system-i386`) | ✅ Boot, grafik, fare çalışıyor |
| Masaüstü app | EGOS.exe (Windows 11) | ✅ Tüm özellikler çalışıyor |
| Tarayıcı (HTML) | Chrome / Edge (index.html) | ✅ GUI çalışıyor, iframe kısıtlı |

### 7.2 Performans Gözlemleri

| Konu | Gözlem |
|---|---|
| Framebuffer yazım hızı | 1024×768×4B = ~3MB/frame → `swap_strip` ile optimize edildi |
| GUI yanıt süresi | < 16ms (60 FPS eşdeğeri pencere sürükleme) |
| EGOS.exe başlangıç | ~1.2s (WebView2 init süresi) |
| Bellek kullanımı | ~80MB RAM (WebView2 dahil) |

### 7.3 Bilinen Kısıtlamalar

- **iframe tabanlı tarayıcı:** YouTube/Google gibi siteler `X-Frame-Options` nedeniyle `index.html` doğrudan açıldığında iframe'e gelmez; `EGOS.exe`'de `browserOverlay` (WebView2) bu sorunu çözmektedir.
- **Kernel saati:** PIT olmadan döngü sayacına dayalı uptime hesaplaması yaklaşıktır; gerçek RTC (0x70/0x71 portları) v3.0'a bırakılmıştır.
- **Çoklu görev:** Kernel henüz preemptive scheduling içermemektedir.

---

## 8. Karşılaşılan Zorluklar ve Çözümler

| Zorluk | Çözüm |
|---|---|
| **GCC cross-compiler kurulumu** | `i686-elf-gcc` toolchain manuel olarak derlendi |
| **VBE mode bilgisi multiboot'tan alma** | `mb_info->framebuffer_addr` 64-bit alanı 32-bit'e `& 0xFFFFFFFF` ile kesildi |
| **Fare paket senkronizasyonu** | 3 baytlık pakette faz kayması → `byte_index` state machine ile çözüldü |
| **WebView2 iframe kısıtlaması** | `Form1.cs`'e ikinci `WebView2` kontrolü eklendi; JS ↔ C# mesaj köprüsü kuruldu |
| **OneDrive sync yavaşlığı** | `publish/` klasörü manuel olarak kopyalandı |
| **PIT'ten nested interrupt** | EOI (End of Interrupt) sıralaması `0x20` portuna write ile düzeltildi |
| **Bitmap font karakter eşleme** | ASCII tablo offsetleri (`c - 0x20`) ile 59 karakter glyph tablosu oluşturuldu |

---

## 9. Sonuç

EGOS projesi, işletim sistemleri dersinin temel konularını uygulama düzeyinde pekiştiren kapsamlı bir geliştirme deneyimi sunmuştur. Bare-metal seviyede çekirdek yazmak; kesme yönetiminin, bellek düzeninin ve donanım sürücü geliştirmenin ne kadar detaylı bir alan olduğunu somut biçimde ortaya koymuştur.

GUI katmanı ise modern masaüstü işletim sistemlerinin kullanıcı deneyimi tasarımı açısından zorluklarını göstermiştir.

**Gelecek Sürüm (v3.0) için Planlanan Özellikler:**

- [ ] **Sayfalama (Paging):** 4KB sayfa tabloları ile sanal bellek yönetimi
- [ ] **Preemptive Round-Robin Scheduler:** Çok işlem desteği
- [ ] **RTC Sürücüsü:** Gerçek tarih/saat CMOS'tan okuma (port 0x70/0x71)
- [ ] **FAT12 Dosya Sistemi:** Disket/disk okuma desteği
- [ ] **Sistem Çağrıları:** `int 0x80` ile kullanıcı-kernel geçişi
- [ ] **ELF Yükleyici:** Harici program yükleyip çalıştırabilme

---

## 10. Kaynakça

| Kaynak | Tür |
|---|---|
| **OSDev Wiki** (wiki.osdev.org) | Online belgeleme |
| **Intel® 64 and IA-32 Architectures Software Developer Manual** | Donanım başvurusu |
| Tanenbaum, A. S. — *Modern Operating Systems* (4. Baskı) | Kitap |
| Silberschatz, Galvin, Gagne — *Operating System Concepts* (10. Baskı) | Kitap |
| **GRUB2 Multiboot Specification** | Online belgeleme |
| **Microsoft WebView2 API Reference** (learn.microsoft.com) | Online belgeleme |
| **Bran's Kernel Development Tutorial** | Online kaynak |
| **James Molloy's Kernel Tutorial** (jamesmolloy.co.uk) | Online kaynak |

---

*Bu rapor EGOS v2.0 (Mart 2026) sürümünü kapsamaktadır. Proje aktif geliştirme aşamasındadır.*
