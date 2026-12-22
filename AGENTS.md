# Repository Instructions

İki tarla parselini Deneyap Kart ile ölçen ve sonuçları kartın kendi Wi-Fi ağındaki web sayfasında gösteren PlatformIO projesi.

## Project Layout

- `src/`: Kart kodu; donanıma bağlı ayarlar yalnızca `config.h` içinde, alarm mantığı Arduino'ya bağlı olmayan `threshold.h` içinde
- `web/`: Firmware'e gömülen tek dosyalık arayüz
- `.github/workflows/`: `web/` klasörünü test modunda GitHub Pages'te yayımlayan workflow
- `scripts/`: Arduino IDE paketini `dist/` içine üreten script
- `test/`: Alarm mantığının bilgisayarda çalışan testleri

## Commands

```sh
pio run -e deneyapkart1Av2
pio run -e deneyapkart1A
pio run -e deneyapkart
pio test -e native
python scripts/build-sketch.py
```

`pio` PATH'te değilse `~/.platformio/penv/Scripts/pio.exe` ile çalıştır.

## Rules

- Takımın kullandığı kart v2; diğer ortamlar yedek kart içindir.
- `src/` içindeki dosyalar Arduino IDE paketine de girer; PlatformIO'ya özgü kod ekleme.
- Arayüzde dış font, kütüphane veya CDN kullanma; kartın ağında internet yok.
- Değerin durumuna (`normal`, `low`, `high`, `fault`) kart karar verir; sayfa yalnızca gösterir. Test modunu çalıştıran `createTest` bunun dışındadır; oradaki `HYSTERESIS` değerlerini `src/main.cpp` ile aynı tut.
- `/api/data` alanlarını değiştirirsen `src/main.cpp`, `web/index.html` ve oradaki `createTest` işlevini birlikte güncelle.
- Analog sensörler için yalnızca `A0`-`A3` pinlerini kullan; bunlar üç kart modelinde de ADC1'e bağlı, ADC2 pinleri ise Wi-Fi açıkken okunmaz.
- Yağmur bilgi olarak gösterilir, uyarı sayılmaz.
