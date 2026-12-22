# Repository Instructions

İki tarla parselini Deneyap Kart ile ölçen ve sonuçları kartın kendi Wi-Fi ağındaki web sayfasında gösteren PlatformIO projesi.

## Project Layout

- `src/`: Kart kodu; donanıma bağlı ayarlar yalnızca `config.h` içinde, alarm mantığı Arduino'ya bağlı olmayan `threshold.h` içinde
- `web/`: Firmware'e gömülen tek dosyalık arayüz
- `test/`: Alarm mantığının bilgisayarda çalışan testleri

## Commands

```sh
pio run -e deneyapkart1A
pio run -e deneyapkart1Av2
pio run -e deneyapkart
pio test -e native
```

`pio` PATH'te değilse `~/.platformio/penv/Scripts/pio.exe` ile çalıştır.

## Rules

- Arayüzde dış font, kütüphane veya CDN kullanma; kartın ağında internet yok.
- Değerin durumuna (`normal`, `low`, `high`, `fault`) kart karar verir; sayfa yalnızca gösterir. `createDemo` bunun dışındadır.
- `/api/data` alanlarını değiştirirsen `src/main.cpp`, `web/index.html` ve oradaki `createDemo` işlevini birlikte güncelle.
- Analog sensörler için yalnızca `A0`-`A3` pinlerini kullan; bunlar üç kart modelinde de ADC1'e bağlı, ADC2 pinleri ise Wi-Fi açıkken okunmaz.
- Yağmur bilgi olarak gösterilir, uyarı sayılmaz.
