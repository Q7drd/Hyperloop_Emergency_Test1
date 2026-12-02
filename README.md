# Hyperloop_Emergency_Test1


Bu proje, STM32 üzerinde sıcaklık takibi ve birbirinden bağımsız iki acil durum rölesinin kontrolünü sağlar.

- **Otomatik acil durum:** Yüksek sıcaklık veya sıcaklık sensörü hatasında ilgili röleye tetik komutu verir.
- **Manuel acil durum:** Başka bir kontrolcüden gelen dijital isteğe göre ayrı röleye tetik komutu verir.
- **İzleme:** Sıcaklık ve durum değişkenleri STM32CubeMonitor üzerinden grafik ve metin olarak görüntülenir.

## 1. Kullanılan donanım ve yazılımlar

| Bileşen | Görevi |
|---|---|
| STM32F407G-DISC1 / STM32F407VGT6 | Ölçüm ve kontrol |
| DS18B20 | Sayısal sıcaklık ölçümü |
| LOW ile tetiklenen röle devreleri | İki ayrı acil durum çıkışının kontrolü |
| ST-LINK | Program yükleme ve değişkenleri izleme |
| STM32CubeIDE 1.18.1 | Projeyi düzenleme ve derleme |
| STM32CubeMonitor | Canlı grafik ve durum gösterimi |

Rölelerin beslemesi ve yük bağlantıları, kullanılan röle devresine göre ayrıca hazırlanmalıdır. STM32 pinleri röle bobinine doğrudan bağlanmaz; uygun sürücü veya röle modülünün kontrol girişine bağlanır.

## 2. Pin bağlantıları

Güncel pin düzeni:

| STM32 pini | Kod etiketi | Ayar | Görevi |
|---|---|---|---|
| **PB0** | `DS18B20_DATA` | Output Open-Drain | DS18B20 veri hattı |
| **PD0** | `EMERGENCY_RELAY` | Output Push-Pull | Sıcaklık / sensör hatası rölesi |
| **PD8** | `REMOTE_EMERGENCY` | Input Pull-down | Manuel acil durum isteği |
| **PD9** | `MANUEL_RELAY` | Output Push-Pull | Manuel acil durum rölesi |

> Önceki sürümlerde manuel giriş PD1, manuel röle çıkışı PD2 idi. Güncel bağlantıda PD8 ve PD9 kullanılır.

### Sinyal seviyeleri

| Sinyal | LOW | HIGH |
|---|---|---|
| PD8 manuel giriş | Manuel istek yok | Manuel acil durum isteği var |
| PD0 sıcaklık rölesi çıkışı | Röle komutu aktif | Röle komutu pasif |
| PD9 manuel röle çıkışı | Röle komutu aktif | Röle komutu pasif |

GPIO seviyeleri nominal olarak LOW için yaklaşık **0 V**, HIGH için yaklaşık **3,3 V** seviyesindedir.

**Kodda “aktif = 1” olması, fiziksel çıkışın HIGH olduğu anlamına gelmez.** Röleler LOW ile tetiklendiği için aktif komutta çıkış LOW yapılır.

### DS18B20 bağlantısı

- Veri hattı → **PB0**
- GND → **ortak GND**
- VDD → sensöre uygun besleme
- Veri hattı için uygun pull-up bağlantısı bulunmalıdır; bu projede PB0'ın dahili pull-up'ı kullanılmaz.
- STM32 ile sensör devresinin GND referansı ortak olmalıdır.

PB0, Open-Drain modunda hattı LOW’a çeker veya serbest bırakır. Sensör de aynı hat üzerinden cevap verir.

Haricî besleme kullanılması, veri haberleşmesi için gerekli ortak GND bağlantısını ortadan kaldırmaz.

Bağlantıları güç kapalıyken yapın.

## 3. Sıcaklık alarmının çalışma mantığı

Kodda iki farklı sıcaklık sınırı kullanılır:

```c
#define TEMPERATURE_LIMIT_C 35.0f
#define TEMPERATURE_RESET_C 33.0f
```

| Ölçüm durumu | Alarm davranışı |
|---|---|
| Sıcaklık **35 °C’den büyükse** | Sıcaklık alarmı aktif olur |
| Sıcaklık **33 °C veya altındaysa** | Sıcaklık alarmı pasif olur |
| Sıcaklık **33–35 °C arasındaysa** | Önceki alarm durumu korunur |
| Geçerli sensör verisi alınamıyorsa | Sıcaklık rölesi komutu aktif olur |

**Tam 35 °C, yeni bir sıcaklık alarmını başlatmaz.** Kodda `>` karşılaştırması kullanılır.

İki eşik arasındaki fark, rölenin sınır çevresinde sürekli açılıp kapanmasını önler. Bu davranışa **histerezis** denir.

Örnek:

| Sıcaklık sırası | Sıcaklık alarmı |
|---|---|
| 25 °C | Pasif |
| 36 °C | Aktif |
| 34 °C | Aktif kalır |
| 33 °C | Pasif olur |

Sensör hatası, sıcaklık alarmından ayrı değerlendirilir. `temperature_alarm = 0` olsa bile `sensor_ok = 0` ise sıcaklık rölesine aktif komut verilir.

## 4. Manuel acil durumun çalışma mantığı

Başka bir kontrolcü, PD8 girişine dijital sinyal gönderir.

```text
PD8 HIGH → manuel istek aktif → PD9 LOW
PD8 LOW  → manuel istek pasif → PD9 HIGH
```

Mevcut kod, manuel isteği girişin seviyesine göre takip eder:

- İstek boyunca PD8 HIGH tutulmalıdır.
- PD8 LOW’a döndüğünde manuel röle komutu pasif olur.
- Kısa darbeyi hafızada tutan veya reset bekleyen bir kilitleme mantığı bulunmaz.

Sıcaklık rölesi ve manuel röle birbirinden bağımsızdır. Sıcaklık alarmı PD0’ı, manuel istek PD9’u yönetir.

## 5. Kodun genel akışı

1. Saat, GPIO, TIM2 ve USART2 hazırlanır.
2. TIM2 başlatılır.
3. Başlangıçta iki röle çıkışına pasif komut verilir.
4. Ana döngüde manuel giriş okunur ve röleler güncellenir.
5. DS18B20’ye sıcaklık dönüşümünü başlatma komutu gönderilir.
6. Dönüşümün tamamlanması için gereken süre takip edilir.
7. Sensör sonucu okunur ve doğrulanır.
8. Sıcaklık alarmı güncellenir.
9. İzleme değişkenleri ve UART mesajları güncellenir.
10. İşlem tekrar edilir.

Başlangıçta `sensor_ok = 0` olduğu için ilk geçerli ölçüme kadar ana döngü sıcaklık rölesine aktif komut verebilir.

### Zamanlama

- **TIM2:** Sensörle haberleşmede mikrosaniyelik gecikmeler oluşturur.
- **HAL_GetTick():** Ölçüm ve tekrar deneme sürelerini takip eder.
- Dönüşüm sonucu yaklaşık **800 ms** sonra okunur.
- Sonraki ölçüm için yaklaşık **100 ms** ara kullanılır.

Dolayısıyla yeni sıcaklık sonucu yaklaşık 0,9 saniye aralıklarla oluşur; haberleşme ve işlem süreleri buna eklenir.

800 ms boyunca ana döngüyü durduran bir `HAL_Delay()` kullanılmaz. Bu sürede manuel giriş kontrol edilmeye devam eder. Ancak sensör haberleşmesi ve UART gönderimi sırasında kısa süreli bloklamalar vardır.

## 6. Temel fonksiyonlar

| Fonksiyon | Görevi |
|---|---|
| `delay_us()` | TIM2 ile mikrosaniyelik bekleme |
| `DS18B20_LineLow()` | Veri hattını LOW’a çekme |
| `DS18B20_LineRelease()` | Veri hattını serbest bırakma |
| `DS18B20_LineRead()` | Veri hattının seviyesini okuma |
| `DS18B20_Reset()` | Sensörün varlığını kontrol etme |
| `DS18B20_WriteBit()` / `WriteByte()` | Sensöre veri gönderme |
| `DS18B20_ReadBit()` / `ReadByte()` | Sensörden veri okuma |
| `DS18B20_CalculateCRC()` | Alınan verinin CRC değerini hesaplama |
| `DS18B20_StartConversion()` | Sıcaklık ölçümünü başlatma |
| `DS18B20_ReadResult()` | Sonucu doğrulama ve °C’ye çevirme |
| `Emergency_RelaySet()` | Sıcaklık rölesi çıkışını yönetme |
| `Manual_RelaySet()` | Manuel röle çıkışını yönetme |
| `Emergency_Update()` | Alarm ve giriş durumlarını rölelere uygulama |

### Röle kararı

```c
void Emergency_Update(void)
{
    uint8_t temperature_active =
        (temperature_alarm != 0U) ||
        (sensor_ok == 0U);

    Emergency_RelaySet(temperature_active);

    Manual_RelaySet(
        (remote_emergency != 0U) ? 1U : 0U);
}
```

Burada `||`, “veya” anlamına gelir. Sıcaklık alarmı veya sensör hatası olması, sıcaklık rölesini aktif etmek için yeterlidir.

## 7. İzlenen değişkenler

| Değişken | Anlamı |
|---|---|
| `temperature_c` | Son geçerli sıcaklık değeri, °C |
| `sensor_ok` | 1: geçerli ölçüm, 0: ölçüm hatası / henüz geçerli ölçüm yok |
| `temperature_alarm` | Histerezisli sıcaklık alarmı |
| `remote_emergency` | Manuel girişin okunan durumu |
| `relay_command_active` | Sıcaklık rölesi komutu |
| `manual_relay_command_active` | Manuel röle komutu |
| `test_mode_active` | Derlemede seçilmiş sensör test modu bilgisi |

**Röle komut değişkenleri fiziksel röle geri bildirimi değildir.** Değerin 1 olması, yazılımın tetik komutu verdiğini gösterir; rölenin gerçekten çektiğini doğrulamaz.

Sensör hatasında `temperature_c` son geçerli değerde kalabilir. Bu nedenle sıcaklık, `sensor_ok` bilgisiyle birlikte değerlendirilmelidir.

## 8. Projeyi CubeIDE’de açma

1. Depoyu klonlayın veya **Code → Download ZIP** ile indirin.
2. ZIP indirdiyseniz arşivi çıkarın.
3. STM32CubeIDE’yi açın.
4. **File → Import → General → Existing Projects into Workspace** yolunu izleyin.
5. **Select root directory** alanında `.project` dosyasının bulunduğu klasörü seçin.
6. Projeyi işaretleyip **Finish** düğmesine basın.
7. **Build Project** ile derleyin.

Önerilen IDE sürümü: **STM32CubeIDE 1.18.1**.

Pin tanımlarını `.ioc` dosyası ve `Core/Inc/main.h` üzerinden kontrol edin. Bu proje STM32F407 hedefi için hazırlanmıştır; farklı işlemcili karta doğrudan yüklenmemelidir.

## 9. Programı karta yükleme

1. Kartı ST-LINK USB bağlantısından bilgisayara bağlayın.
2. CubeMonitor’de veri toplamayı durdurun; ST-LINK bağlantısını serbest bırakın.
3. CubeIDE’de projeyi derleyin.
4. **Run As → STM32 C/C++ Application** seçeneğini kullanın.
5. Yüklemenin başarılı olduğunu konsoldan kontrol edin.

Debug ile yüklediyseniz program duraklamış olabilir. Çalıştırmak için **Resume / F8** kullanın. CubeMonitor’e geçmeden önce aktif debug oturumunu sonlandırın.

Kart değiştirildiğinde ST-LINK kimliği de değişebilir. IDE ve Monitor ayarlarındaki cihaz seçimini kontrol edin.

## 10. CubeMonitor kurulumu

Depoya eklenen CubeMonitor JSON akış dosyasını kullanın.

1. CubeMonitor’de **menü → Import** seçin.
2. JSON dosyasını içe aktarın.
3. `myProbe_In` ve `myProbe_Out` düğümlerinde kendi ST-LINK cihazınızı seçin.
4. İki düğümün aynı Probe Config ayarını kullandığını kontrol edin.
5. Üstteki `myVariables` düğümünde kendi bilgisayarınızdaki ELF dosyasını seçin:

```text
Hyperloop_Emergency_Test/Debug/Hyperloop_Emergency_Test.elf
```

6. İzlenecek değişkenleri seçin.
7. **Deploy → Dashboard → Start Acquisition** ile başlatın.

### Önemli

- `Debug` klasörü depoya eklenmez; ELF dosyasını kendi bilgisayarınızda **Build** yaparak oluşturursunuz.
- Kodu yeniden derleyip karta yüklediğinizde değişken adresleri değişebilir. Monitor’de ELF seçimini yenileyin.
- Grafiğe ek olarak sıcaklık ve iki röle komutu metin olarak gösterilir.
- “AKTİF” yazısı, yazılımın röle komutunun aktif olduğunu belirtir.

## 11. UART ve ST-LINK farkı

Mevcut CubeMonitor akışı, değişkenleri **ST-LINK üzerinden** okur. UART kablosuna ihtiyaç duymaz.

Kodda UART mesajları da bulunur:

```text
MODE=REAL;TEMP_mC=22625;SENSOR=OK;TEMP_ALARM=0;REMOTE=0;TEMP_RELAY=0;MANUAL_RELAY=0
```

`TEMP_mC=22625`, **22,625 °C** anlamına gelir.

UART ayarı: **115200 baud, 8 veri biti, parity yok, 1 stop biti**.

UART gönderimi ve CubeMonitor izleme birbirinden bağımsızdır.

## 12. Sensör test modu

```c
#define SENSOR_TEST_MODE 0U
```

- `0U`: Gerçek DS18B20 kullanılır.
- `1U`: Gerçek sensör yerine sırasıyla 25, 36, 34 ve 33 °C değerleri üretilir.

Test modu değiştirildikten sonra proje yeniden derlenip karta yüklenmelidir.

Test modu sıcaklık verisini taklit eder; röle çıkışlarını devre dışı bırakmaz.

## 13. Temel testler

Gerçek sensör testlerinde `SENSOR_TEST_MODE = 0U` olmalıdır.

| Test | Beklenen sonuç |
|---|---|
| Geçerli sıcaklık ≤ 33 °C | Sıcaklık rölesi pasif |
| Sıcaklık > 35 °C | Sıcaklık rölesi aktif |
| Alarmdan sonra sıcaklık 34 °C | Alarm aktif kalır |
| Alarmdan sonra sıcaklık ≤ 33 °C | Alarm kapanır |
| Geçerli sensör verisi alınamaması | Sıcaklık rölesi aktif |
| PD8 HIGH | Manuel röle aktif, PD9 LOW |
| PD8 LOW | Manuel röle pasif, PD9 HIGH |

Fiziksel doğrulamada multimetrenin siyah ucu STM32 GND’ye, kırmızı ucu ilgili çıkışa bağlanır:

- Pasif çıkış: yaklaşık **3,3 V**
- Aktif çıkış: yaklaşık **0 V**

Komut değişkeni, pin voltajı ve rölenin fiziksel çalışması ayrı ayrı kontrol edilmelidir.

## 14. Dosya yapısı

| Dosya / klasör | İçeriği |
|---|---|
| `Core/Src/main.c` | Ana uygulama ve sensör/röle fonksiyonları |
| `Core/Inc/main.h` | Pin etiketleri ve tanımları |
| `Drivers/` | HAL ve CMSIS sürücüleri |
| `Hyperloop_Emergency_Test.ioc` | Pin, saat ve çevre birimi yapılandırması |
| `.project`, `.cproject`, `.settings/` | CubeIDE proje ayarları |
| `.ld` dosyaları | Bellek yerleşimi |
| CubeMonitor JSON dosyası | Grafik ve metin gösterim akışı |

`Debug`, `Release` ve `.metadata` klasörlerinin paylaşılması gerekmez.

## 15. Sık karşılaşılan sorunlar

### CubeMonitor: Device not found / not connected

- Kartın ST-LINK USB bağlantısını kontrol edin.
- Doğru ST-LINK kimliğini seçin.
- Aktif IDE debug oturumunu ve ST-LINK güncelleme aracını kapatın.
- `myProbe_In` ve `myProbe_Out` ayarlarını kontrol edin.
- Deploy işlemini tekrar yapın.

### Kod değişti ama Monitor değerleri tutarsız

Karta yüklenen program ile Monitor’de seçilen ELF aynı derlemeye ait olmalıdır. Güncel ELF dosyasını yeniden seçin.

### Manuel röle tetiklenmiyor

- Güncel girişin **PD8**, çıkışın **PD9** olduğunu kontrol edin.
- `remote_emergency` ve `manual_relay_command_active` değerlerini inceleyin.
- Ortak GND ve giriş seviyesini kontrol edin.
- PD9 çıkışını STM32 GND’ye göre ölçün.
- Röle modülünün LOW ile tetiklenmeye ve kullanılan lojik seviyelerine uygun olduğunu doğrulayın.

### Sensör hatası sırasında eski sıcaklık görünüyor

Bu beklenebilir: `temperature_c` son geçerli ölçümü tutar. Güncellik ve geçerlilik için `sensor_ok` kontrol edilmelidir.

## 16. Kapsam

Bu depo, acil durum alt sisteminin geliştirme ve test uygulamasını içerir. Hatasız derleme, fiziksel röle testlerinin veya bütün sistem güvenilirliğinin doğrulandığı anlamına gelmez.

**Geliştiren:** Ahmet Derda Uğurtay
