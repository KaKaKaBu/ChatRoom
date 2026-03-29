#include "buzzer_rtttl.h"

#include "stm32f1xx.h"
#include <math.h>
#include <ctype.h>
static TIM_HandleTypeDef *s_htim;

#define RTTTL_STREAM_MAX 512u
static char s_rtttl_stream[RTTTL_STREAM_MAX];
static uint16_t s_rtttl_stream_len;

static uint32_t tim_counter_hz(const TIM_HandleTypeDef *htim)
{
  uint32_t timclk_hz;
  uint32_t cfg = RCC->CFGR;
  if (htim->Instance == TIM1) {
    timclk_hz = HAL_RCC_GetPCLK2Freq();
    if ((cfg & RCC_CFGR_PPRE2) != RCC_CFGR_PPRE2_DIV1) {
      timclk_hz *= 2U;
    }
  } else {
    timclk_hz = HAL_RCC_GetPCLK1Freq();
    if ((cfg & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1) {
      timclk_hz *= 2U;
    }
  }
  uint32_t psc = (uint32_t)htim->Instance->PSC + 1U;
  return timclk_hz / psc;
}

static void buzzer_tim3_hw_fix(TIM_HandleTypeDef *htim)
{
  if (htim->Instance != TIM3) {
    return;
  }
  __HAL_RCC_AFIO_CLK_ENABLE();
  MODIFY_REG(AFIO->MAPR, AFIO_MAPR_TIM3_REMAP, AFIO_MAPR_TIM3_REMAP_NOREMAP);
  htim->Instance->CCMR2 &= (uint32_t)~TIM_CCMR2_OC3PE;
}

void Buzzer_Init(TIM_HandleTypeDef *htim)
{
  s_htim = htim;
  buzzer_tim3_hw_fix(htim);
  if (s_htim != NULL) {
    (void)HAL_TIM_PWM_Start(s_htim, TIM_CHANNEL_3);
    SET_BIT(s_htim->Instance->CR1, TIM_CR1_CEN);
    SET_BIT(s_htim->Instance->CCER, TIM_CCER_CC3E);
    Buzzer_Mute();
  }
}

void Buzzer_Mute(void)
{
  if (s_htim != NULL) {
    __HAL_TIM_SET_COMPARE(s_htim, TIM_CHANNEL_3, 0);
  }
}

void Buzzer_SetToneHz(uint16_t hz)
{
  if (s_htim == NULL) {
    return;
  }
  if (hz == 0U) {
    Buzzer_Mute();
    return;
  }
  uint32_t timclk = tim_counter_hz(s_htim);
  uint64_t T = ((uint64_t)timclk + (uint64_t)hz / 2ULL) / (uint64_t)hz;
  if (T < 1ULL) {
    T = 1ULL;
  }
  uint16_t best_psc = 0;
  uint16_t best_arr = 0;
  uint32_t best_err = 0xFFFFFFFFu;
  for (uint32_t p = 0U; p <= 65535U; p++) {
    uint64_t denom = (uint64_t)(p + 1U);
    uint64_t arr1 = (T + denom - 1ULL) / denom;
    if (arr1 < 1ULL || arr1 > 65536ULL) {
      continue;
    }
    uint64_t prod = denom * arr1;
    uint64_t err = prod > T ? (prod - T) : (T - prod);
    if ((uint32_t)err < best_err) {
      best_err = (uint32_t)err;
      best_psc = (uint16_t)p;
      best_arr = (uint16_t)(arr1 - 1U);
      if (err == 0ULL) {
        break;
      }
    }
  }
  __HAL_TIM_SET_PRESCALER(s_htim, best_psc);
  __HAL_TIM_SET_AUTORELOAD(s_htim, best_arr);
  uint32_t period = (uint32_t)best_arr + 1U;
  uint32_t half = period / 2U;
  if (half < 1U) {
    half = 1U;
  }
  if (half > period) {
    half = period;
  }
  __HAL_TIM_SET_COMPARE(s_htim, TIM_CHANNEL_3, half);
  s_htim->Instance->EGR = TIM_EGR_UG;
}

static int note_base_semitone(char c)
{
  switch (c) {
    case 'a':
    case 'A':
      return 9;
    case 'b':
    case 'B':
      return 11;
    case 'c':
    case 'C':
      return 0;
    case 'd':
    case 'D':
      return 2;
    case 'e':
    case 'E':
      return 4;
    case 'f':
    case 'F':
      return 5;
    case 'g':
    case 'G':
      return 7;
    case 'h':
    case 'H':
      return 11;
    case 'p':
    case 'P':
      return -1;
    default:
      return -2;
  }
}

static uint16_t midi_to_hz(uint8_t midi)
{
  float f = 440.0f * powf(2.0f, ((float)midi - 69.0f) / 12.0f);
  if (f < 40.0f) {
    f = 40.0f;
  }
  if (f > 10000.0f) {
    f = 10000.0f;
  }
  return (uint16_t)(f + 0.5f);
}

static const char *skip_ws(const char *p)
{
  while (*p != '\0' && isspace((unsigned char)*p)) {
    p++;
  }
  return p;
}

static const char *parse_uint(const char *p, unsigned *out)
{
  *out = 0U;
  while (*p >= '0' && *p <= '9') {
    *out = *out * 10U + (unsigned)(*p - '0');
    p++;
  }
  return p;
}

void Buzzer_PlayRtttl(const char *rtttl)
{
  if (s_htim == NULL || rtttl == NULL) {
    return;
  }
  const char *p = rtttl;
  while (*p != '\0' && *p != ':') {
    p++;
  }
  if (*p != ':') {
    return;
  }
  p++;
  unsigned def_dur = 4U;
  unsigned def_oct = 5U;
  unsigned bpm = 63U;
  for (;;) {
    p = skip_ws(p);
    if (*p == '\0') {
      return;
    }
    if (*p == ':') {
      p++;
      break;
    }
    if ((*p == 'd' || *p == 'D') && p[1] == '=') {
      p += 2;
      p = parse_uint(p, &def_dur);
      if (def_dur == 0U) {
        def_dur = 4U;
      }
    } else if ((*p == 'o' || *p == 'O') && p[1] == '=') {
      p += 2;
      p = parse_uint(p, &def_oct);
      if (def_oct > 8U) {
        def_oct = 8U;
      }
    } else if ((*p == 'b' || *p == 'B') && p[1] == '=') {
      p += 2;
      p = parse_uint(p, &bpm);
      if (bpm < 1U) {
        bpm = 63U;
      }
    } else {
      p++;
    }
  }
  if (bpm < 1U) {
    bpm = 63U;
  }
  uint32_t quarter_ms = 60000U / bpm;

  while (*p != '\0') {
    p = skip_ws(p);
    if (*p == '\0') {
      break;
    }
    unsigned dur = def_dur;
    if (isdigit((unsigned char)*p)) {
      p = parse_uint(p, &dur);
      if (dur == 0U) {
        dur = def_dur;
      }
    }
    p = skip_ws(p);
    if (*p == '\0') {
      break;
    }
    int sharp = 0;
    char note_ch = *p++;
    int base = note_base_semitone(note_ch);
    if (base == -2) {
      continue;
    }
    if (*p == '#') {
      sharp = 1;
      p++;
    }
    unsigned oct = def_oct;
    if (isdigit((unsigned char)*p)) {
      oct = (unsigned)(*p - '0');
      p++;
    }
    int dotted = 0;
    if (*p == '.') {
      dotted = 1;
      p++;
    }
    uint32_t note_ms = (quarter_ms * 4U) / dur;
    if (dotted) {
      note_ms = note_ms + note_ms / 2U;
    }
    if (base < 0) {
      Buzzer_Mute();
    } else {
      int semi = base + (sharp ? 1 : 0);
      uint8_t midi = (uint8_t)((oct + 1U) * 12U + (unsigned)semi);
      uint16_t hz = midi_to_hz(midi);
      Buzzer_SetToneHz(hz);
    }
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < note_ms) {
    }
    Buzzer_Mute();
    p = skip_ws(p);
    if (*p == ',') {
      p++;
    }
  }
  Buzzer_Mute();
}

void Buzzer_RtttlAppend(const uint8_t *data, uint16_t len)
{
  if (data == NULL || len == 0u) {
    return;
  }
  for (uint16_t i = 0; i < len; i++) {
    if (s_rtttl_stream_len >= (uint16_t)(RTTTL_STREAM_MAX - 1u)) {
      break;
    }
    s_rtttl_stream[s_rtttl_stream_len++] = (char)data[i];
  }
  s_rtttl_stream[s_rtttl_stream_len] = '\0';
}

void Buzzer_RtttlClear(void)
{
  s_rtttl_stream_len = 0u;
  s_rtttl_stream[0] = '\0';
}

const char *Buzzer_RtttlGetBuffer(void)
{
  return s_rtttl_stream;
}
