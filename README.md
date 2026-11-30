# Six Sided PCB LED Dice With Gyroscope

![](./docs/cube.jpg)

Кубик из шести плат 30.48 мм: на каждой грани матрица 3×3 WS2812B‑2020. Основная плата —
ATmega328P, акселерометр ADXL345, заряд Li‑ion (MCP73831), пять дополнительных плат — только светодиоды.

## Структура

| Каталог | Что внутри |
|---|---|
| `hardware/` | KiCad 10: `cube_main/`, `cube_sec/`, библиотека `lib/Cube.pretty`, генераторы `tools/` |
| `hardware/archive/easyeda-rev1.1/` | исходники rev 1.1 из EasyEDA (только чтение) |
| `firmware/` | прошивка, PlatformIO |
| `mechanical/` | подставка, трафареты для пасты (`stencil/`) |
| `releases/<rev>/` | то, что ушло на завод: Gerber, BOM, CPL, PDF схем |
| `docs/` | дизайн-документы и планы ревизий |

## Ревизии

| Ревизия | Статус | Описание |
|---|---|---|
| rev 1.1 | изготовлена | EasyEDA, кварц 16 МГц |
| rev 1.2 | в работе | KiCad, исправления F1–F7 и улучшения D1–D7 — `docs/2026-11-30-rev1.2-design.md` |

## Плата

Источник правды — `hardware/tools/design.py` (детали и цепи) и `hardware/tools/placement.py` (координаты).
Скрипты, работающие с pcbnew, запускаются Python из KiCad; перед запуском закройте проект в KiCad.

```sh
cd hardware/tools
KPY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3
python3 gen_sch.py main          # схема
python3 check_sch.py main        # ERC и сверка netlist
$KPY build_pcb.py main           # плата без разводки
$KPY route.py main               # автотрассировка (Freerouting, tools/bin/freerouting.jar, Java)
$KPY silk.py main                # шелкография
python3 check_pcb.py main --refill --all   # DRC
```

`tools/bin/freerouting.jar` (v2.6.0) в git не хранится — скачать с github.com/freerouting/freerouting.

## Прошивка

Только для платы rev 1.2: ATmega328P на внутреннем RC 8 МГц, без загрузчика, прошивка через ISP (разъём J12).
Тип программатора — `upload_protocol` в `firmware/platformio.ini` (по умолчанию `usbasp`).
Зависимости: FastLED 3.6.0; Wire и EEPROM — из ядра MiniCore. Логика без железа — `firmware/lib/cubecore`.

```sh
cd firmware
pio run -t fuses                       # один раз на новой плате: 8 МГц RC, BOD 2,7 В, EEPROM сохраняется
pio run -t upload                      # сборка и прошивка
python3 tools/calibrate.py <порт>      # один раз: калибровка RC по UART (USB-UART на RX/TX, pyserial)
pio test -e native                     # тесты логики на компьютере
pio run -e rev12_debug -t upload       # с отладочным выводом в Serial 9600
pio run -e rev12_orient -t upload      # режим ориентации: светится верхняя грань, угол (0,0) красный, (2,0) зелёный
```

Эффекты по порядку: жидкость, песок, радуга, вертикальная радуга, диагональная радуга, цвет по граням,
бегущая полоса, искры, смена цветов граней, шумы (радуга, полосы, зебра, лес, океан, плазма, облака, лава).
Номер эффекта сохраняется в EEPROM через 5 с после последнего переключения.

| Жест / событие | Реакция |
|---|---|
| двойной стук | следующий эффект |
| бросок (свободное падение) | белое мерцание поверх эффекта; удар при приземлении не листает эффект |
| покой 20 с | плавно гаснет и засыпает; просыпается от движения |
| батарея ниже 3,3 В (3 замера подряд) | три красные вспышки и сон |
| датчик не отвечает | две красные вспышки при старте, эффект без наклона, сон через 60 с до сброса |
