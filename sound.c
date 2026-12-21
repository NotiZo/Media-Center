/* sound.c - sound effects for the games
 *
 * Timer 1 interrupts 8000 times a second and writes one sample to the DAC
 * (P0.26, the speaker). A sample comes from one of:
 *   - the recorded explosion (snd_explosion.c, 8 kHz 8-bit)
 *   - a square wave made on the fly: a phase counter overflows at the
 *     note's frequency; its top bit says whether the wave is high or low
 * Sounds play in the background, so the game keeps running.
 * Only one sound plays at a time; a new sound replaces the current one.
 *
 * Timer 0 belongs to the MP3 player, so this uses Timer 1. When nothing
 * is playing, Timer 1 is stopped.
 */
#include "common.h"
#include "sound.h"
#include "snd_explosion.c"

#define RATE       8000             /* samples per second               */
#define TONE_AMP   140              /* square-wave loudness (0..511)    */
#define SAMPLE_VOL 1                /* recorded-sample loudness (x1..x3)*/

enum { IDLE, SAMPLE, TONE };

/* Shared with the interrupt, so volatile */
static volatile int          mode = IDLE;
static volatile int          left;          /* samples left in this sound  */
static volatile int          pos;           /* position in the recording   */
static volatile unsigned int phase, step;   /* square-wave phase / speed   */
static volatile int          stepChange;    /* per-sample change (sweeps)  */
static volatile int          silent;        /* 1 = rest in a jingle        */
static const short * volatile jingle;       /* next note, or 0             */

/* Phase step for a note: the 32-bit phase wraps once per wave cycle */
static unsigned int stepFor(int hz) {
  return (unsigned int)(((unsigned long long)hz << 32) / RATE);
}

static void dacWrite(int v) {               /* v = 0..1023, 512 = silence */
  if (v < 0)    v = 0;
  if (v > 1023) v = 1023;
  LPC_DAC->CR = (unsigned int)v << 6;
}

static void startNote(int hz, int ms) {     /* called with IRQ off        */
  mode = TONE;
  left = ms * (RATE / 1000);
  silent = (hz == 0);
  step = stepFor(hz);
  stepChange = 0;
  phase = 0;
}

void TIMER1_IRQHandler(void) {
  int v = 512;

  if (mode == SAMPLE) {
    v = 512 + ((int)snd_explosion[pos++] - 128) * SAMPLE_VOL/4;
  } else if (mode == TONE && !silent) {
    v = (phase & 0x80000000u) ? 512 + TONE_AMP : 512 - TONE_AMP;
    phase += step;
    step += stepChange;
  }
  dacWrite(v);

  if (--left <= 0) {
    if (jingle && jingle[1] != 0) {         /* next note of the jingle    */
      startNote(jingle[0], jingle[1]);
      jingle += 2;
    } else {                                /* done: silence, stop timer  */
      mode = IDLE;
      jingle = 0;
      dacWrite(512);
      LPC_TIM1->TCR = 0;
    }
  }
  LPC_TIM1->IR = 1;                         /* clear the interrupt flag   */
}

/*---------------- set-up --------------------------------------------------*/
void sound_init(void) {
  uint32_t pclk;

  LPC_PINCON->PINSEL1 &= ~(0x03 << 20);     /* P0.26 = AOUT (speaker)     */
  LPC_PINCON->PINSEL1 |=  (0x02 << 20);
  LPC_SC->PCONP |= (1 << 2);                /* power Timer 1              */

  switch ((LPC_SC->PCLKSEL0 >> 4) & 0x03) { /* Timer 1 clock              */
    case 0x01: pclk = SystemCoreClock;     break;
    case 0x02: pclk = SystemCoreClock / 2; break;
    case 0x03: pclk = SystemCoreClock / 8; break;
    default:   pclk = SystemCoreClock / 4; break;
  }
  LPC_TIM1->TCR = 2;                        /* reset, stopped             */
  LPC_TIM1->MR0 = pclk / RATE - 1;
  LPC_TIM1->MCR = 3;                        /* interrupt + reset on MR0   */
  NVIC_SetPriority(TIMER1_IRQn, 3);         /* below USB and MP3 audio    */
  NVIC_EnableIRQ(TIMER1_IRQn);
  dacWrite(512);
}

/* Start whatever the caller set up. IRQ is off while state changes. */
static void begin(void) {
  LPC_TIM1->TCR = 2;
  LPC_TIM1->TCR = 1;
  NVIC_EnableIRQ(TIMER1_IRQn);
}

/*---------------- sounds --------------------------------------------------*/
void sound_explosion(void) {
  NVIC_DisableIRQ(TIMER1_IRQn);
  jingle = 0;
  mode = SAMPLE;
  pos = 0;
  left = SND_EXPLOSION_LEN;
  begin();
}

void sound_tone(int hz, int ms) {
  NVIC_DisableIRQ(TIMER1_IRQn);
  jingle = 0;
  startNote(hz, ms);
  begin();
}

void sound_sweep(int hzStart, int hzEnd, int ms) {
  int samples = ms * (RATE / 1000);
  NVIC_DisableIRQ(TIMER1_IRQn);
  jingle = 0;
  startNote(hzStart, ms);
  stepChange = (int)(((long long)stepFor(hzEnd) - (long long)stepFor(hzStart)) / samples);
  begin();
}

void sound_jingle(const short *notes) {
  if (notes[1] == 0) return;                /* empty list                 */
  NVIC_DisableIRQ(TIMER1_IRQn);
  startNote(notes[0], notes[1]);
  jingle = notes + 2;
  begin();
}

void sound_stop(void) {
  NVIC_DisableIRQ(TIMER1_IRQn);
  LPC_TIM1->TCR = 0;
  mode = IDLE;
  jingle = 0;
  dacWrite(512);
  NVIC_EnableIRQ(TIMER1_IRQn);
}