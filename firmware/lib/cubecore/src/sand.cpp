#include "sand.h"

#include "liquid.h"

namespace cube
{

namespace
{

const uint8_t kNone = 0xFF;

void shuffle(uint8_t a[kLeds], Rng& rng)
{
    for (uint8_t i = 0; i < kLeds; i++)
    {
        a[i] = i;
    }
    for (uint8_t i = kLeds - 1; i > 0; i--)
    {
        uint8_t j = rng.below((uint8_t)(i + 1));
        uint8_t t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}

} // namespace

void Sand::init(Rng& rng)
{
    uint8_t order[kLeds];
    shuffle(order, rng);
    clear();
    for (uint8_t id = 1; id <= kSandGrains; id++)
    {
        _cells[order[id - 1]] = id;
    }
}

void Sand::clear()
{
    for (uint8_t i = 0; i < kLeds; i++)
    {
        _cells[i] = 0;
    }
}

void Sand::place(uint8_t led, uint8_t id)
{
    _cells[led] = id;
}

uint8_t Sand::cell(uint8_t led) const
{
    return _cells[led];
}

// _target выбирает ячейку, куда песчинка из c шагнёт на этом шаге, или kNone.
uint8_t Sand::_target(const Geometry& g, const int16_t h[kLeds], uint8_t c, Rng& rng) const
{
    const int16_t drop = (int16_t)(h[c] - kSandMinDrop);

    // падение: самый низкий пустой сосед заметно ниже, равные — случайно.
    uint8_t best = kNone;
    uint8_t ties = 0;
    const uint8_t* nb = g.neighbors(c);
    for (uint8_t k = 0; k < 4; k++)
    {
        uint8_t n = nb[k];
        if (_cells[n] != 0 || h[n] > drop)
        {
            continue;
        }
        if (best == kNone || h[n] < h[best])
        {
            best = n;
            ties = 1;
        }
        else if (h[n] == h[best] && rng.below(++ties) == 0)
        {
            best = n;
        }
    }
    if (best != kNone)
    {
        return best;
    }

    // сползание: поиск в ширину по пустому «плато» к ближайшей ячейке, откуда можно упасть.
    // first[i] — первый шаг пути от c к i, kNone — не посещена.
    uint8_t first[kLeds];
    uint8_t queue[kLeds];
    for (uint8_t i = 0; i < kLeds; i++)
    {
        first[i] = kNone;
    }
    uint8_t head = 0;
    uint8_t tail = 0;
    first[c] = c;
    queue[tail++] = c;
    while (head < tail)
    {
        uint8_t cur = queue[head++];
        const uint8_t* cn = g.neighbors(cur);
        for (uint8_t k = 0; k < 4; k++)
        {
            uint8_t n = cn[k];
            if (first[n] != kNone || _cells[n] != 0)
            {
                continue;
            }
            if (h[n] <= drop)
            {
                // cur ≠ c: у c пустых соседей ниже нет, это проверено выше.
                return first[cur];
            }
            if (h[n] <= h[c])
            {
                first[n] = cur == c ? n : first[cur];
                queue[tail++] = n;
            }
        }
    }
    return kNone;
}

bool Sand::step(const Geometry& g, Vec3 up, Rng& rng)
{
    int16_t h[kLeds];
    heights(g, up, h);

    uint8_t order[kLeds];
    shuffle(order, rng);

    // песчинка, переехавшая на этом шаге, второй раз не двигается.
    uint8_t moved[(kLeds + 7) / 8] = {0};
    bool any = false;
    for (uint8_t k = 0; k < kLeds; k++)
    {
        uint8_t c = order[k];
        if (_cells[c] == 0 || (moved[c >> 3] & (1 << (c & 7))))
        {
            continue;
        }
        uint8_t t = _target(g, h, c, rng);
        if (t == kNone)
        {
            continue;
        }
        _cells[t] = _cells[c];
        _cells[c] = 0;
        moved[t >> 3] |= (uint8_t)(1 << (t & 7));
        any = true;
    }
    return any;
}

} // namespace cube
