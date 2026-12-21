/* sound.h - simple sound effects through the DAC speaker (Timer 1) */
#ifndef SOUND_H
#define SOUND_H

void sound_init(void);                       /* call once in main()        */

void sound_explosion(void);                  /* recorded explosion sample  */
void sound_tone(int hz, int ms);             /* square-wave beep           */
void sound_sweep(int hzStart, int hzEnd, int ms);  /* sliding beep         */
void sound_jingle(const short *notes);       /* {hz, ms, hz, ms, ..., 0, 0}; hz 0 = rest */
void sound_stop(void);                       /* silence now                */

#endif