# تندو (Tando)

تندو یک ربات/اسباب‌بازی تعاملی بر پایه ESP32-S3 است که با دو نمایشگر گرد، سنسور لمسی خازنی، RFID و LED به رفتار کاربر واکنش نشان می‌دهد.

این مخزن برای توسعه Firmware نسخه دموی ۳۰ دقیقه‌ای تندو استفاده می‌شود.

## پیش‌انتشار 0.11.0-rc.6

این نسخه برای دو نمایشگر GC9A01، سنسور TTP223 و سه کارت جدید RC522 آماده شده است. برای نصب از فایل `tando-0.11.0-rc.6-sketch.zip` استفاده کنید.

این نسخه در شاخهٔ `develop` برای آزمون سخت‌افزاری آماده شده است. نسخهٔ پایدار ثبت‌شده [v0.7.1](https://github.com/vahid162/tendo/releases/tag/v0.7.1) است. فایل‌های منتشرشده در [صفحهٔ انتشارها](https://github.com/vahid162/tendo/releases) قرار دارند.

### نصب روی برد تندو

۱. در حالت خاموش، سیم‌های دو نمایشگر، حسگر و کارت‌خوان را مطابق جدول پایه‌ها بررسی کنید.

۲. فایل ZIP را استخراج کنید. پوشهٔ `tando_final_demo_15min` و تمام ۱۷ فایل کد را کنار هم نگه دارید. فایل `tando_final_demo_15min.ino` را مستقیماً باز کنید. دمو با وجود نام قدیمی پوشه، ۳۰ دقیقه است.

۳. در Arduino IDE برد `ESP32S3 Dev Module` را با هستهٔ `4.0.0`، فلش ۸ مگابایت، QSPI PSRAM و CPU روی ۲۴۰ مگاهرتز انتخاب کنید. برای مبدل سریال خارجی از `USB CDC On Boot = Disabled` و `Erase All Flash Before Sketch Upload = Disabled` استفاده کنید. اگر درگاه را عوض کردید، گزینه‌ها را با برد تطبیق دهید.

۴. ابتدا Verify و سپس Upload را اجرا کنید. در Serial Monitor سرعت را 115200 بگذارید و `t` بفرستید. حسگر را دست‌کم یک ثانیه لمس کنید و سپس دستتان را بردارید. به ترتیب پیام‌های `TTP223 HIGH`، `TTP223 PET` و `TTP223 LOW` را بررسی کنید. فرمان `D` حافظهٔ پیشرفت فعال را پاک می‌کند.

۵. راه‌اندازی صفحه‌ها با ۱ مگاهرتز و رسم با ۴۰ مگاهرتز انجام می‌شود. در `TandoConfig.h` فقط سرعت‌هایی را انتخاب کنید که در تست هر دو صفحه سالم بوده‌اند. مثلاً برای ۲۰ مگاهرتز مقدار `TFT_DRAW_HZ` را 20000000 بگذارید. اگر تنها حالت نرم‌افزاری درست است، `TANDO_SOFT_SPI` را 1 کنید و دوباره کامپایل کنید. این حالت می‌تواند انیمیشن و خواندن ورودی‌ها را کند کند.

برنامه برای داده‌های قدیمی نسخهٔ ۳ یا ۴، پیشرفت مستقلی در `tandoTTPv5` شروع می‌کند. امتیازها به قالب جدید تبدیل نمی‌شوند. اگر دادهٔ نسخهٔ ۵ در `tandoDemo` باشد همان داده استفاده و به‌روز می‌شود.

فایل اصلی Firmware:

```text
firmware/tando_final_demo_15min/tando_final_demo_15min.ino
```

این فایل نقطهٔ ورود Firmware است؛ `setup()` و `loop()` اجرای ماژول‌های همان پوشه را هماهنگ می‌کنند.

ویژگی‌های فعال:

- دو چشم روی دو نمایشگر GC9A01 با رزولوشن 240×240
- حرکت زنده و بازیگوش چشم‌ها در حالت Idle با cadence آرام‌تر در Stage 2 و Stage 3
- پلک‌زدن خودکار با بسته‌شدن غالب از پلک بالا (Top-Lid-Dominant)
- نوازش با TTP223 روی GPIO8 پس از حداقل یک ثانیه لمس پیوسته

- State Manager جدید برای جلوگیری از گم‌شدن واکنش‌ها هنگام اجرای انیمیشن دیگر
- غیرفعال شدن PET در حالت Sleep
- صف مستقل برای Stage 2 / Stage 3 / Completion
- برای لمس بعدی باید حسگر رها شود.

- دو تگ FOOD
- یک تگ SLEEP
- خواب پایدار وابسته به حضور SLEEP TAG
- Credit خواب با Active Demo Time محلی هر Stage: از 06:00 و Sleep Request فقط از 09:00
- حلقه Progress متقارن دور هر دو چشم
- سه Stage ده‌دقیقه‌ای
- مجموع زمان Demo برابر ۳۰ دقیقه Active Time
- لایه شخصیت خودکار عمومی با چهار خانواده رفتار: Look Around / Wink / Eye Smile / Play Invite
- زمان‌بندی نامنظم رویدادهای شخصیت عمومی در سه کلاس 8–20، 20–55 و 55–120 ثانیه
- انتخاب وزن‌دار با Jitter، کاهش احتمال تکرار ۲–۳ رفتار اخیر و افزایش زمینه‌ای احتمال Play Invite در سکوت طولانی‌تر
- Hunger و Pet Request عضو Pool عمومی Random نیستند و با Scheduler مستقل Stage-aware اجرا می‌شوند
- ذخیره Stage، Progress و زمان Demo در NVS
- PWM برای LED واکنش روی GPIO21

## چشم‌ها هنگام درخواست غذا و نوازش

تا زمانی که ران مرغ یا قلب زیر چشم‌ها دیده می‌شود، اندازهٔ چشم ۱۰۰×۵۸ پیکسل است و نگاه همچنان حرکت می‌کند. پلک‌زدن، چشمک و حالت‌های خودکارِ تغییر شکل چشم موقتاً متوقف می‌شوند. بین پایین هاله و بالای علامت دست‌کم ۷ ردیف خالی می‌ماند. برای پیش‌نمایش، در سریال `r` را برای قلب و پس از پایان آن `h` را برای غذا بفرستید. نمایش هرکدام ۱۰ ثانیه طول می‌کشد و با واکنش واقعی قطع می‌شود.

رنگ حلقهٔ پیشرفت با مرحلهٔ دمو تغییر می‌کند. در مرحلهٔ اول سبز، از دقیقهٔ ۱۰ زمان فعال فیروزه‌ای و از دقیقهٔ ۲۰ طلایی است. بدنهٔ چشم در هر سه مرحله فیروزه‌ای است.

## تفاوت لبخند خودکار با نوازش

در حالت بی‌کاری، لبخند با بالا آمدن ملایم پلک پایین و نگاه مستقیم نمایش داده می‌شود. در حرکت‌های خودکار گونهٔ صورتی ظاهر نمی‌شود و چشم‌ها هم‌زمان به داخل نمی‌چرخند. حلقهٔ پیشرفت در این حالت دیده می‌شود. برای پیش‌نمایش لبخند، در سریال `e` بفرستید. این فرمان امتیازی اضافه نمی‌کند.

وقتی تندو بیدار است و یک ثانیه حسگر را لمس می‌کنید، چشم‌ها برای نوازش به بالا و داخل نگاه می‌کنند، برق سفید و گونه‌های صورتی دیده می‌شود و حلقه موقتاً پنهان می‌شود. در سریال `TTP223 PET hold=` نشان می‌دهد حسگر لمس معتبر ثبت کرده است. پیام `AUTONOMOUS -> SMILE` مربوط به لبخند است. قلب صورتی زیر چشم‌ها درخواست نوازش است و با دریافت نوازش فرق دارد.

## حلقهٔ پیشرفت در لبهٔ نمایشگر

در این نسخه، حلقه روی سطح کامل ۲۴۰×۲۴۰ هر دو نمایشگر رسم می‌شود. از هر سمت یک پیکسل حاشیه برای لبهٔ گرد در نظر گرفته شده است. ضخامت قسمت رنگی ۳ پیکسل است و هنگام تپش به ۴ پیکسل می‌رسد. برای تنظیم فاصله در پنل‌هایی که قاب بخشی از حلقه را می‌پوشاند، مقدار `RING_INSET` در `TandoConfig.h` را افزایش دهید.

وقتی شکل و رنگ حلقه ثابت است، برنامه فقط ناحیهٔ مرکزی ۲۰۰×۲۰۰ را به نمایشگر می‌فرستد. هنگام تغییر امتیاز، تپش، پنهان شدن یا بازگشت حلقه، کل صفحه به‌روز می‌شود. اندازه و دامنهٔ حرکت چشم‌ها ثابت مانده است. بافر مشترک تصویر اکنون ۱۱۵٬۲۰۰ بایت حافظه نیاز دارد.

## تغییرات پیشین در نسخهٔ 0.11.0-rc.3

- در بی‌کاری هدف نگاه از مرکز تا ۳۱ پیکسل به چپ و راست، ۱۶ پیکسل به بالا و ۱۴ پیکسل به پایین می‌رود. مسیر نگاه خودکار هم بازتر شده است. زمان‌بندی و حالت نوازش حفظ شده‌اند.
- لحظهٔ تغییر سطح حسگر ثبت می‌شود. اگر تماس بین دو نوبت خواندن حسگر و درست پس از ۱۰۰۰ میلی‌ثانیه تمام شود، نوازش همچنان ثبت می‌شود. هنگام خواب، لمس غیرفعال است.
- برای [ایراد ۲۳](https://github.com/vahid162/tendo/issues/23)، کارت‌خوان شناسه را دوباره می‌خواند. اگر کارت غذا را سریع جایگزین کارت خواب کنید، تندو ابتدا بیدار می‌شود و سپس به غذا واکنش نشان می‌دهد. هر بار یک کارت روی خوانشگر بگذارید. در زمان بیدار شدن فقط آخرین کارت جایگزین در صف می‌ماند.
- برای [ایراد ۲۴](https://github.com/vahid162/tendo/issues/24)، هنگام ذخیرهٔ چند مقدار، یک نسخهٔ موقت با کلید `pending5` نوشته می‌شود. اگر ذخیره نیمه‌کاره بماند، در راه‌اندازی بعدی همین نسخه اطلاعات را بازیابی می‌کند. کلیدهای قبلی نسخهٔ ۵ حفظ شده‌اند و نبودن کلید موقت به معنی خواندن مستقیم آن‌هاست. پیش از بازگشت به نرم‌افزار قدیمی، اجازه دهید این نسخه یک بار کامل اجرا شود.
- برای [ایراد ۲۵](https://github.com/vahid162/tendo/issues/25)، توقف ۲۴۰ میلی‌ثانیه‌ای میان واکنش‌ها پس از پایان غیرفعال می‌شود تا پس از کارکرد طولانی دوباره مانع واکنش نشود.

## ساختار ماژولار

از `v0.10.0-rc.9`، کد بر اساس مسئولیت به فایل‌های زیر تقسیم شده است:

از `v0.10.0-rc.11`، همهٔ ۱۷ فایل فریم‌ور در پوشهٔ `firmware/tando_final_demo_15min/` قرار دارند؛ نام‌های جدول زیر نسبت به همین پوشه هستند. فایل‌های `README.md`، `CHANGELOG.md`، `VERSION` و `AGENTS.md` در روت مخزن می‌مانند و `scripts/`، `tests/` و `docs/` نیز پوشه‌های مستقل‌اند.

| فایل | مسئولیت |
|---|---|
| `tando_final_demo_15min.ino` | نقطهٔ ورود، ترتیب راه‌اندازی و اجرای حلقه، شماره نسخه |
| `TandoConfig.h` و `TandoTypes.h` | تنظیمات ثابت و نوع‌های مشترک |
| `Demo.h` / `Demo.cpp` | Active Demo Time، Stage، Progress و ذخیره‌سازی NVS |
| `Reactions.h` / `Reactions.cpp` | واکنش‌ها، صف رویدادها، اولویت‌ها، Sleep و LED |
| `CareRequests.h` / `CareRequests.cpp` | زمان‌بندی مشترک Hunger و PET Request |
| `Eyes.h` / `Eyes.cpp` | نمایشگرها، رسم چشم، حرکت، Blink و شخصیت خودکار |
| `Touch.h` / `Touch.cpp` | تشخیص نوازش با TTP223 و گزارش سطح دیجیتال |
| `Rfid.h` / `Rfid.cpp` | خواندن UID و تشخیص حضور یا حذف Tag |
| `SerialCommands.h` / `SerialCommands.cpp` | فرمان‌های تست و گزارش وضعیت |

همهٔ فایل‌های `.ino`، `.h` و `.cpp` باید در یک پوشهٔ Sketch به نام `tando_final_demo_15min` باشند. Arduino آن‌ها را با هم کامپایل و به یک Firmware تبدیل می‌کند.

در این پیش‌انتشار زمان‌بندی مراحل و امتیازدهی حفظ شده است. تغییرات ورودی لمس، پایه‌ها، کارت‌ها و انتخاب حافظه در ادامه آمده‌اند.

## منطق Demo

### Stage 1
از دقیقه 0 تا 10

### Stage 2
از دقیقه 10 تا 20

### Stage 3
از دقیقه 20 تا 30

### Completion
در پایان 30 دقیقه:

- Completion اجرا می‌شود، اما Progress روی تعداد Creditهای واقعی/مجاز همان Demo ثابت می‌ماند.
- Stage روی 3 باقی می‌ماند.
- تعامل‌ها همچنان واکنش دارند.
- Progress دیگر افزایش پیدا نمی‌کند.

در هر Stage فقط یک Credit برای هر کلاس مراقبت ثبت می‌شود:

- PET
- FOOD
- SLEEP

در نتیجه هر Stage حداکثر 3 Credit دارد و کل Demo برابر 9 Credit است.

PET و FOOD می‌توانند طبق سیاست نمایشی موجود در مرز Stage auto-fill شوند؛ اما **SLEEP هرگز auto-fill نمی‌شود**. بنابراین اگر Sleep معتبر یک Stage انجام نشده باشد، Progress نهایی الزاماً 9/9 یا 100٪ نخواهد بود.


> نام فایل اصلی Firmware فعلاً برای حفظ سازگاری ابزار Release همان `tando_final_demo_15min.ino` باقی مانده است؛ محتوای فعلی آن Demo سی‌دقیقه‌ای را پیاده‌سازی می‌کند.

## اصلاح سازگاری Arduino IDE در v0.8.0-rc.3

در نسخه `v0.8.0-rc.2` خود Arduino IDE هنگام Preprocess فایل `.ino` برای توابعی که پارامتر یا خروجی `AutonomousState` داشتند Prototype خودکار تولید می‌کرد. این Prototypeها ممکن بود قبل از تعریف Enum قرار بگیرند و خطای زیر ایجاد شود:

```text
'AutonomousState' was not declared in this scope
```

در `v0.8.0-rc.3` نوع داخلی `AutonomousState` حفظ شده، اما Boundary توابع Autonomous از `uint8_t` استفاده می‌کند. در نتیجه Prototypeهای خودکار Arduino دیگر به تعریف زودتر Enum وابسته نیستند. منطق Runtime، Random Scheduler و رفتارهای چشمی نسبت به rc.2 تغییر نکرده‌اند.

## شخصیت خودکار در Idle

در `v0.8.0-rc.1` رفتار Idle به دو لایه تقسیم شده است:

```text
Micro Idle
→ نگاه‌های کوچک، Micro movement و Blink طبیعی

Autonomous Personality
→ Look Around / Wink / Eye Smile / Play Invite

Stage-aware Care Requests
→ Hunger: 10-second chicken-drumstick overlay on both displays, up to 10 completed automatic prompts per Stage until FOOD
→ Pet Request: 10-second pulsing ((heart)) alert on both displays, up to 10 completed automatic prompts per Stage until PET
```

رویدادهای شخصیت خودکار عمومی هیچ Credit، Progress یا LED interaction pulse ایجاد نمی‌کنند و Active Demo Time را نیز Resume نمی‌کنند. هر تعامل واقعی کاربر یا رویداد System، Visual خودکار جاری را حذف می‌کند؛ رفتار خودکار قدیمی بعد از Reaction در صف پخش نمی‌شود و Scheduler با یک Delay تصادفی جدید شروع می‌شود.

Hunger و Pet Request از این Pool جدا هستند و طبق سناریوی مراقبتی Stage اجرا می‌شوند.

زمان رویداد عمومی بعدی از سه کلاس نامنظم انتخاب می‌شود:

```text
SHORT  = 8–20 s
MEDIUM = 20–55 s
LONG   = 55–120 s
```

انتخاب رفتار عمومی Sequence ثابت ندارد. وزن پایه با Jitter هر چرخه تغییر می‌کند، رفتارهای ۲–۳ انتخاب اخیر موقتاً وزن کمتری می‌گیرند و احتمال Play Invite با طولانی‌ترشدن سکوت بیشتر می‌شود.

چهار رفتار عمومی Look Around / Wink / Eye Smile / Play Invite در همه Stageها باقی می‌مانند و شدت Smile/Glow/Playfulness در Stage 2 و Stage 3 بیشتر می‌شود. Hunger مستقل از این Pool و تابع Scheduler مراقبتی همان Stage است.


## Hunger Request / درخواست غذا

هنگام درخواست غذا تصویر ران مرغ زیر هر دو چشم قرار می‌گیرد.

```text
نمایشگر چپ  → چشم + ران مرغ متحرک
نمایشگر راست → چشم + ران مرغ متحرک
```

در هر Stage حداکثر **10 Hunger Request** کامل وجود دارد و هر Request دقیقاً **10 ثانیه** نمایش داده می‌شود، مگر اینکه یک Reaction واقعی آن را قطع کند. اولین FOOD معتبر همان Stage، Hunger را فوراً خاموش می‌کند، FOOD Progress را طبق قانون Stage ثبت می‌کند و تمام Hunger Requestهای باقی‌مانده همان Stage را لغو می‌کند.

### زمان‌بندی Care Requestها

از `v0.10.0-rc.4`، Hunger و Pet Request روی یک **Stage-local wall-clock timeline** اجرا می‌شوند. علت این انتخاب این است که Need Request باید حتی وقتی کودک برای مدتی با تندو تعامل نمی‌کند دیده شود؛ Pause شدن Active Demo Time نباید خود Requestهای نیاز را خاموش کند.

```text
بعد از Boot / در Stage فعلی   → Care Scheduler فعال است
Demo clock RUNNING            → Requestها طبق wall-clock ادامه دارند
Demo clock PAUSED             → Requestها باز هم طبق wall-clock ادامه دارند
```

هر Stage برای Care Scheduler ده Slot یک‌دقیقه‌ای دارد. در هر Slot یک Need در پنجره Early و دیگری در پنجره Late قرار می‌گیرد:

```text
Early window = ثانیه 5 تا 15 همان دقیقه، Random
Late window  = ثانیه 35 تا 45 همان دقیقه، Random
Request      = 10 ثانیه
```

Hunger و Pet Request به‌صورت متناوب Early/Late را می‌گیرند تا روی هم نیفتند و تا سقف 10 بار برای هر Need روی حدود 10 دقیقه پخش شوند. اگر یک پنجره **در همان Boot** به‌علت Reaction/Sleep یا تأخیر Runtime طولانی stale شود، آن Slot Skip می‌شود و Requestهای قدیمی پشت‌سرهم پخش نمی‌شوند.

نکته Reboot: موقعیت wall-clock فعلی Care Scheduler در NVS ذخیره نمی‌شود. بعد از Boot جدید، anchor زمان‌بندی از همان Session جدید شروع می‌شود؛ فقط Stage و Countهای ذخیره‌شده Hunger/Pet Request بازیابی می‌شوند. بنابراین Firmware موقعیت wall-clock قبل از خاموشی را بازسازی نمی‌کند.

اگر Request خودکار با Reaction واقعی قطع شود، Count مصرف نمی‌شود و Retry بعد از پایان Reaction با 5–10 ثانیه wall-clock delay انجام می‌شود. بعد از پایان طبیعی هر Care Request نیز حداقل 5 ثانیه wall-clock cooldown وجود دارد.

**Manual Preview مستقل است:** فرمان `h` حتی اگر FOOD همان Stage قبلاً ثبت شده باشد و حتی اگر Demo clock Pause باشد، Hunger را دقیقاً 10 ثانیه Preview می‌کند. فرمان `r` نیز مستقل از PET satisfaction، quota و Demo clock، Pet Request را 10 ثانیه Preview می‌کند. تنها یک Reaction واقعی/Queued می‌تواند Preview را زودتر قطع کند.

## Pet Request / درخواست نوازش

در هر Stage تا قبل از اولین PET معتبر، حداکثر **10 Pet Request** کامل و هر بار **10 ثانیه** وجود دارد.

Visual:

```text
چشم‌ها باقی می‌مانند
→ نگاه نرم کمی بالا/داخل

پایین هر دو نمایشگر
→        ♥
→      ( ♥ )
→     (( ♥ ))
→      ( ♥ )
→        ♥
```

قلب Pulse می‌کند و دو موج پرانتزی دو طرف آن مثل هشدار عاطفی «نازم کن» باز/بسته می‌شوند. اولین PET معتبر، Pet Request را فوراً قطع می‌کند، PET Progress را طبق قانون Stage ثبت می‌کند، تمام Pet Requestهای باقی‌مانده همان Stage را لغو می‌کند و PET Reaction واقعی را اجرا می‌کند.

Hunger و Pet Request هیچ‌وقت هم‌زمان Render نمی‌شوند. اگر Retry یا Delay باعث شود هر دو هم‌زمان Due شوند، یکی Slot را می‌گیرد و دیگری Defer می‌شود.

### اولویت بصری Reaction

Reaction واقعی همیشه بالاتر از Care Request و Autonomous است:

```text
PET / FOOD / SLEEP / UNKNOWN / UNLOCK / COMPLETE
→ فقط همان Reaction روی نمایشگر
→ Hunger مخفی
→ ((Heart)) مخفی
→ Look/Wink/Smile/Play متوقف
→ Progress Ring نیز تا پایان Reaction مخفی
```

Blink باقی‌مانده از قبل نیز هنگام شروع Reaction پاک می‌شود؛ فقط Blink عمدی داخل FOOD Reaction اجازه اجرا دارد.

### Sleep Visual Lock

وقتی `R_SLEEP` فعال است و SLEEP tag هنوز حاضر است:

```text
PET             → نمایش داده نمی‌شود
FOOD            → نمایش داده نمی‌شود
Unknown RFID    → نمایش داده نمی‌شود
Hunger          → نمایش داده نمی‌شود
Pet Request     → نمایش داده نمی‌شود
Autonomous      → نمایش داده نمی‌شود
Stage Unlock    → فقط Pending می‌ماند
Completion      → فقط Pending می‌ماند
```

یعنی Sleep دیگر توسط Stage Unlock یا Completion هم Preempt نمی‌شود. بعد از برداشتن SLEEP tag و تمام شدن Wake، رویدادهای System که Pending مانده‌اند به‌ترتیب سرویس می‌شوند.

Serial:
- `h` = Preview ده‌ثانیه‌ای Hunger، بدون Count/Progress
- `r` = Preview ده‌ثانیه‌ای Pet Request، بدون Count/Progress
- `i` = Status؛ علاوه بر Count و Slot، وضعیت `RUNNING / STOPPED` و در صورت Schedule شدن `nextIn=<seconds>` را نشان می‌دهد.

## رفتار PET / نوازش

- خروجی لحظه‌ای حسگر در حالت عادی LOW است و هنگام لمس HIGH می‌شود.
- سطح پایدار پس از ۵۰ میلی‌ثانیه تأیید می‌شود. مبدأ یک ثانیه، اولین نمونهٔ سطح بالای تأییدشده است. فاصلهٔ دو رویداد دست‌کم ۸۰۰ میلی‌ثانیه است. نگه داشتن دست یک رویداد می‌دهد.
- رهاسازی پایدار ۵۰ میلی‌ثانیه‌ای حسگر را دوباره آماده می‌کند. لمس هنگام خواب یا در انتظار خواب امتیازی نمی‌دهد. اگر حسگر در لحظهٔ روشن شدن فعال باشد یا لمس از خواب ادامه داشته باشد، ابتدا دست را بردارید.
- این ماژول جهت حرکت را تشخیص نمی‌دهد. خواندن ورودی به حلقهٔ اصلی وابسته است و زمان ثبت با نرخ نمونه‌برداری تغییر می‌کند.

واکنش چشم در PET:

- نگاه واضح به بالا
- نگاه کمی به داخل
- حالت مهربان‌تر
- Glow نرم
- بازگشت نرم به Idle


## مدیریت واکنش‌ها

Interaction Manager رویدادهای کاربر را هنگام اجرای انیمیشن‌های کوتاه گم نمی‌کند؛ رویدادهای قابل‌صف به‌صورت Pending/Coalesced نگه‌داری می‌شوند تا صفی از انیمیشن‌های قدیمی ساخته نشود.

مدل فعلی اولویت و نمایش:

```text
Persistent Sleep (وقتی فعال است) = Visual Lock مطلق
        ↓ بعد از Wake
Pending System: Completion / Stage Unlock
        ↓
Real user reactions: Food / Pet / Unknown RFID
        ↓
Sleep request
        ↓
Care Request
        ↓
Autonomous Personality
        ↓
Micro Idle
```

وقتی هر Reaction واقعی/System فعال است، فقط همان Reaction روی TFT دیده می‌شود؛ Hunger/Pet Request، Autonomous، Progress Ring و Ambient Blink هم‌زمان Render نمی‌شوند. Blink عمدی داخل FOOD بخشی از خود FOOD Reaction است.

اگر PET یا FOOD هنگام اجرای یک Reaction کوتاه دیگر برسد، رویداد می‌تواند Pending/Coalesced شود و بعد از آزادشدن اولویت مناسب نمایش داده شود. بین Reactionهای کاربر یک handoff کوتاه حدود 240 ms وجود دارد تا Blendهای حالت قبلی، مثل Happy/Surprise/Glow، وارد Reaction بعدی نشوند.

**Sleep استثنای اصلی اولویت بصری است:** وقتی `R_SLEEP` فعال است، Stage Unlock و Completion فقط Pending می‌شوند و حق Preempt کردن Sleep را ندارند. بعد از برداشتن SLEEP TAG و پایان Wake، System eventهای Pending سرویس می‌شوند.

RFID هنگام اجرای PET/FOOD همچنان Poll می‌شود و برای چند ثانیه کور نمی‌شود.

## خواب

SLEEP یک State واقعی است:

```text
SLEEP TAG PRESENT -> ASLEEP
SLEEP TAG REMOVED -> WAKE UP
```

تا زمانی که SLEEP TAG جلوی RC522 باشد، چشم‌ها در خواب می‌مانند.

بعد از حذف کامل Tag، چشم‌ها آرام باز می‌شوند. زمان Auto Blink بعد از Wake دوباره زمان‌بندی می‌شود تا بلافاصله بعد از بازشدن چشم، Blink ناخواسته اجرا نشود.

### Credit خواب و Sleep Request در v0.10.0-rc.8

هر Stage ده دقیقه **Active Demo Time** دارد. زمان‌بندی Credit و Request خواب فقط از همین زمان استفاده می‌کند؛ Schedulerهای Hunger و Pet Request همچنان wall-clock محلی Stage خود را دارند.

```text
00:00 تا 05:59  → SLEEP واقعی و پایدار فعال است، اما +0 Progress
06:00 تا 08:59  → اولین SLEEP واقعی همان Stage دقیقاً +1 Credit می‌گیرد
09:00 تا 09:59  → همان Credit هنوز معتبر است؛ فقط اگر Credit نگرفته باشد Sleep Request نمایش داده می‌شود
```

هر Stage فقط یک `CARE_SLEEP_BIT` مستقل دارد. اگر SLEEP پیش از 06:00 شروع شود و Tag تا عبور از 06:00 باقی بماند، همان خواب فعال بدون نیاز به برداشتن و ارائهٔ دوبارهٔ Tag دقیقاً یک Credit می‌گیرد. SLEEPهای تکراری همیشه حالت خواب/LED طبیعی را دارند، ولی بعد از ثبت Credit همان Stage دیگر Progress اضافه نمی‌کنند.

در دقیقهٔ 09:00، اگر Credit خواب Stage هنوز ثبت نشده باشد، Sleep Request پایدار arm می‌شود: هر دو چشم باز می‌مانند، پلک بالایی حدود 35–55٪ سنگین است، حرکت و نگاه آرام و رو به پایین/مرکز است و Zهای ظریف دیده می‌شوند. این حالت با `R_SLEEP` واقعی فرق دارد و Progress، LED pulse، User Activity یا Resume شدن Active Demo Time ایجاد نمی‌کند.

Reaction کوتاه واقعی می‌تواند Sleep Request را موقتاً بپوشاند؛ اگر Sleep هنوز برآورده نشده باشد، Request بعد از Reaction بازمی‌گردد. ارائهٔ SLEEP Tag در این وضعیت، Request را رفع می‌کند، `R_SLEEP` واقعی را شروع می‌کند و دقیقاً یک Credit می‌دهد.

## اصلاحات حرکت چشم در v0.7.2-rc.8

- Blink عادی مانند Sleep به‌صورت Top-Lid-Dominant رسم می‌شود و دیگر Eye Shape از بالا و پایین به مرکز جمع نمی‌شود.
- Unknown RFID به‌جای Shake سریع و مخالف دو چشم، یک نگاه کنجکاوانه و آرام‌تر دارد.
- حرکت ریز Food در فاز خوردن کندتر شده است تا بیشتر شبیه chewing باشد و کمتر شبیه jitter دیده شود.
- فاصله تغییر Targetهای Idle در Stage 2 و Stage 3 افزایش یافته است تا شخصیت چشم بی‌قرار نشود.
- رنگ Progress Ring هنگام `R_UNLOCK2` و `R_UNLOCK3` از خود Reaction گرفته می‌شود تا Unlock قدیمی با رنگ Stage جدید نمایش داده نشود.
- **رفتار تاریخی rc.8:** در آن نسخه Completion/Stage Unlock می‌توانستند Sleep را قطع کنند. این رفتار دیگر Current Contract نیست؛ در نسخه فعلی Sleep Visual Lock مطلق است و System eventها تا بعد از Wake Pending می‌مانند.

## RFID

دو کارت اول غذا و سومی خواب است. هر کارت را جداگانه نزدیک کنید و بین دو کارت حداقل یک ثانیه فاصله بگذارید. برای بیدار کردن تندو کارت خواب را بردارید. کارت‌های قبلی، در صورت متفاوت بودن شناسه، واکنش کارت ناشناس ایجاد می‌کنند.

```text
FOOD 1 = D6 68 15 AA
FOOD 2 = A6 F1 49 AA
SLEEP  = D3 26 56 09
```

## Pin Map

### نمایشگرها

```text
TFT SCLK  = GPIO4
TFT MOSI  = GPIO5

LEFT DC   = GPIO6
LEFT CS   = GPIO7
LEFT RST  = GPIO15

RIGHT DC  = GPIO18
RIGHT CS  = GPIO16
RIGHT RST = GPIO17
```

### TTP223

خروجی I/O به GPIO8 وصل می‌شود. GPIO9 آزاد است. تغذیه طبق نقشهٔ این نمونه ۳٫۳ ولت و زمین با برد مشترک است. رفتار مورد انتظار ماژول را در عمل با فرمان `t` تأیید کنید. برنامه از ورودی با مقاومت پایین‌کش داخلی استفاده می‌کند و در نبود حسگر متوقف نمی‌شود.

### RC522

```text
SCK  = GPIO10
MISO = GPIO11
MOSI = GPIO12
SS   = GPIO13
RST  = GPIO14
```

### LED

```text
PWM = GPIO21
```

> در سخت‌افزار فعلی از LED کم‌مصرف استفاده می‌شود. اتصال ساده است: `GPIO21 → مقاومت سری مناسب → LED → GND`. مقدار مقاومت باید طوری انتخاب شود که جریان LED و GPIO در محدوده امن باقی بماند.

## کتابخانه‌های مورد نیاز

- Adafruit GFX Library
- Adafruit GC9A01A
- Adafruit BusIO
- MFRC522
- Preferences
- SPI

## ساخت و آپلود

راهنمای نصب در ابتدای این فایل آمده است. ZIP کامل شامل همهٔ کدهای مجاور فایل اصلی است. در صورت استفاده از مخزن اصلی، مسیر ابزار بسته‌بندی `scripts/prepare_sketch.py` است.

## Serial Monitor

Baud Rate:

```text
115200
```

دستورهای تست فعلی:

```text
p = شبیه‌سازی PET
1 = شبیه‌سازی FOOD 1
2 = شبیه‌سازی FOOD 2
s = شبیه‌سازی حضور/حذف SLEEP TAG
u = RFID ناشناس

l = Preview/اجرای Autonomous LOOK
w = Preview/اجرای Autonomous WINK
e = Preview/اجرای Autonomous EYE SMILE
g = Preview/اجرای Autonomous PLAY INVITE

h = Preview ده‌ثانیه‌ای Hunger Drumstick، بدون Stage Count/Progress
r = Preview ده‌ثانیه‌ای Pet Request ((HEART))، بدون Stage Count/Progress

b = Blink؛ هنگام Reaction واقعی یا Sleep Request Block می‌شود
i = نمایش وضعیت Demo و Care Scheduler/nextIn، شامل زمان Active محلی Stage و وضعیت Sleep
t = وضعیت ورودی GPIO8، سطح پایدار، مدت لمس، نیاز به رهاسازی و وضعیت خواب

D = پاک کردن Progress و زمان Demo از NVS
? = Help
```

اگر بدون لمس سطح HIGH و هنگام لمس LOW است، ابتدا حالت خروجی سنسور را بررسی کنید. اگر پس از رهاسازی همچنان HIGH است، حالت قفل‌شوندهٔ ماژول را بررسی کنید.

## Active Demo Time

زمان Demo فقط هنگام روشن بودن دستگاه و فعال بودن Demo Clock محاسبه می‌شود.

اگر برای مدت مشخصی هیچ Interaction وجود نداشته باشد، Demo Clock Pause می‌شود.

خاموش بودن دستگاه جزو 30 دقیقه Demo حساب نمی‌شود.

برای Sleep، آستانه‌های 06:00 و 09:00 نیز فقط با همین Active Demo Time محلی Stage سنجیده می‌شوند؛ `millis()` دیواری و Pauseهای بدون تعامل نباید آن‌ها را جلو ببرند.

## حافظه

برای ذخیره وضعیت از Preferences / NVS داخلی ESP32 استفاده می‌شود.

قالب داخلی نسخهٔ ۵ است. در صورت وجود شمارهٔ نسخهٔ ناسازگار و غیرصفر در فضای اصلی، برنامه از فضای جداگانهٔ `tandoTTPv5` استفاده می‌کند.

موارد مهم ذخیره‌شده:

- Active Demo Time (`elapsed`)
- Current Stage (`stage`)
- Progress Credits (`credits`)
- Care Mask **Stage جاری** (`mask`)
- Demo Started Flag (`started`)
- Completion Flag (`done`)
- Hunger Request Stage / completed Count (`hStage` / `hCount`)
- Pet Request Stage / completed Count (`pStage` / `pCount`)

موارد Runtime-only مثل `nextHungerRequestAt`، `nextPetRequestAt`، Care wall-clock anchor، `sleepRequestPending` و Promptهای فعال در NVS ذخیره نمی‌شوند. بعد از Reboot، Active Demo Clock تا Interaction بعدی Pause می‌ماند؛ Care Scheduler anchor نیز برای Session جدید از نو ساخته می‌شود. Sleep Request در صورت رسیدن Active Demo Time به 09:00 و نبود Credit خواب، دوباره از state ذخیره‌شده arm می‌شود.

## کانال‌های انتشار

پروژه از دو کانال انتشار استفاده می‌کند:

```text
Stable      -> main    -> vX.Y.Z
Pre-release -> develop -> vX.Y.Z-rc.N
```

هر تغییر نهایی‌شده برای انتشار باید هم‌زمان شماره نسخه جدید، `VERSION`، `CHANGELOG.md` و شماره نسخه داخل Firmware را به‌روزرسانی کند.

Push نسخه‌دار روی `develop` یک GitHub Pre-release با ZIP کامل Sketch می‌سازد. Push نسخهٔ Stable با قالب `X.Y.Z` روی `main` یک Release پایدار می‌سازد. Tag و Release منتشرشده هرگز بازنویسی نمی‌شوند.

تا پایان رفع ایرادهای شناخته‌شده، `main` می‌تواند نسخهٔ RC منتشرشده از `develop` را نیز نگه دارد. برای RC معتبر روی `main`، تطابق نسخهٔ Firmware و `VERSION` بررسی می‌شود و سپس workflow با پیام روشن و نتیجهٔ موفق، بررسی تگ جدید و تمام عملیات انتشار را Skip می‌کند. این انتقال Stable جدیدی نمی‌سازد و RC موجود را هم دوباره منتشر نمی‌کند.

پس از رفع چهار ایراد و تأیید تست‌ها، نسخهٔ `X.Y.Z` با مستندات همگام به `main` منتقل می‌شود تا انتشار Stable انجام شود.

## روند توسعه


از این مخزن به‌عنوان مرجع اصلی Firmware استفاده می‌کنیم. برای توسعه عادی، `develop` مرجع Current Pre-release است. `main` مقصد انتشار Stable است و طبق سیاست موقت بالا می‌تواند تا زمان آماده‌شدن Stable، RC را نیز نگه دارد.

در تغییرهای بعدی:

1. آخرین `develop` برای توسعه عادی مبنا است، مگر اینکه Stable promotion یا repository repair صریحاً درخواست شود.
2. تغییرها روی Branch مناسب و با حفظ رفتارهای نامرتبط اعمال می‌شوند.
3. نسخه جدید و CHANGELOG مطابق Release policy به‌روزرسانی می‌شوند.
4. تغییرهای سخت‌افزاری، Pin Map، UID، PET/Sleep/Timing و Serial commands در همین README نیز همگام می‌شوند.
