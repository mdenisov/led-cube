// effect variables
CRGBPalette16 effectPalette = RainbowColors_p;
TBlendType effectBlending = LINEARBLEND;
uint8_t effectStartIndex = 0;
uint8_t effectHue = 0;
uint8_t effectDirection = 1;
uint16_t effectScale = 30;
uint8_t effectColorLoop = 1;
uint8_t effectNoise[WIDTH][WIDTH];

void resetEffect() {
  uint8_t effectStartIndex = 0;
  uint8_t effectHue = 0;
}

// effects
void rainbowEffect() {
  effectStartIndex += 1;
  effectPalette = RainbowColors_p;
  effectSpeed = EFFECT_SPEED;

  fillFromPalette(effectStartIndex);
}