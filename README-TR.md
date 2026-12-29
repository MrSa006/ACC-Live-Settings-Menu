# Alternate Conversation Camera — Menu Companion 2.1.0 (Dil desteği test adayı)
Skyrim SE/AE 1.7.104.0 • Alternate Conversation Camera 2.4.9 • SKSE Menu Framework 3

## Ne değişti?

2.0.0 orijinal ACC DLL'ini değiştirmeden F1 menüsünden 26 ayarı canlı
uyguluyordu. Kullanıcı 1./3. şahıs geçişlerini, zoom ve letterbox açma/kapatma
işlemlerini oyunda doğruladı. 2.0.1 bu canlı uygulama yöntemini korur.

- INI kaydı artık aktif dosyayı taşımak veya değiştirmek yerine mevcut dosya
  tanıtıcısı üzerinden yazar ve Vortex hardlink'ini korumayı amaçlar.
- Önce ayrı bir .accmenu.bak hazırlanır ve okunarak doğrulanır. Aktif dosya
  kilitli tutulur; kayıtta içerik doğrulanır. Hata olursa önceki veri aynı
  tanıtıcı üzerinden geri yazılmaya çalışılır.
- 2.0.0'da INI kaybolması görüldü. Eski dosya değiştirme işlemi hardlink'i
  koparabilir; kesin hangi deploy işleminin dosyayı kaldırdığı gözlenmedi.
- Ani güç kesintisinde veya oyun kapanmasında yerinde yazma atomik değildir;
  yedekten kurtarmak gerekebilir. INI yoksa otomatik oluşturulmaz.
- Zoom değeri küçüldükçe yakınlaşır. Girilen sayılar izin verilen aralığa
  (zoom için 1–179) sınırlandırılır.

2.0.1 kaynak test adayıdır. Yeni INI kaydı Windows ve Vortex'te tekrar test
edilmeden kesin çözüm veya kararlı sürüm iddiası taşımıyor.

## Derleme (Windows)

1. Kaynak ZIP'i yerel SkyrimBuild altında _toolchain ile aynı seviyede **yeni bir
   klasöre** çıkar. Eski kaynak/derleme klasörlerine karıştırma.
2. Build-1.7.104.bat çalıştır. Daha önce Drench/TETHER/ACC derlediğin xmake 3,
   MSVC, 1.7.104 CommonLibSSE-NG ve SKSE Menu Framework 3 API kullanılır.
   Gerekirse ACC_COMMONLIB_ROOT veya ACC_MENU_API_ROOT ortam değişkenlerini ayarla.
   DRENCH_MENU_API_ROOT da geçerli API klasörü olarak kabul edilir.
3. Başarılı derleme dist altında ACC-Menu-2.1.0-Skyrim-1.7.104-DLL.zip oluşturur.
   Sorunda build-error-latest.log gönder.
4. Skyrim kapalıyken Vortex'te eski ACC Menu companion 2.0.0'ı (veya 1.0.0'ı) devre dışı bırak
   (veya yeni sürümle değiştir). Yalnızca dist'teki DLL ZIP'ini kur ve deploy et.
   Orijinal Alternate Conversation Camera 2.4.9 ve SKSE Menu Framework etkin
   kalmalı. Yeni ZIP ACCMenu.dll, varsa PDB, lisans ve açıklama içerir.
   Orijinal ACC DLL'i/INI'si bu pakette bulunmaz. Kaynak ZIP'i Vortex'e kurma.

## İlk oyun testi (2.0.1)

1. Bir kayıt aç, bir NPC ile konuşmadan önce F1 menüsünü aç.
2. Alternate Conversation Camera > Camera. "ACC 2.4.9 binary and settings
   verified" mesajını gör. Gerekiyorsa Check live support kullan.
3. Force first person seç. Force third person ve Switch target otomatik kapanır.
4. Apply live (no restart) tıkla. Görev kuyruğa alınır; F1 oyunu duraklatıyorsa
   menüyü kapatıp oyunun devam etmesini sağla. Yeni konuşma başlat.
   F1'de "Live settings applied and read back. Start a new dialogue." beklenir.
5. Konuşma bittikten sonra Force third person seçerek tersini dene.
   Switch target isteniyorsa yeniden seç. Lock on otomatik açılır.
6. Sonra Offsets veya Interface sayfasında Letterbox gibi başka bir ayarı dene.
7. Sonucu beğenince Save INI ile kalıcı kaydet. "INI saved" sonucunu bekle.
   Yalnız Apply live kullanırsan oyun yeniden başlatıldığında kayıtlı INI yüklenir.
8. Skyrim'i kapat. Aktif INI'nin ve .accmenu.bak'ın ikisinin de yerinde olduğunu,
   ilgili değerlerin INI'de kaydedildiğini doğrula. Vortex hardlink kullanıyorsa
   staging kopyasına da aynı değişiklik yansımış olmalı.
9. Vortex Deploy yap ve yeniden oyun aç. Menü ve kaydedilen ayarlar kalmalı.
   2.0.0'da INI kaybolduysa .bak'ı güvenli bir yere kopyala ve orijinal ACC
   modunu yeniden kurarak INI'yi deploy et; sonra yeni kaydı test et.

## Menü

- Apply live (no restart): taslağı bu Skyrim oturumuna uygular; diske yazmaz.
- Save INI: değişen INI alanlarını kalıcı kaydeder; kendisi belleğe yazmaz.
- Auto apply field changes: varsayılan kapalı. İlk başarılı manuel testten
  sonra istersen aç. Alan düzenlemelerini oyun-thread görevine sırayla alır.
  Konuşma ve yükleme menülerinde reddeder; otomatik INI kaydı yapmaz.
- Check live support: uygun DLL olup olmadığını tekrar kontrol eder, belleği değiştirmez.
- Reload draft from INI: dosyayı tekrar okur; canlı ayarları geri almaz.
  Geri almak için yeniden Apply live kullan.
- Use last live readback as draft: son doğrulanmış canlı değerleri taslağa alır.
  Save INI istersen kalıcı hale getirir.
- Load 2.4.9 defaults (draft): varsayılanları taslağa alır; uygulama ve kayıt ayrıdır.
- Sayısal editör sınırları ihtiyatlı aralıklardır, motorun kesin sınırları değildir.
  2.4.9 yükleyicisi offset değerlerini tam sayıya dönüştürür. Bu yüzden menü
  tam sayı gösterir; önceden var olan ondalıklı INI metni değiştirilmedikçe korunur.

## Uyum ve güvenlik

Canlı yazma yalnızca doğrulanan 288256-byte ACC 2.4.9 DLL'i için
etkindir (SHA-256: 0992a6f57ff47ecdb2d815d0997a05059d6814e9b0f1bd8a755de07d93cef54e).
Bu hash başka bir 2.4.9 derlemesini temsil etmeyebilir. Uyumsuz DLL'de sadece
INI düzenleme kullanılabilir; kayıt sonrası Skyrim'i yeniden başlat.

Her canlı uygulamada dosya hash'i, yüklenmiş PE64 başlığı, image boyutu, canlı
ayar yükleyicisi pencere hash'i ve hedeflerin aynı modüle ait yazılabilir veri
sayfalarında olduğu kontrol edilir. Kod sayfaları değiştirilmez. 26 adres
orijinal DLL'in ayar yükleyicisinin RIP-relative yazma talimatlarından çıkarıldı.
Adresler ASLR uyumludur. Kamera kodu, oyun save dosyaları ve orijinal DLL
dosyası değiştirilmez; ayrı hook, trampoline, ESP, PEX veya diğer DLL yaması yok.
Bellek yazmaları CAS ile yapılır; çakışmada mümkünse önceki değerler geri alınır,
tam geri dönüş doğrulanamazsa bu oturumda canlı yazma kilitlenir. Bu kontroller
oyunda tamamen hatasız davranış garantisi değildir. Deneme öncesi save ve INI
yedekle. Başka bir DLL ile aynı ayarları değiştirmemeye dikkat et.

INI tarafında 26 anahtar doğrulanır; yorumlar, satır sonları, bilinmeyen ve
değişmeyen alanlar korunur. Harici değişiklik algılanınca kaydetme reddedilir.
Önceki INI, AlternateConversationCamera.ini.accmenu.bak adıyla bağımsız
dosya olarak saklanır; bir önceki sürümü tutar. Aktif INI dosyası değiştirilmez
ve silinmez; aynı tanıtıcı üzerinden güncellenir. Ani kesintide yedek gerekebilir.
Oyunu kapatarak yedekten geri dön. Yama mod yöneticisinin yeni deploy,
reinstall veya purge işleminde yaptığı harici değişiklikleri engelleyemez.

## Kontrol edilenler

- tools/verify_acc249.py: gerçek DLL'in hash, PE bölüm yerleşimi, relocation
  içermeyen 1794-byte yükleyici imza alanı, 26 yazma talimatı/tipi ve adresi geçti.
  Kullanım: python tools/verify_acc249.py path/to/AlternateConversationCamera.dll
- tests/test_ini.cpp: gerçek INI şeması, kaydetme ile veri/yorum koruma, doğrulama.
- tests/test_live.cpp: 26 alan için encode/decode, tam sayıya dönüşüm, sıralı
  yazma, rollback, başka yazıcı çakışmasında üzerine yazmama.
- tests/test_companion_mock.py: menü kaydı, gerçek geçici hardlink üzerinde
  kaydetme, bağımsız yedek, dosya boyutu değişikliği, eksik INI, dışarıdan
  değişiklik reddi, yazma/truncate/flush hatalarında geri alma, sayısal sınırlar,
  canlı görev ve kalıcı kaydın bağımsızlığı.
- **2.0.1 Windows MSVC/xmake derlemesi ve gerçek Skyrim/Vortex kayıt testi bu ortamda yapılmadı.**
  Yerel derleme sonrası ACCMenu.log dosyasını kontrol et:
  Documents\My Games\Skyrim Special Edition\SKSE\ACCMenu.log

Orijinal ACC varlıkları/kaynak kodu bu arşive dahil edilmemiştir.

## 2.1.0 — Dil desteği

İngilizce, Türkçe, Almanca, Fransızca, İspanyolca, Brezilya Portekizcesi,
Rusça ve Basitleştirilmiş Çince için harici UTF-8 JSON dosyaları eklendi.
Menünün üstünden dil seçilir, tercih ACCMenu.ini dosyasına kaydedilir.
Kamera modunun INI dosyası bundan etkilenmez. Eksik/geçersiz çeviriler
İngilizceye döner. Menü gezinme isimleri ve bazı teknik hata ayrıntıları
İngilizce kalır. Yeni diller DLL derlemeden eklenebilir; TRANSLATING.md'ye bakın.
Windows derlemesi, oyun içi davranış ve font kapsamı henüz test edilmedi.
