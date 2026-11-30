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

```sh
cd firmware
pio run -t upload
```
