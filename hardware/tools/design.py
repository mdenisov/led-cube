"""Описание схем rev 1.2: детали, символы, посадочные места и соединения.

Это единственный источник правды по соединениям. Схема .kicad_sch генерируется из него,
netlist схемы сверяется с ним, а отличия от rev 1.1 печатает diff_rev11.py.
"""

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
SOT23 = "Package_TO_SOT_SMD:SOT-23"
SOT23_5 = "Package_TO_SOT_SMD:SOT-23-5"
EDGE = "Cube:EdgePin_1x01"
WS_FP = "LED_SMD:LED_WS2812B-2020_PLCC4_2.0x2.0mm"
JP_FP = "Jumper:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm"

# Блоки листа схемы (скилл schematic-style): строки сверху вниз, в строке блоки слева направо.
# (ключ, заголовок, ширина области раскладки деталей в мм).
GROUPS_MAIN = [
    [("mcu", "ATMEGA328P", 150), ("accel", "АКСЕЛЕРОМЕТР ADXL345", 75),
     ("prog", "ПРОГРАММИРОВАНИЕ UART / ISP", 60), ("edge", "КОНТАКТЫ ГРАНЕЙ", 60)],
    [("leds", "СВЕТОДИОДЫ WS2812B (НИЖНЯЯ СТОРОНА)", 390)],
    [("charge", "ВХОД ПИТАНИЯ И ЗАРЯД АКБ", 110), ("battery", "АКБ И ВЫБОР ИСТОЧНИКА", 50),
     ("ldo", "СТАБИЛИЗАТОР 3.3 В", 45), ("vbat", "ИЗМЕРЕНИЕ АКБ", 40),
     ("ledpwr", "КЛЮЧ ПИТАНИЯ СВЕТОДИОДОВ", 70), ("din", "БУФЕР УРОВНЯ DIN", 90)],
]
GROUPS_SEC = [
    [("leds", "СВЕТОДИОДЫ WS2812B (НИЖНЯЯ СТОРОНА)", 390)],
    [("edge", "КОНТАКТЫ ГРАНЕЙ", 150), ("decoup", "РАЗВЯЗКА ПИТАНИЯ", 40)],
]


def part(ref, lib, value, fp, pins, group, lcsc="", **extra):
    d = {"ref": ref, "lib": lib, "value": value, "fp": fp, "pins": pins, "group": group, "lcsc": lcsc}
    d.update(extra)
    return d


def res(ref, value, a, b, group, lcsc):
    return part(ref, "Device:R_Small", value, R0603, {"1": a, "2": b}, group, lcsc)


def cap(ref, value, a, b, group, lcsc):
    return part(ref, "Device:C_Small", value, C0603, {"1": a, "2": b}, group, lcsc)


def edge(ref, net):
    return part(ref, "Connector_Generic:Conn_01x01", "Edge", EDGE, {"1": net}, "edge", in_bom=False)


def ws_chain(first, count, din, dout, vdd):
    """Цепочка WS2812B-2020: DOUT n-го светодиода -> DIN следующего."""
    parts = []
    for i in range(count):
        n = first + i
        d_in = din if i == 0 else f"LED_D{n - 1}"
        d_out = dout if i == count - 1 else f"LED_D{n}"
        parts.append(part(f"WS{n}", "LED:WS2812B-2020", "WS2812B-2020", WS_FP,
                          {"1": d_out, "2": "GND", "3": d_in, "4": vdd}, "leds", "C965555"))
    return parts


# Коды LCSC пассивки — basic parts JLCPCB.
L_100N, L_1U, L_4U7, L_10U = "C14663", "C15849", "C19666", "C19702"
L_10K, L_4K7, L_1K, L_220, L_100K, L_470K = "C25804", "C23162", "C21190", "C22962", "C25803", "C23178"

MAIN = [
    # --- Питание и заряд ---
    part("J14", "Connector_Generic:Conn_01x02", "VIN", "Connector_PinSocket_2.54mm:PinSocket_1x02_P2.54mm_Vertical",
         {"1": "VIN", "2": "GND"}, "charge", "C49661"),
    cap("C6", "4.7u", "VIN", "GND", "charge", L_4U7),
    res("R7", "10k", "VIN", "GND", "charge", L_10K),
    part("D1", "Device:D_Schottky_Small", "B5819W", "Diode_SMD:D_SOD-123",
         {"1": "VCC", "2": "VIN"}, "charge", "C8598"),  # F5
    part("U3", "Battery_Management:MCP73831-2-OT", "MCP73831T-2ACI/OT", SOT23_5,
         {"1": "STAT", "2": "GND", "3": "VBAT", "4": "VIN", "5": "PROG"}, "charge", "C424093"),
    res("R5", "10k", "PROG", "GND", "charge", L_10K),
    part("LED1", "Device:LED_Small", "RED", "LED_SMD:LED_0805_2012Metric",
         {"1": "CHG_K", "2": "VIN"}, "charge", "C72037"),
    res("R8", "1k", "STAT", "CHG_K", "charge", L_1K),
    cap("C7", "4.7u", "VBAT", "GND", "charge", L_4U7),
    part("JP3", "Jumper:SolderJumper_2_Open", "BAT", JP_FP, {"1": "BAT", "2": "VBAT"}, "battery", in_bom=False),
    # провода аккумулятора припаиваются прямо на SMD-площадки
    part("J13", "Connector_Generic:Conn_01x02", "BAT", "Cube:SolderWirePad_1x02_SMD_1.5x3mm_P3mm",
         {"1": "BAT", "2": "GND"}, "battery", in_bom=False),
    # F1: исток на VCC, сток на VBAT — встроенный диод ведёт VBAT -> VCC.
    part("Q1", "Transistor_FET:Q_PMOS_GSD", "IRLML2244", SOT23,
         {"1": "VIN", "2": "VCC", "3": "VBAT"}, "battery", "C558172"),
    cap("C1", "1u", "VCC", "GND", "battery", L_1U),
    part("U1", "Regulator_Linear:MCP1700x-330xxTT", "MCP1700T-3302E/TT", SOT23,
         {"1": "GND", "2": "+3V3", "3": "VCC"}, "ldo", "C39051"),  # F2
    cap("C2", "1u", "+3V3", "GND", "ldo", L_1U),
    # D5: делитель напряжения аккумулятора на ADC6.
    res("R12", "470k", "VBAT", "VBAT_SENSE", "vbat", L_470K),
    res("R13", "470k", "VBAT_SENSE", "GND", "vbat", L_470K),
    cap("C15", "100n", "VBAT_SENSE", "GND", "vbat", L_100N),

    # --- Микроконтроллер ---
    part("U2", "MCU_Microchip_ATmega:ATmega328P-A", "ATmega328P-AU", "Package_QFP:TQFP-32_7x7mm_P0.8mm", {
        "1": None, "2": "LED_EN", "3": "GND", "4": "+3V3", "5": "GND", "6": "+3V3",
        "7": None, "8": None,  # F4: кварца нет, PB6/PB7 свободны
        "9": None, "10": None, "11": None, "12": None, "13": "DIN", "14": None,
        "15": "MOSI", "16": "MISO", "17": "SCK", "18": "+3V3", "19": "VBAT_SENSE", "20": "AREF",
        "21": "GND", "22": None, "23": None, "24": None, "25": None, "26": None,
        "27": "SDA", "28": "SCL", "29": "RST", "30": "RX", "31": "TX", "32": "ADXL_INT1",
    }, "mcu", "C14877"),
    cap("C5", "100n", "+3V3", "GND", "mcu", L_100N),   # AVCC
    cap("C12", "100n", "+3V3", "GND", "mcu", L_100N),  # D1: VCC вывод 4
    cap("C13", "100n", "+3V3", "GND", "mcu", L_100N),  # D1: VCC вывод 6
    cap("C14", "100n", "AREF", "GND", "mcu", L_100N),
    res("R4", "10k", "RST", "+3V3", "mcu", L_10K),
    cap("C8", "100n", "RST", "DTR", "mcu", L_100N),
    part("J1", "Connector_Generic:Conn_01x05", "UART", "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical",
         {"1": "+3V3", "2": "GND", "3": "RX", "4": "TX", "5": "DTR"}, "prog", "C358687"),
    # F3: стандартная распиновка AVR ISP-6.
    part("J12", "Connector:AVR-ISP-6", "ISP", "Connector_PinHeader_2.54mm:PinHeader_2x03_P2.54mm_Vertical",
         {"1": "MISO", "2": "+3V3", "3": "SCK", "4": "MOSI", "5": "RST", "6": "GND"}, "prog", "C65114"),

    # --- Акселерометр ---
    part("U8", "Sensor_Motion:ADXL343", "ADXL345", "Package_LGA:LGA-14_3x5mm_P0.8mm_LayoutBorder1x6y", {
        "1": "+3V3", "2": "GND", "3": None, "4": "GND", "5": "GND", "6": "+3V3", "7": "CS",
        "8": "ADXL_INT1", "9": None, "10": None, "11": None, "12": "SDO", "13": "SDA", "14": "SCL",
    }, "accel", "C662205"),
    cap("C16", "100n", "+3V3", "GND", "accel", L_100N),  # D2: VDD I/O
    cap("C17", "100n", "+3V3", "GND", "accel", L_100N),  # D2: VS
    res("R1", "10k", "CS", "+3V3", "accel", L_10K),
    res("R6", "10k", "SDO", "GND", "accel", L_10K),
    res("R2", "4k7", "SCL", "+3V3", "accel", L_4K7),
    res("R3", "4k7", "SDA", "+3V3", "accel", L_4K7),

    # --- D3: ключ питания светодиодов ---
    part("Q2", "Transistor_FET:Q_PMOS_GSD", "IRLML2244", SOT23,
         {"1": "LED_G", "2": "VCC", "3": "LED_VCC"}, "ledpwr", "C558172"),
    res("R10", "100k", "LED_G", "VCC", "ledpwr", L_100K),
    part("Q3", "Transistor_FET:2N7002", "2N7002", SOT23,
         {"1": "LED_EN", "2": "GND", "3": "LED_G"}, "ledpwr", "C8545"),
    res("R11", "100k", "LED_EN", "GND", "ledpwr", L_100K),
    cap("C3", "100n", "LED_VCC", "GND", "ledpwr", L_100N),
    cap("C4", "10u", "LED_VCC", "GND", "ledpwr", L_10U),
    # --- D4: буфер уровня DIN ---
    part("U4", "Logic_LevelTranslator:SN74LV1T34DBV", "SN74LV1T34DBVR", SOT23_5,
         {"1": None, "2": "DIN", "3": "GND", "4": "DIN_5V", "5": "LED_VCC"}, "din", "C100024"),
    cap("C11", "100n", "LED_VCC", "GND", "din", L_100N),
    res("R9", "220", "DIN_5V", "LED_DI", "din", L_220),
    part("JP1", "Jumper:SolderJumper_2_Open", "J4", JP_FP, {"1": "EDGE_J4", "2": "DIN_5V"}, "din", in_bom=False),
    part("JP2", "Jumper:SolderJumper_2_Open", "J5", JP_FP, {"1": "EDGE_J5", "2": "DOUT"}, "din", in_bom=False),

    # --- Контакты граней (D6: питание граней от LED_VCC) ---
    edge("J2", "LED_VCC"), edge("J3", "LED_VCC"), edge("J8", "LED_VCC"), edge("J9", "LED_VCC"),
    edge("J4", "EDGE_J4"), edge("J5", "EDGE_J5"),
    edge("J6", "GND"), edge("J7", "GND"), edge("J10", "GND"), edge("J11", "GND"),
] + ws_chain(1, 9, "LED_DI", "DOUT", "LED_VCC")

SEC = [
    # D7: развязка питания второй платы.
    cap("C1", "10u", "VCC", "GND", "decoup", L_10U),
    cap("C2", "100n", "VCC", "GND", "decoup", L_100N),
    cap("C3", "100n", "VCC", "GND", "decoup", L_100N),
    part("JP1", "Jumper:SolderJumper_2_Open", "J22", JP_FP, {"1": "EDGE_J22", "2": "DOUT"}, "edge", in_bom=False),
    edge("J12", "VCC"), edge("J15", "VCC"), edge("J18", "VCC"), edge("J21", "VCC"),
    edge("J13", "DIN"), edge("J19", "DIN"), edge("J16", "DOUT"), edge("J22", "EDGE_J22"),
    edge("J14", "GND"), edge("J17", "GND"), edge("J20", "GND"), edge("J23", "GND"),
] + ws_chain(10, 9, "DIN", "DOUT", "VCC")

# PWR_FLAG на цепях без вывода power_out: цепь -> блок, где стоит флаг.
PWR_FLAGS_MAIN = {"GND": "charge", "VIN": "charge", "VCC": "battery", "LED_VCC": "ledpwr"}
PWR_FLAGS_SEC = {"GND": "decoup", "VCC": "decoup"}

BOARDS = {
    "main": {"parts": MAIN, "groups": GROUPS_MAIN, "flags": PWR_FLAGS_MAIN,
             "title": "LED Cube — основная плата", "rev": "1.2"},
    "sec": {"parts": SEC, "groups": GROUPS_SEC, "flags": PWR_FLAGS_SEC,
            "title": "LED Cube — вторая плата", "rev": "1.2"},
}

# Соответствие обозначений и цепей rev 1.1 -> rev 1.2 (для diff_rev11.py).
REF_RENAME_MAIN = {"H1": "J13", "H2": "J14", "U4": "JP1", "U5": "JP2", "U7": "JP3"}
REF_RENAME_SEC = {"U10": "JP1"}
NET_RENAME = {"3.3V": "+3V3", "H1_1": "BAT", "J1_5": "DTR", "U3_1": "STAT", "LED1_2": "CHG_K",
              "INT0": "ADXL_INT1", "J4_1": "EDGE_J4", "J5_1": "EDGE_J5", "J22_1": "EDGE_J22",
              "WS1_3": "LED_DI",
              # внутренние звенья цепочек WS2812B: в EasyEDA названы по случайному выводу
              "WS1_1": "LED_D1", "WS2_1": "LED_D2", "WS3_1": "LED_D3", "WS4_1": "LED_D4",
              "WS6_3": "LED_D5", "WS7_3": "LED_D6", "WS8_3": "LED_D7", "WS8_1": "LED_D8",
              "WS11_3": "LED_D10", "WS12_3": "LED_D11", "WS13_3": "LED_D12", "WS14_3": "LED_D13",
              "WS14_1": "LED_D14", "WS15_1": "LED_D15", "WS16_1": "LED_D16", "WS18_3": "LED_D17"}
