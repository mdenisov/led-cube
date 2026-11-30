// utils
void fillAll(CRGB color)
{
    fill_solid(leds, NUM_LEDS, color);
}

void fillFromPalette(uint8_t colorIndex)
{
    uint8_t brightness = 255;

    for (int i = 0; i < NUM_LEDS; i++)
    {
        leds[i] = ColorFromPalette(effectPalette, colorIndex, brightness, effectBlending);
        colorIndex += 3;
    }
}

void fillNoiseLED()
{
    static uint16_t x;
    static uint16_t y;
    static uint16_t z;

    uint8_t dataSmoothing = 0;
    if (EFFECT_SPEED < 50)
    {
        dataSmoothing = 200 - (EFFECT_SPEED * 4);
    }
    for (int i = 0; i < MAX_DIMENSION; i++)
    {
        int ioffset = effectScale * i;
        for (int j = 0; j < MAX_DIMENSION; j++)
        {
            int joffset = effectScale * j;

            uint8_t data = inoise8(x + ioffset, y + joffset, z);

            data = qsub8(data, 16);
            data = qadd8(data, scale8(data, 39));

            if (dataSmoothing)
            {
                uint8_t olddata = effectNoise[i][j];
                uint8_t newdata = scale8(olddata, dataSmoothing) + scale8(data, 256 - dataSmoothing);
                data = newdata;
            }

            effectNoise[i][j] = data;
        }
    }
    z += EFFECT_SPEED;

    // apply slow drift to X and Y, just for visual variation.
    x += EFFECT_SPEED / 8;
    y -= EFFECT_SPEED / 16;

    for (int i = 0; i < WIDTH; i++)
    {
        for (int j = 0; j < HEIGHT; j++)
        {
            uint8_t index = effectNoise[j][i];
            uint8_t bri = effectNoise[i][j];
            // if this palette is a 'loop', add a slowly-changing base value
            if (effectColorLoop)
            {
                index += effectHue;
            }
            // brighten up, as the color palette itself often contains the
            // light/dark dynamic range desired
            if (bri > 127)
            {
                bri = 255;
            }
            else
            {
                bri = dim8_raw(bri * 2);
            }
            CRGB color = ColorFromPalette(effectPalette, index, bri);
            drawPixelXY(i, j, color); // leds[getPixelNumber(i, j)] = color;
        }
    }

    effectHue += 1;
}

CRGB getColorForSide(int s, int brigthness)
{
    CRGB c = 0;
    if (s == 1)
    {
        // синий
        c = CRGB(0, 0, brigthness);
    }
    else if (s == 2)
    {
        // желтый
        c = CRGB(brigthness, brigthness, 0);
    }
    else if (s == 3)
    {
        // красный
        c = CRGB(brigthness, 0, 0);
    }
    else if (s == 4)
    {
        // лиловый
        c = CRGB(brigthness, 0, brigthness);
    }
    else if (s == 5)
    {
        // зеленый
        c = CRGB(0, brigthness, 0);
    }
    else if (s == 6)
    {
        // белый
        c = CRGB(brigthness, brigthness, brigthness);
    }

    return c;
}

// получить номер пикселя в ленте по координатам
uint16_t getPixelNumber(int8_t x, int8_t y)
{
    if (y % 2 == 0)
    { // если чётная строка
        return (y * WIDTH + x);
    }
    else
    { // если нечётная строка
        return (y * WIDTH + WIDTH - x - 1);
    }
}

// функция получения цвета пикселя по его номеру
uint32_t getPixelColor(int segment)
{
    int thisPixel = segment * SEGMENTS;
    if (thisPixel < 0 || thisPixel > NUM_LEDS - 1)
    {
        return 0;
    }

    return (((uint32_t)leds[thisPixel].r << 16) | ((long)leds[thisPixel].g << 8) | (long)leds[thisPixel].b);
}

// функция получения цвета пикселя в матрице по его координатам
uint32_t getPixColorXY(int8_t x, int8_t y)
{
    return getPixelColor(getPixelNumber(x, y));
}

// функция отрисовки точки по координатам X Y
void drawPixelXY(int8_t x, int8_t y, CRGB color)
{
    if (x < 0 || x > WIDTH - 1 || y < 0 || y > HEIGHT - 1)
    {
        return;
    }

    int thisPixel = getPixelNumber(x, y) * SEGMENTS;
    for (byte i = 0; i < SEGMENTS; i++)
    {
        leds[thisPixel + i] = color;
    }
}

void fadePixel(byte i, byte j, byte step)
{ // новый фейдер
    int pixelNum = getPixelNumber(i, j);
    if (getPixelColor(pixelNum) == 0)
    {
        return;
    }

    if (leds[pixelNum].r >= 30 ||
        leds[pixelNum].g >= 30 ||
        leds[pixelNum].b >= 30)
    {
        leds[pixelNum].fadeToBlackBy(step);
    }
    else
    {
        leds[pixelNum] = 0;
    }
}

// функция плавного угасания цвета для всех пикселей
void fader(byte step)
{
    for (byte i = 0; i < WIDTH; i++)
    {
        for (byte j = 0; j < HEIGHT; j++)
        {
            fadePixel(i, j, step);
        }
    }
}