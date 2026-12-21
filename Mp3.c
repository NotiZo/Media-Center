/* mp3.c - MP3 player: the board acts as a USB speaker for the PC
 *
 * Based on the Keil USBAudio example (usbdmain.c). The example's main()
 * is split into mp3_start() (enter mode) and mp3_stop() (exit mode), so
 * USB is connected only while this mode is open, as the manual requires.
 *
 * The variables below keep the same names as the example because the
 * USB files (usbuser.c, adcuser.c) use them through usbaudio.h.
 */
#include "common.h"
#include "mp3.h"

#include "type.h"
#include "usb.h"
#include "usbcfg.h"
#include "usbhw.h"
#include "usbcore.h"
#include "usbaudio.h"

/* Manual: counter-clockwise must INCREASE the volume.
   If it goes the wrong way on your board, change this to 0. */
#define POT_INVERT  0

/*---------------- shared with the USB files (same as example) ------------*/
uint8_t  Mute;                         /* Mute State                      */
uint32_t Volume;                       /* Volume Level                    */

#if USB_DMA
uint32_t *InfoBuf = (uint32_t *)(DMA_BUF_ADR);
short    *DataBuf = (short *)(DMA_BUF_ADR + 4*P_C);
#else
uint32_t InfoBuf[P_C];
short    DataBuf[B_S];                 /* Data Buffer                     */
#endif

uint16_t DataOut;                      /* Data Out Index                  */
uint16_t DataIn;                       /* Data In Index                   */
uint8_t  DataRun;                      /* Data Stream Run State           */
uint16_t PotVal;                       /* Potentiometer Value (0..256)    */
uint32_t VUM;                          /* VU Meter                        */
uint32_t Tick;                         /* Time Tick                       */

/*---------------- potentiometer (from the example, plus invert) ---------*/
static void get_potval(void) {
  uint32_t val;

  LPC_ADC->CR |= 0x01000000;                 /* start conversion          */
  do {
    val = LPC_ADC->GDR;
  } while ((val & 0x80000000) == 0);         /* wait until done           */
  LPC_ADC->CR &= ~0x01000000;                /* stop conversion           */
  PotVal = ((val >> 8) & 0xF8) + ((val >> 7) & 0x08);
#if POT_INVERT
  PotVal = 0x100 - PotVal;                   /* reverse the direction     */
#endif
}

/*---------------- Timer 0 ISR: one audio sample every 31.25 us ----------*/
void TIMER0_IRQHandler(void) {
  long     val;
  uint32_t cnt;

  if (DataRun) {                             /* PC is streaming           */
    val = DataBuf[DataOut];                  /* next audio sample         */
    cnt = (DataIn - DataOut) & (B_S - 1);
    if (cnt == (B_S - P_C*P_S)) DataOut++;   /* too much data: skip one   */
    if (cnt > (P_C*P_S))        DataOut++;   /* enough data: advance      */
    DataOut &= B_S - 1;
    if (val < 0) VUM -= val; else VUM += val;
    val  *= Volume;                          /* apply volume              */
    val >>= 16;
    val  += 0x8000;                          /* DAC needs unsigned        */
    val  &= 0xFFFF;
  } else {
    val = 0x8000;                            /* silence (DAC midpoint)    */
  }
  if (Mute) val = 0x8000;

  LPC_DAC->CR = val & 0xFFC0;                /* output to the speaker     */

  if ((Tick++ & 0x03FF) == 0) {              /* every 1024 samples        */
    get_potval();
    Volume = (VolCur == 0x8000) ? 0 : VolCur * PotVal;
    VUM = 0;
  }

  LPC_TIM0->IR = 1;                          /* clear interrupt flag      */
}

/*---------------- enter / exit -------------------------------------------*/
static void mp3_start(void) {
  uint32_t pclk;

  /* P0.25 = AD0.2 (pot), P0.26 = AOUT (speaker) */
  LPC_PINCON->PINSEL1 &= ~((0x03 << 18) | (0x03 << 20));
  LPC_PINCON->PINSEL1 |=  ((0x01 << 18) | (0x02 << 20));

  LPC_SC->PCONP |= (1 << 12);                /* power the ADC             */
  LPC_ADC->CR  = 0x00200E04;                 /* ADC: channel 2            */
  LPC_DAC->CR  = 0x00008000;                 /* DAC at midpoint (silent)  */

  DataIn = DataOut = 0;
  DataRun = 0;
  get_potval();
  Volume = VolCur * PotVal;

  /* Timer 0 at the audio sample rate (DATA_FREQ = 32 kHz) */
  switch ((LPC_SC->PCLKSEL0 >> 2) & 0x03) {
    case 0x01: pclk = SystemCoreClock;     break;
    case 0x02: pclk = SystemCoreClock / 2; break;
    case 0x03: pclk = SystemCoreClock / 8; break;
    default:   pclk = SystemCoreClock / 4; break;
  }
  LPC_TIM0->TCR = 2;                         /* reset the timer           */
  LPC_TIM0->MR0 = pclk / DATA_FREQ - 1;
  LPC_TIM0->MCR = 3;                         /* interrupt + reset on MR0  */
  LPC_TIM0->TCR = 1;                         /* start                     */
  NVIC_SetPriority(TIMER0_IRQn, 1);         /* audio before USB          */
  NVIC_EnableIRQ(TIMER0_IRQn);

  USB_Init();                                /* set up USB hardware       */
  NVIC_SetPriority(USB_IRQn, 2);
  USB_Connect(TRUE);                         /* PC sees the speaker now   */
}

static void mp3_stop(void) {
  USB_Connect(FALSE);                        /* PC loses the speaker      */
  NVIC_DisableIRQ(USB_IRQn);

  NVIC_DisableIRQ(TIMER0_IRQn);              /* stop playing samples      */
  LPC_TIM0->TCR = 0;
  DataRun = 0;
  LPC_DAC->CR = 0x00008000;                  /* leave the speaker silent  */
}

/*---------------- screen -------------------------------------------------*/
static void drawVolume(uint16_t pot) {
  GLCD_SetBackColor(LightGrey);
  GLCD_SetTextColor(Blue);
  GLCD_Bargraph(20, 200, 280, 20, pot * 4);  /* 0..256 -> 0..1024        */
}

void mp3_run(void) {
  uint16_t shownPot = 0xFFFF;

  /* 1. set up: splash screen, then start USB audio */
  drawTitle("     MP3 Player     ");
  GLCD_DisplayString(2, 0, __FI, (unsigned char *)"  USB speaker mode  ");
  GLCD_DisplayString(4, 0, __FI, (unsigned char *)" Play audio on PC   ");
  GLCD_DisplayString(5, 0, __FI, (unsigned char *)" Pot = volume       ");
  GLCD_DisplayString(6, 0, __FI, (unsigned char *)" INT0 = back to menu");
  GLCD_DisplayString(7, 0, __FI, (unsigned char *)" Volume:            ");
  mp3_start();

  /* 2. loop: redraw the volume bar only when it changes */
  while (!backToMenu()) {
    /* PotVal is changed by the timer interrupt, so read it through a
       volatile pointer to force a fresh read from memory every time */
    uint16_t pot = *(volatile uint16_t *)&PotVal;
    if (pot != shownPot) {
      shownPot = pot;
      drawVolume(shownPot);
    }
    delay_ms(50);
  }

  /* 3. clean up: disconnect USB and silence the speaker */
  mp3_stop();
}