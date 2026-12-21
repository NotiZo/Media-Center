/* gallery.c - photo gallery (carousel)
 *
 * Images come from GIMP: File > Export As > "C source code (*.c)",
 * saved as img1.c ... img4.c in the project folder.
 * Do NOT add the img files to the Keil source group - they are
 * #included below instead.
 */
#include "common.h"
#include "gallery.h"
#include <stdio.h>          /* sprintf */

#include "img1.c"
#include "img2.c"
#include "img3.c"
#include "img4.c"

/* Every image must be exported at exactly this size */
#define IMG_W   136
#define IMG_H   190
#define IMG_X   ((320 - IMG_W) / 2)            /* centered horizontally      */
#define IMG_Y   (24 + (192 - IMG_H) / 2)       /* centered between title and */
                                               /* the counter line at bottom */

static const unsigned char *const images[] = {
  img1.pixel_data,
  img2.pixel_data,
  img3.pixel_data,
  img4.pixel_data
};
#define NUM_IMAGES  (sizeof(images) / sizeof(images[0]))

static void showImage(int idx) {
  char buf[21];
  int row;

  /* GLCD_Bitmap draws the LAST row of the data first, which flips GIMP
     images upside down. Drawing one row at a time (h = 1) puts each row
     in the right place, so the image comes out the right way up.       */
  for (row = 0; row < IMG_H; row++) {
    GLCD_Bitmap(IMG_X, IMG_Y + row, IMG_W, 1,
                (unsigned char *)images[idx] + row * IMG_W * 2);
  }

  sprintf(buf, "   Image %d / %d     ", idx + 1, (int)NUM_IMAGES);
  GLCD_SetBackColor(BG_COLOR);
  GLCD_SetTextColor(Black);
  GLCD_DisplayString(9, 0, __FI, (unsigned char *)buf);
}

void gallery_run(void) {
  static int idx = 0;             /* remembers the last photo viewed */
  uint32_t k;

  /* 1. set up */
  drawTitle("   Photo Gallery    ");
  showImage(idx);
  joyReset();

  /* 2. loop until INT0 */
  while (!backToMenu()) {
    k = joyPressed();
    if (k & KBD_RIGHT) {
      idx = (idx + 1) % NUM_IMAGES;                 /* wrap last -> first */
      showImage(idx);
    }
    if (k & KBD_LEFT) {
      idx = (idx + NUM_IMAGES - 1) % NUM_IMAGES;    /* wrap first -> last */
      showImage(idx);
    }
    delay_ms(20);
  }

  /* 3. nothing to clean up for the gallery */
}