#include "effects.h"

#include "tilt.h"

namespace fx
{

namespace
{

enum Id : uint8_t
{
    Liquid,
    Sand,
    Rainbow,
    RainbowVertical,
    RainbowDiagonal,
    AxelColor,
    LineHorizontal,
    Sparkles,
    ColorRoutine,
    RainbowNoise,
    RainbowStripeNoise,
    ZebraNoise,
    ForestNoise,
    OceanNoise,
    PlasmaNoise,
    CloudNoise,
    LavaNoise,
    Count
};

const uint16_t kBaseMs = 50;

uint8_t effect = 0;

#ifndef CUBE_ORIENT_TEST

// общее состояние старых эффектов; сбрасывается в select.
uint8_t hue = 0;
uint8_t step = 0;
bool forward = true;
CRGBPalette16 palette;
uint8_t noiseScale = 30;
bool colorLoop = false;
uint16_t nx = 0;
uint16_t ny = 0;
uint16_t nz = 0;

void fillFace(CRGB* leds, uint8_t face, CRGB c)
{
    for (uint8_t y = 0; y < cube::kSide; y++)
    {
        for (uint8_t x = 0; x < cube::kSide; x++)
        {
            leds[cube::ledIndex(face, x, y)] = c;
        }
    }
}

bool isSide(uint8_t face)
{
    return face >= 1 && face <= 4;
}

void rainbow(Frame& f)
{
    step++;
    uint8_t c = step;
    for (uint8_t i = 0; i < cube::kLeds; i++)
    {
        f.leds[i] = ColorFromPalette(palette, c, 255, LINEARBLEND);
        c += 3;
    }
}

// rainbowVertical — столбцы боковых граней по оттенку; верх и низ продолжают их цвета.
void rainbowVertical(Frame& f)
{
    const cube::Geometry& g = *f.geo;
    for (uint8_t s = 1; s <= 4; s++)
    {
        for (uint8_t x = 0; x < cube::kSide; x++)
        {
            hue += 3;
            CRGB c = CHSV((uint8_t)(hue * 100), 255, 255);
            for (uint8_t y = 0; y < cube::kSide; y++)
            {
                f.leds[cube::ledIndex(s, x, y)] = c;
            }
        }
    }

    // сначала край верхней и нижней граней — среднее соседей с боковых граней, затем центр.
    for (uint8_t pass = 0; pass < 2; pass++)
    {
        for (uint8_t face = 0; face < cube::kFaces; face += 5)
        {
            for (uint8_t y = 0; y < cube::kSide; y++)
            {
                for (uint8_t x = 0; x < cube::kSide; x++)
                {
                    bool center = x == 1 && y == 1;
                    if (center != (pass == 1))
                    {
                        continue;
                    }
                    uint8_t i = cube::ledIndex(face, x, y);
                    const uint8_t* nb = g.neighbors(i);
                    uint16_t r = 0;
                    uint16_t gr = 0;
                    uint16_t b = 0;
                    uint8_t n = 0;
                    for (uint8_t k = 0; k < 4; k++)
                    {
                        if (center || isSide(g.face(nb[k])))
                        {
                            r += f.leds[nb[k]].r;
                            gr += f.leds[nb[k]].g;
                            b += f.leds[nb[k]].b;
                            n++;
                        }
                    }
                    f.leds[i] = CRGB((uint8_t)(r / n), (uint8_t)(gr / n), (uint8_t)(b / n));
                }
            }
        }
    }
}

void rainbowDiagonal(Frame& f)
{
    hue++;
    for (uint8_t s = 1; s <= 4; s++)
    {
        for (uint8_t j = 0; j < cube::kSide; j++)
        {
            uint8_t w = (s % 2 == 0) ? (uint8_t)(cube::kSide - 1 - j) : j;
            for (uint8_t m = 0; m < cube::kSide; m++)
            {
                f.leds[cube::ledIndex(s, m, j)] = CHSV((uint8_t)((w + m + hue) * 25), 255, 255);
            }
        }
    }
    fillFace(f.leds, 0, f.leds[cube::ledIndex(1, 2, 0)]);
    fillFace(f.leds, 5, f.leds[cube::ledIndex(1, 0, 2)]);
}

void axelColor(Frame& f)
{
    static const uint32_t kColors[cube::kFaces] = {0x0000FF, 0xFFFF00, 0xFF0000, 0xFF00FF, 0x00FF00, 0xFFFFFF};
    for (uint8_t face = 0; face < cube::kFaces; face++)
    {
        fillFace(f.leds, face, CRGB(kColors[face]));
    }
}

// lineHorizontal — полоса бегает сверху вниз и обратно: 0 — грань 0, 1..3 — ряды боковых, 4 — грань 5.
void lineHorizontal(Frame& f)
{
    hue += 5;
    CRGB c = CHSV((uint8_t)(hue * 25), 255, 255);
    CRGB tail = CHSV((uint8_t)(hue * 25), 255, 125);
    fill_solid(f.leds, cube::kLeds, CRGB::Black);

    if (step == 0)
    {
        fillFace(f.leds, 0, c);
    }
    else if (step == cube::kSide + 1)
    {
        fillFace(f.leds, 5, c);
    }
    else
    {
        // след — ряд, откуда полоса пришла.
        int8_t prev = (int8_t)(forward ? step - 2 : step);
        for (uint8_t s = 1; s <= 4; s++)
        {
            for (uint8_t x = 0; x < cube::kSide; x++)
            {
                f.leds[cube::ledIndex(s, x, (uint8_t)(step - 1))] = c;
                if (prev >= 0 && prev < (int8_t)cube::kSide)
                {
                    f.leds[cube::ledIndex(s, x, (uint8_t)prev)] = tail;
                }
            }
        }
    }

    if (forward && step == cube::kSide + 1)
    {
        forward = false;
    }
    else if (!forward && step == 0)
    {
        forward = true;
    }
    step = forward ? (uint8_t)(step + 1) : (uint8_t)(step - 1);
}

void sparkles(Frame& f)
{
    fadeToBlackBy(f.leds, cube::kLeds, 70);
    for (uint8_t k = 0; k < 3; k++)
    {
        f.leds[f.rng->below(cube::kLeds)] = CHSV(f.rng->next(), 255, 255);
    }
}

void colorRoutine(Frame& f)
{
    hue += 10;
    for (uint8_t face = 0; face < cube::kFaces; face++)
    {
        fillFace(f.leds, face, CHSV((uint8_t)(hue + face * 100), 255, 255));
    }
}

// noise — шум по 3D-координатам светодиодов: узор непрерывен через рёбра.
void noise(Frame& f)
{
    const cube::Geometry& g = *f.geo;
    // координаты в полушагах пикселя, поэтому масштаб делится на 2.
    uint16_t sc = noiseScale / 2;
    for (uint8_t i = 0; i < cube::kLeds; i++)
    {
        cube::Vec3 p = g.pos(i);
        uint8_t data = inoise8((uint16_t)(nx + p.x * sc), (uint16_t)(ny + p.y * sc), (uint16_t)(nz + p.z * sc));
        data = qsub8(data, 16);
        data = qadd8(data, scale8(data, 39));

        uint8_t index = colorLoop ? (uint8_t)(data + hue) : data;
        uint8_t bri = data > 127 ? 255 : dim8_raw((uint8_t)(data * 2));
        f.leds[i] = ColorFromPalette(palette, index, bri);
    }
    nz += kBaseMs;
    nx += kBaseMs / 8;
    ny -= kBaseMs / 16;
    hue++;
}

void setupNoise(uint8_t id)
{
    colorLoop = false;
    switch (id)
    {
    case RainbowNoise:
        palette = RainbowColors_p;
        noiseScale = 30;
        colorLoop = true;
        break;
    case RainbowStripeNoise:
        palette = RainbowStripeColors_p;
        noiseScale = 20;
        colorLoop = true;
        break;
    case ZebraNoise:
        fill_solid(palette.entries, 16, CRGB::Black);
        palette[0] = CRGB::White;
        palette[4] = CRGB::White;
        palette[8] = CRGB::White;
        palette[12] = CRGB::White;
        noiseScale = 30;
        colorLoop = true;
        break;
    case ForestNoise:
        palette = ForestColors_p;
        noiseScale = 120;
        break;
    case OceanNoise:
        palette = OceanColors_p;
        noiseScale = 90;
        break;
    case PlasmaNoise:
        palette = PartyColors_p;
        noiseScale = 30;
        colorLoop = true;
        break;
    case CloudNoise:
        palette = CloudColors_p;
        noiseScale = 30;
        break;
    case LavaNoise:
        palette = LavaColors_p;
        noiseScale = 50;
        break;
    default:
        palette = RainbowColors_p;
        break;
    }
}

#endif

} // namespace

#ifdef CUBE_ORIENT_TEST

uint8_t count()
{
    return 1;
}

void select(uint8_t)
{
    effect = 0;
}

uint16_t intervalMs()
{
    return kBaseMs;
}

void render(Frame& f)
{
    renderOrientation(f);
}

#else

uint8_t count()
{
    return Count;
}

void select(uint8_t id)
{
    effect = id < Count ? id : 0;
    hue = 0;
    step = 0;
    forward = true;
    resetTilt();
    setupNoise(effect);
}

uint16_t intervalMs()
{
    switch (effect)
    {
    case Liquid:
        return 20;
    case RainbowVertical:
    case RainbowDiagonal:
    case LineHorizontal:
        return kBaseMs * 3;
    case Sparkles:
        return kBaseMs * 5;
    default:
        return kBaseMs;
    }
}

void render(Frame& f)
{
    switch (effect)
    {
    case Liquid:
        renderLiquid(f);
        break;
    case Sand:
        renderSand(f);
        break;
    case Rainbow:
        rainbow(f);
        break;
    case RainbowVertical:
        rainbowVertical(f);
        break;
    case RainbowDiagonal:
        rainbowDiagonal(f);
        break;
    case AxelColor:
        axelColor(f);
        break;
    case LineHorizontal:
        lineHorizontal(f);
        break;
    case Sparkles:
        sparkles(f);
        break;
    case ColorRoutine:
        colorRoutine(f);
        break;
    default:
        noise(f);
        break;
    }
}

#endif

uint8_t current()
{
    return effect;
}

} // namespace fx
