# Прошивка rev 1.2 — план реализации

> **Для исполнителя-агента:** обязательный навык — superpowers:subagent-driven-development
> (рекомендуется) или superpowers:executing-plans; задачи выполняются по порядку, шаги — чекбоксы.

**Цель:** новая прошивка под плату rev 1.2: питание LED и сон, свой драйвер ADXL345,
эффекты «жидкость» и «песок», мерцание при падении, перенос старых эффектов.

**Архитектура:** чистая логика (геометрия, жидкость, песок, политики питания/падения,
математика АЦП, поиск OSCCAL) — в библиотеке `firmware/lib/cubecore`, без Arduino и FastLED,
покрыта юнит-тестами на хосте. Работа с железом и FastLED — в `firmware/src`.

**Стек:** PlatformIO, atmelavr 5.0.0 (MiniCore), Arduino, FastLED 3.6.0, Wire, EEPROM; Unity (env:native).

**Дизайн:** `docs/2026-11-30-firmware-rev1.2-design.md` — читать вместе с планом.

## Глобальные ограничения

- Только rev 1.2. Никаких `#if` под rev 1.1.
- `lib_deps` env:rev12 — только `fastled/FastLED@3.6.0`. GyverPower и SparkFun ADXL345 удаляются.
- `f_cpu = 8000000L`, внутренний RC, без загрузчика, BOD 2,7 В, `eesave = yes`.
- `lib/cubecore` не включает `Arduino.h`, `FastLED.h`, `avr/*` (кроме через `cube_pgm.h`); C++11.
- В горячем цикле нет float. Время — `uint32_t` миллисекунды, сравнения только через `now - t >= d`.
- Сборка env:rev12: RAM ≤ 75 % (≤ 1536 Б).
- Комментарии и debug-строки — на русском; doc-комментарий начинается с имени и заканчивается точкой.
- Отладочный вывод — только под `CUBE_DEBUG` (макрос `DBG(...)`), Serial 9600.
- Команды: `PIO=~/.platformio/penv/bin/pio`, рабочая папка `firmware/`.

## Фокус ревью

1. **Защёлкнутое прерывание ADXL345 перед сном** — если INT1 уже высокий, фронта не будет и кубик
   не проснётся никогда. Перед `sleep_cpu()` прочитать INT_SOURCE и убедиться, что PD2 = LOW,
   иначе не засыпать (Задача 6, проверка на стенде).
2. **Нулевой или вырожденный вектор g** (падение, датчик не ответил, первый кадр) — жидкость и песок
   не делят на ноль и ведут себя как при `up = (0,0,256)` (тесты в Задачах 2, 3).
3. **Мусор в EEPROM** (новая плата: 0xFF; номер эффекта ≥ числа эффектов) — эффект 0,
   OSCCAL не применяется (тест `validEffect` в Задаче 4).
4. **Переполнение `millis()`** через 49 суток — политики работают при времени около 0xFFFFFFFF
   (тесты в Задаче 4).
5. **Висящий в воздухе RX при включении без адаптера** — не должен запускать калибровку OSCCAL
   (подтяжка PD0 + проверка правдоподобия; проверка на стенде в Задаче 7).

---

## Структура файлов

```
firmware/
  platformio.ini
  lib/cubecore/src/
    cube_pgm.h        PROGMEM/pgm_read_* для AVR и хоста
    vec3.h            struct Vec3 { int16_t x, y, z; }
    rng.h             xorshift16
    geometry.h/.cpp   индексы, 3D-координаты, соседи
    liquid.h/.cpp     Slosh (пружина) + liquidFill
    sand.h/.cpp       клеточный автомат песка
    policy.h/.cpp     PowerPolicy, FallTracker, DeferredSave, validEffect
    adc_math.h/.cpp   avccMillivolts, vbatMillivolts
    osccal_search.h/.cpp
  test/test_geometry/test_main.cpp
  test/test_liquid/test_main.cpp
  test/test_sand/test_main.cpp
  test/test_policy/test_main.cpp
  src/board.h         выводы, константы платы
  src/debug.h         DBG(...)
  src/power.h/.cpp    LED_EN, сон, АЦП
  src/settings.h/.cpp EEPROM
  src/adxl345.h/.cpp  драйвер
  src/motion.h/.cpp   события + вектор g
  src/osccal.h/.cpp   калибровка по UART
  src/fx/effects.h/.cpp     реестр + старые эффекты
  src/fx/tilt.cpp           жидкость и песок → CRGB
  src/fx/overlay.h/.cpp     мерцание при падении, индикация батареи/ошибки
  src/main.cpp
  tools/calibrate.py
```

Удаляются: `src/CubeFx.*`, `src/const.h`, `include/README`, `lib/README`, `test/README` (заменяются реальным содержимым).

---

### Задача 1: Каркас cubecore, env:native, геометрия

**Файлы:**
- Изменить: `firmware/platformio.ini` — добавить `[platformio] default_envs = ATmega328P` и `[env:native]`
  (старый env пока не трогаем, его меняет Задача 5)
- Создать: `lib/cubecore/src/{cube_pgm.h, vec3.h, rng.h, geometry.h, geometry.cpp}`
- Тест: `test/test_geometry/test_main.cpp`

**Интерфейсы (производит):**
```cpp
namespace cube {
const uint8_t kFaces = 6, kSide = 3, kLeds = 54;
struct Vec3 { int16_t x, y, z; };                         // vec3.h
struct Rng { uint16_t s; uint8_t next(); uint8_t below(uint8_t n); };  // rng.h, xorshift16, s != 0
uint8_t ledIndex(uint8_t face, uint8_t x, uint8_t y);    // по kMatrix
class Geometry {
public:
  void init();                                  // считает координаты и соседей в ОЗУ
  Vec3 pos(uint8_t led) const;                  // компоненты в {-3,-2,0,2,3}
  const uint8_t* neighbors(uint8_t led) const;  // ровно 4 индекса
  uint8_t face(uint8_t led) const;              // led / 9
  Vec3 normal(uint8_t face) const;              // ±1 по одной оси
};
}
```

`env:native`: `platform = native`, `test_framework = unity`, `build_flags = -std=c++11 -Wall -Wextra`.

Таблицы в PROGMEM:
- `kMatrix[6][3][3]` — копия `_matrix` из `src/CubeFx.h` (`[face][y][x]`).
- `kFaceAxes[6]` — нормаль `n`, ось столбцов `a` (x растёт), ось строк `b` (y растёт); снаружи грани
  `a × b = −n`. Начальное предположение по развёртке в шапке `src/main.cpp`:

| грань | LED | n | a | b |
|---|---|---|---|---|
| 0 | 0–8 | −Z | −Y | +X |
| 1 | 9–17 | +X | −Y | +Z |
| 2 | 18–26 | −Y | −X | +Z |
| 3 | 27–35 | −X | +Y | +Z |
| 4 | 36–44 | +Y | +X | +Z |
| 5 | 45–53 | +Z | +X | −Y |

Координата: `p = 3n + (2x − 2)·a + (2y − 2)·b`. Соседи: `|p_i − p_j|² ≤ 4`, `i ≠ j`.

- [ ] **Шаг 1: Написать тесты** `test/test_geometry/test_main.cpp`:
  - `test_led_index_is_bijection` — по всем `(f,x,y)` каждый индекс 0..53 встречается ровно раз;
    `ledIndex(1,0,0) == 11`, `ledIndex(5,0,0) == 53`, `ledIndex(5,2,2) == 45`.
  - `test_positions_unique_and_on_surface` — 54 разные точки; ровно одна компонента = ±3, остальные ∈ {−2,0,2}.
  - `test_face_center_is_3n` — `pos(ledIndex(f,1,1)) == 3·normal(f)` для всех граней.
  - `test_four_symmetric_neighbors` — у каждого LED ровно 4 соседа; `j ∈ nb(i) ⇔ i ∈ nb(j)`.
  - `test_net_edges` — фиксирует развёртку: для y=0..2 `ledIndex(f,0,y) ∈ nb(ledIndex(f−1,2,y))` при f=2..4
    и `ledIndex(1,0,y) ∈ nb(ledIndex(4,2,y))`; для x=0..2 `ledIndex(1,x,0) ∈ nb(ledIndex(0,x,2))`
    и `ledIndex(5,x,0) ∈ nb(ledIndex(4,x,2))`.
  - `test_rng_below_in_range` — 1000 вызовов `below(7)` в [0,7), встречаются все 7 значений.
- [ ] **Шаг 2:** `$PIO test -e native -f test_geometry` → FAIL (нет `geometry.h`).
- [ ] **Шаг 3:** реализовать файлы из «Интерфейсов». `cube_pgm.h`: на `__AVR__` — `<avr/pgmspace.h>`,
  иначе `#define PROGMEM` и `pgm_read_byte(p) (*(const uint8_t*)(p))`.
- [ ] **Шаг 4:** `$PIO test -e native -f test_geometry` → PASS. Если `test_net_edges` падает при
  верных таблицах — значит, предположение не согласовано с развёрткой: исправлять `kFaceAxes`, не тест.
- [ ] **Шаг 5:** коммит `Прошивка: cubecore — геометрия кубика и тесты на хосте`.

---

### Задача 2: Жидкость

**Файлы:** создать `lib/cubecore/src/liquid.{h,cpp}`; тест `test/test_liquid/test_main.cpp`.

**Интерфейсы:** потребляет `Geometry`, `Vec3`. Производит:
```cpp
namespace cube {
class Slosh {                 // пружина + демпфер, один шаг = один кадр 20 мс
public:
  void reset(Vec3 up);
  void step(Vec3 target);
  Vec3 value() const;
};
// fill[i]: 255 — глубоко в жидкости, 0 — сухо, 128 — на поверхности.
void liquidFill(const Geometry& g, Vec3 up, uint8_t fill[kLeds]);
}
```

Алгоритм `liquidFill`:
1. `up` нормировать к длине 256 (целочисленный `isqrt` от `uint32_t`); если длина < 16 — взять `(0,0,256)`.
2. `h[i] = dot(pos(i), up)` — считать в int32, хранить в int16 (|pos| ≤ √17, поэтому |h| ≤ 1056).
3. Уровень `L` = среднее 27-го и 28-го по возрастанию `h` (сортировка вставками копии, 54 элемента).
4. `fill[i] = clamp(128 + (L − h[i]) / 2, 0, 255)` — край шириной в один шаг пикселя.

`Slosh`: фиксированная точка Q8 в int32, недодемпфированная (коэффициенты — на усмотрение исполнителя).

- [ ] **Шаг 1: тесты:**
  - `test_flat_up_z` — `up=(0,0,256)`: `pos.z ≤ −2 → 255`, `pos.z == 0 → 128`, `pos.z ≥ 2 → 0`.
  - `test_up_x` — `up=(256,0,0)`: `pos.x ≤ −2 → 255`, `pos.x ≥ 2 → 0`.
  - `test_half_volume` — для 20 векторов из `Rng{0xACE1}` (компоненты в [−200,200], длина ≥ 64):
    `count(fill > 128) ≤ 27` и `count(fill ≥ 128) ≥ 27`.
  - `test_zero_up_is_safe` — `up=(0,0,0)` и `(3,−2,1)` дают тот же результат, что `(0,0,256)`.
  - `test_unnormalized_up` — `(0,0,64)` и `(0,0,1000)` дают тот же результат, что `(0,0,256)`.
  - `test_slosh_converges` — `reset({0,0,256})`, 150 × `step({256,0,0})`: каждая компонента `value()` в пределах ±8 от цели.
  - `test_slosh_overshoots` — в том же прогоне хотя бы один шаг с `value().x > 256`.
- [ ] **Шаг 2:** `$PIO test -e native -f test_liquid` → FAIL.
- [ ] **Шаг 3:** реализовать.
- [ ] **Шаг 4:** `$PIO test -e native -f test_liquid` → PASS.
- [ ] **Шаг 5:** коммит `Прошивка: cubecore — жидкость с инерцией поверхности`.

---

### Задача 3: Песок

**Файлы:** создать `lib/cubecore/src/sand.{h,cpp}`; тест `test/test_sand/test_main.cpp`.

**Интерфейсы:** потребляет `Geometry`, `Vec3`, `Rng`. Производит:
```cpp
namespace cube {
const uint8_t kSandGrains = 18;
const int16_t kSandMinDrop = 64;   // мин. перепад h (при |up| = 256) для перехода к соседу
class Sand {
public:
  void init(Rng& rng);                                   // 18 песчинок в случайных ячейках, цвета 1..18
  bool step(const Geometry& g, Vec3 up, Rng& rng);       // true, если хоть одна сдвинулась
  uint8_t cell(uint8_t led) const;                       // 0 — пусто, иначе id цвета
  void clear();                                          // для тестов
  void place(uint8_t led, uint8_t id);                   // для тестов
};
}
```

Шаг: нормировать `up` как в `liquidFill` (вынести `normalizeUp(Vec3)` в `liquid.h` и переиспользовать),
посчитать `h[]`, обойти ячейки в случайном порядке (Фишер–Йейтс по 54 индексам). Для песчинки в `c`:
1. **Падение:** пустые соседи `n` с `h[n] ≤ h[c] − kSandMinDrop`; из них — с минимальным `h`, равные — случайно.
2. **Сползание** (если падать некуда): поиск в ширину от `c` только по пустым ячейкам с
   `h[c] − kSandMinDrop < h ≤ h[c]` («ровное плато»). Если с плато достижима пустая ячейка ниже
   `h[c] − kSandMinDrop`, песчинка делает один шаг по кратчайшему пути к ближайшей такой ячейке.
   Иначе остаётся на месте.

Без сползания песчинка в центре верхней грани (все 4 соседа на той же высоте) и столбики на боковых
гранях застревали бы навсегда. Двигаться только к реально более низкой ячейке нужно, чтобы осевший
песок не бегал по ровной поверхности. Если тесты оседания не проходят из-за тупиков при 18 песчинках,
допустимо уменьшить `kSandGrains` до 15 (решение записать в коммит).

- [ ] **Шаг 1: тесты:**
  - `test_init_places_18` — после `init` ровно 18 непустых ячеек, id 1..18 по разу.
  - `test_grains_conserved` — 1000 шагов со случайным `up` из `Rng`: множество id не меняется.
  - `test_settles` — для seed 1..20, `up=(0,0,256)`: не позже 50 шагов `step` возвращает false и затем 10 шагов подряд false.
  - `test_settled_no_top_face` — для seed 1..20 после оседания при `up=(0,0,256)` нет песчинок с `pos.z ≥ 2`.
    Если падает — чинить правило сползания, а не ослаблять тест.
  - `test_top_center_slides` — одна песчинка вручную в центре верхней грани (тестовый `place(led, id)`
    добавить в `Sand`), `up=(0,0,256)`: через 20 шагов её `pos.z ≤ −2`.
  - `test_small_tilt_no_jitter` — осевший при `(0,0,256)`, затем `step` с `(6,0,256)` → false.
  - `test_big_tilt_moves` — осевший при `(0,0,256)`, затем `step` с `(256,0,0)` → true.
  - `test_zero_up_is_safe` — `step` с `(0,0,0)` не падает, песчинки сохраняются.
- [ ] **Шаг 2:** `$PIO test -e native -f test_sand` → FAIL.
- [ ] **Шаг 3:** реализовать.
- [ ] **Шаг 4:** `$PIO test -e native` (все тесты) → PASS.
- [ ] **Шаг 5:** коммит `Прошивка: cubecore — песок`.

---

### Задача 4: Политики питания и падения, математика АЦП, поиск OSCCAL

**Файлы:** создать `lib/cubecore/src/{policy,adc_math,osccal_search}.{h,cpp}`; тест `test/test_policy/test_main.cpp`.

**Интерфейсы (производит):**
```cpp
namespace cube {
enum class PowerState : uint8_t { Active, FadingOut, LowBattery, Sleep };
class PowerPolicy {
public:
  static const uint16_t kFadeInMs = 1000, kFadeOutMs = 1500, kLowFlashMs = 1500, kLowMv = 3300;
  void onWake(uint32_t now);                     // → Active, яркость растёт от 0
  void onInactivity(uint32_t now);               // Active → FadingOut
  void onActivity(uint32_t now);                 // FadingOut → Active, рост от текущей яркости
  void onBatterySample(uint16_t mv, uint32_t now); // 3 подряд < kLowMv → LowBattery
  void tick(uint32_t now);                       // FadingOut/LowBattery по истечении → Sleep
  PowerState state() const;
  uint8_t brightnessScale(uint32_t now) const;   // 0..255, линейно
  bool lowFlashOn(uint32_t now) const;           // 3 вспышки: 250 мс вкл / 250 мс выкл
};
class FallTracker {
public:
  static const uint16_t kOverlayMs = 1500, kTapBlockMs = 500, kInFallMs = 200;
  void onFreeFall(uint32_t now);
  bool overlayActive(uint32_t now) const;
  bool tapAllowed(uint32_t now) const;
  bool inFall(uint32_t now) const;               // g не обновлять
};
class DeferredSave {                             // запись номера эффекта не чаще раза в 5 с
public:
  static const uint16_t kDelayMs = 5000;
  void request(uint8_t value, uint32_t now);
  bool due(uint32_t now, uint8_t& value);        // true один раз, через kDelayMs после последнего request
};
uint8_t validEffect(uint8_t stored, uint8_t count);   // stored < count ? stored : 0
uint16_t avccMillivolts(uint16_t adcBandgap);         // 1100 * 1023 / adc; adc == 0 → 0
uint16_t vbatMillivolts(uint16_t adc6, uint16_t avccMv); // adc6 * avccMv * 2 / 1023, uint32
uint8_t searchOsccal(uint8_t lo, uint8_t hi, uint16_t target, uint16_t (*measure)(uint8_t));
}
```
`searchOsccal`: `measure` монотонно растёт; двоичный поиск первого `o` с `measure(o) ≥ target`,
затем выбор между `o−1` и `o` по меньшему отклонению; при недостижимой цели — граница.

- [ ] **Шаг 1: тесты** (все времена дополнительно прогнать со сдвигом `base = 0xFFFFFF00`, чтобы проверить переполнение):
  - `test_fade_in` — `onWake(base)`: scale(base)=0, scale(base+500) ∈ [118,138], scale(base+1000)=255.
  - `test_fade_out_to_sleep` — после фейда `onInactivity(t)`: FadingOut, scale(t+750) ∈ [118,138]; `tick(t+1500)` → Sleep.
  - `test_activity_cancels_fade` — `onInactivity(t)`, `onActivity(t+750)`: Active, scale(t+750) ∈ [118,138],
    scale(t+1250) > scale(t+750), scale(t+1750) = 255.
  - `test_low_battery_needs_3` — 3300 не считается низким; 3299, 3299, 3400, 3299, 3299 → Active; ещё 3299 → LowBattery.
  - `test_low_flash_then_sleep` — LowBattery с момента t: `lowFlashOn` true в t+0, false в t+300, true в t+500;
    `tick(t+1500)` → Sleep.
  - `test_fall_overlay_and_tap_block` — без падений: overlay false, tapAllowed true (в т.ч. при now=0).
    `onFreeFall(1000)`: overlay(2499) true, overlay(2500) false; tapAllowed(1499) false, (1500) true;
    inFall(1199) true, (1200) false.
  - `test_deferred_save` — request(3,1000): due(5999) false; due(6000) true, value=3; затем false.
    request(4,1000), request(5,3000): due(7999) false, due(8000) → 5.
  - `test_valid_effect` — (0,17)→0, (16,17)→16, (17,17)→0, (255,17)→0.
  - `test_adc_math` — avcc(341)=3300; avcc(0)=0; vbat(636,3300)=4103; vbat(1023,3300)=6600.
  - `test_osccal_search` — measure(o)=5000+30·o, target 6667 → 56; target 1000 → lo; target 60000 → hi.
- [ ] **Шаг 2:** `$PIO test -e native -f test_policy` → FAIL.
- [ ] **Шаг 3:** реализовать.
- [ ] **Шаг 4:** `$PIO test -e native` → PASS.
- [ ] **Шаг 5:** коммит `Прошивка: cubecore — политики питания, падения, АЦП и OSCCAL`.

---

### Задача 5: Платформа rev 1.2 — сборка, выводы, питание LED, настройки

**Файлы:**
- Изменить: `firmware/platformio.ini` — заменить старый env на:
  ```ini
  [platformio]
  default_envs = rev12

  [env:rev12]
  platform = atmelavr@5.0.0
  board = ATmega328P
  framework = arduino
  board_build.f_cpu = 8000000L
  board_hardware.oscillator = internal
  board_hardware.uart = no_bootloader
  board_hardware.bod = 2.7v
  board_hardware.eesave = yes
  ; программатор ISP (J12): поменять под свой
  upload_protocol = usbasp
  upload_flags = -Pusb
  monitor_speed = 9600
  build_flags = -Wall -Wextra
  lib_deps = fastled/FastLED@3.6.0

  [env:rev12_debug]
  extends = env:rev12
  build_flags = ${env:rev12.build_flags} -D CUBE_DEBUG
  ```
- Удалить: `src/CubeFx.h`, `src/CubeFx.cpp`, `src/const.h`, `include/README`, `lib/README`, `test/README`.
- Создать: `src/board.h`, `src/debug.h`, `src/power.{h,cpp}`, `src/settings.{h,cpp}`; заменить `src/main.cpp`.

**Интерфейсы:**
```cpp
// board.h
const uint8_t PIN_LED_EN = PIN_PD4, PIN_DIN = PIN_PB1, PIN_ADXL_INT = PIN_PD2;
const uint8_t ADC_VBAT_CH = 6;
const uint8_t LED_BRIGHTNESS = 30;         // как в rev 1.1
const uint16_t LED_MAX_MA = 500;           // LED питаются от VCC ≈ 4,2 В
// power.h
namespace power {
void ledsOn();                  // LED_EN HIGH, пауза 1 мс
void ledsOff();                 // PIN_DIN LOW, затем LED_EN LOW
uint16_t readVbatMv();          // 8 замеров ADC6 + bandgap через cube::vbatMillivolts/avccMillivolts
bool sleepUntilMotion();        // false — не уснул (INT1 уже высокий); подробности — Задача 6
}
// settings.h
namespace settings {
void begin();                   // магия, применение OSCCAL
uint8_t effect(uint8_t count);  // cube::validEffect
void saveEffect(uint8_t e);     // EEPROM.update
void saveOsccal(uint8_t v);
}
```
EEPROM: адрес 0 — магия `0xC2` (при несовпадении записать магию и эффект 0), 1 — OSCCAL (`0xFF` — нет), 2 — эффект.
`settings::begin()` применяет OSCCAL **до** `Serial.begin` и FastLED.

`main.cpp` на этом шаге — временный: `settings::begin()`, `power::ledsOn()`, FastLED (WS2812B, GRB, PIN_DIN),
все LED тускло-белые, в debug — Vbat раз в секунду. Заменяется в Задаче 9.

- [ ] **Шаг 1:** изменения выше.
- [ ] **Шаг 2:** `$PIO run -e rev12` и `$PIO run -e rev12_debug` → SUCCESS, предупреждений из `src/` нет;
  `$PIO test -e native` → PASS (каркас не сломан).
- [ ] **Шаг 3:** `grep -rn "GyverPower\|SparkFun" firmware/platformio.ini firmware/src` → пусто.
- [ ] **Шаг 4:** коммит `Прошивка: платформа rev 1.2 — 8 МГц RC, ISP, LED_EN, настройки в EEPROM`.

---

### Задача 6: Драйвер ADXL345, события движения, сон

**Файлы:** создать `src/adxl345.{h,cpp}`, `src/motion.{h,cpp}`; изменить `src/power.cpp` (`sleepUntilMotion`).

**Интерфейсы:**
```cpp
// adxl345.h — только регистры, без политики
namespace adxl {
bool begin();                         // Wire.begin, setWireTimeout(3000, true), DEVID == 0xE5
void write(uint8_t reg, uint8_t v);
uint8_t read(uint8_t reg);
bool readXYZ(cube::Vec3& out);        // DATAX0..DATAZ1 одной транзакцией
}
// motion.h
namespace motion {
enum Event : uint8_t { None = 0, DoubleTap = 1, FreeFall = 2, Activity = 4, Inactivity = 8 };
bool begin();                         // конфигурация активного режима; false — датчика нет
void configureActive();
void configureSleep();                // перед сном
uint8_t poll();                       // если PD2 HIGH — читает INT_SOURCE, возвращает маску Event
bool readUp(cube::Vec3& up);          // сырой g, 1 g ≈ 256
bool intLineHigh();
}
```
Регистры (активный режим): DATA_FORMAT `0x08` (FULL_RES, ±2 g, INT активный высокий);
BW_RATE `0x0A` (100 Гц); THRESH_TAP 50, DUR 15, LATENT 80, WINDOW 200, TAP_AXES `0x01` (Z — как в rev 1.1);
THRESH_ACT 4, THRESH_INACT 3, TIME_INACT 20, ACT_INACT_CTL `0xFF`; THRESH_FF 6, TIME_FF 20;
INT_MAP `0x00`; INT_ENABLE = DOUBLE_TAP | FREE_FALL | ACTIVITY | INACTIVITY; POWER_CTL `0x08`.
Сон: BW_RATE `0x17` (low power, 12,5 Гц), INT_ENABLE = ACTIVITY.

`power::sleepUntilMotion()`: `motion::configureSleep()`, чтение INT_SOURCE, `ledsOff()`, ADC выкл (`ADCSRA = 0`,
`power_adc_disable`), PCINT18 (PD2) разрешён; `cli()`; если `motion::intLineHigh()` — `sei()`, вернуть false;
иначе `set_sleep_mode(SLEEP_MODE_PWR_DOWN)`, `sleep_enable()`, `sleep_bod_disable()`, `sei()`, `sleep_cpu()`.
После пробуждения: восстановить ADC, `motion::configureActive()`, вернуть true. `EMPTY_INTERRUPT(PCINT2_vect)`.

- [ ] **Шаг 1:** реализовать; во временном `main.cpp` в debug печатать события `poll()` и `readUp()` раз в 200 мс,
  по `Inactivity` — `sleepUntilMotion()`.
- [ ] **Шаг 2:** `$PIO run -e rev12` и `-e rev12_debug` → SUCCESS.
- [ ] **Шаг 3 (стенд, когда есть плата):** лежит 20 с → засыпает; поднять → просыпается; двойной стук,
  падение с 30 см на подушку — печатаются; ток во сне ≤ 150 мкА в разрыв АКБ;
  отсоединить SDA во время работы → не зависает (таймаут Wire).
- [ ] **Шаг 4:** коммит `Прошивка: свой драйвер ADXL345, события по INT1, сон power-down`.

---

### Задача 7: Калибровка OSCCAL

**Файлы:** создать `src/osccal.{h,cpp}`, `tools/calibrate.py`.

**Интерфейсы:**
```cpp
namespace osccal {
// Вызывать первым в setup(), до Serial. Если за 2 с на PD0 пришёл поток 0x55 9600 бод —
// калибрует, сохраняет через settings::saveOsccal, отвечает "OSCCAL=<n>\n" и возвращает true.
bool runIfRequested();
}
```
Измерение: PD0 как вход с подтяжкой; Timer1 без делителя; при запрещённых прерываниях опросом
ловить 5 спадов подряд и мерить 4 периода = 8 бит. Цель `8000000 * 8 / 9600 = 6667` тактов.
Режим запускается, только если 3 измерения подряд в пределах ±15 % от цели (защита от наводок
на висящем RX). Поиск — `cube::searchOsccal(0, 127, 6667, measure)`, где `measure` выставляет OSCCAL,
ждёт 1 мс и мерит.

`tools/calibrate.py <порт>`: pyserial, 9600 8N1; открытие порта сбрасывает МК через DTR; 3 с слать `0x55`,
затем читать строку `OSCCAL=` (таймаут 3 с), печатать результат; код выхода 1, если ответа нет.

- [ ] **Шаг 1:** реализовать; подключить `osccal::runIfRequested()` первым в `setup()` временного `main.cpp`.
- [ ] **Шаг 2:** `$PIO run -e rev12` → SUCCESS; `python3 -m py_compile tools/calibrate.py` → без ошибок.
- [ ] **Шаг 3 (стенд):** `python3 tools/calibrate.py /dev/cu.usbserial-*` → `OSCCAL=<n>`;
  перезапуск без адаптера → старт эффектов не позже 2,1 с, калибровка не запускается;
  после калибровки debug-вывод на 9600 читается без мусора.
- [ ] **Шаг 4:** коммит `Прошивка: калибровка OSCCAL по UART`.

---

### Задача 8: Эффекты

**Файлы:** создать `src/fx/effects.{h,cpp}`, `src/fx/tilt.cpp`, `src/fx/overlay.{h,cpp}`.

**Интерфейсы:**
```cpp
namespace fx {
struct Frame {
  CRGB* leds;                     // 54
  const cube::Geometry* geo;
  cube::Vec3 up;                  // сглаженный вектор «вверх»
  uint32_t now;
  cube::Rng* rng;
};
uint8_t count();
void select(uint8_t id);          // сброс состояния эффекта
uint8_t current();
uint16_t intervalMs();            // период кадра текущего эффекта
void render(Frame& f);
// overlay.h
void drawFallSparkle(Frame& f);           // поверх: случайные белые вспышки, затухание
void drawLowBattery(Frame& f, bool on);   // всё красное / чёрное
void drawSensorError(Frame& f, bool on);  // 2 красные вспышки — вызывает main
}
```
Список (номер = id):
0 жидкость, 1 песок,
2 rainbow, 3 rainbowVertical, 4 rainbowDiagonal, 5 axelColor (цвет по грани),
6 lineHorizontal, 7 sparkles, 8 colorRoutine,
9 rainbowNoise, 10 rainbowStripeNoise, 11 zebraNoise, 12 forestNoise, 13 oceanNoise,
14 plasmaNoise, 15 cloudNoise, 16 lavaNoise.
Под `CUBE_ORIENT_TEST` список из одного эффекта «ориентация».

Правила переноса старых эффектов (источник — удалённый `CubeFx.cpp`, `git show HEAD~5:firmware/src/CubeFx.cpp`):
- адресация только `cube::ledIndex(face, x, y)`; никаких `n * SEGMENTS`;
- шумовые 9–16: `inoise8` от `x0 + pos.x·scale, y0 + pos.y·scale, z0 + pos.z·scale` для каждого LED; без `_effectNoise`;
- `rainbowVertical`: грани 1–4 — столбцы по оттенку как было; грани 0 и 5 — цвет каждого пикселя
  берётся с ближайшего пикселя боковой грани (центр — среднее по граням), а не одним цветом;
- `rainbowDiagonal`: `w = (WIDTH − 1) − j`;
- `sparkles`: вместо полной перерисовки — каждый кадр `fadeToBlackBy(70)` всем и 3 новые случайные вспышки;
- `lineHorizontal`: направление — поле состояния, сбрасывается в `select`;
- `snow` не переносится — он стал `drawFallSparkle`.

Жидкость (`tilt.cpp`): `cube::Slosh` шаг на кадр от `f.up`, `liquidFill`; цвет `CHSV(hue + (255 − fill)/4, 255, fill)`,
`hue` медленно плывёт; кадр 20 мс. Песок: `Sand::step` раз в 50 мс, цвет песчинки `CHSV(id · 14, 220, 255)`, пустые — чёрные.
Ориентация: грань с максимальным `dot(normal, up)` — тускло-белая, её `(0,0)` — красный, `(2,0)` — зелёный.

- [ ] **Шаг 1:** реализовать.
- [ ] **Шаг 2:** `$PIO run -e rev12` → SUCCESS.
- [ ] **Шаг 3:** коммит `Прошивка: эффекты — жидкость, песок, перенос старых на новую адресацию`.

---

### Задача 9: Связка в main.cpp, документация

**Файлы:** заменить `src/main.cpp`; изменить `platformio.ini` (добавить `[env:rev12_orient]`: `extends = env:rev12_debug`,
`-D CUBE_ORIENT_TEST`); изменить `README.md` (раздел «Прошивка»).

`setup()`: `osccal::runIfRequested()` → `settings::begin()` → (debug: `Serial.begin`) → `geo.init()` →
`power::ledsOn()` → FastLED (`setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MA)`) → `sensorOk = motion::begin()` →
`fx::select(settings::effect(fx::count()))` → `policy.onWake(now)`; 3 замера батареи в `policy.onBatterySample`;
если датчика нет — `drawSensorError` 2 вспышки.

`loop()` каждые 20 мс:
1. `ev = motion::poll()`: `FreeFall` → `fall.onFreeFall`; `DoubleTap` и `fall.tapAllowed` и state Active →
   `fx::select(next)`, `save.request`; `Inactivity` → `policy.onInactivity`; `Activity` → `policy.onActivity`.
2. Если `!fall.inFall(now)` — `motion::readUp(up)`.
3. Раз в 10 с — `policy.onBatterySample(power::readVbatMv())`; `policy.tick(now)`.
4. Кадр эффекта по `fx::intervalMs()`; поверх — `drawFallSparkle`, если `fall.overlayActive`;
   в LowBattery — только `drawLowBattery(policy.lowFlashOn(now))`.
5. `FastLED.setBrightness(scale8(LED_BRIGHTNESS, policy.brightnessScale(now)))`, `FastLED.show()`.
6. `save.due` → `settings::saveEffect`.
7. State Sleep → `save` сохранить немедленно, `power::sleepUntilMotion()`; если вернул true — `ledsOn`,
   3 замера батареи, `policy.onWake`; если false — `policy.onActivity` (остаться активным).
8. Датчика нет: никаких событий, `up` = `(0,0,256)`; через 60 с — `ledsOff` и сон с запрещённым PCINT (до сброса).

README: сборка `pio run`, прошивка `pio run -t upload`, фьюзы `pio run -t fuses` (один раз),
калибровка `python3 tools/calibrate.py <порт>`, тесты `pio test -e native`, режим ориентации `pio run -e rev12_orient -t upload`,
список эффектов и жестов (двойной стук, сон, падение, батарея).

- [ ] **Шаг 1:** реализовать.
- [ ] **Шаг 2:** `$PIO run -e rev12` → SUCCESS, RAM ≤ 75 %; `$PIO run -e rev12_debug`, `-e rev12_orient` → SUCCESS;
  `$PIO test -e native` → PASS.
- [ ] **Шаг 3:** коммит `Прошивка rev 1.2: связка модулей, README`.
- [ ] **Шаг 4 (стенд):** `rev12_orient` — для каждой грани сверить, что сверху светится она, а красный угол там,
  где ожидается; расхождения — правка `kFaceAxes`/`kMatrix` и тестов `test_net_edges` (отдельный коммит).
  Затем прошить `rev12`: жидкость стекает вниз при повороте, песок пересыпается, мерцание при броске на подушку,
  удар при приземлении не листает эффект.
