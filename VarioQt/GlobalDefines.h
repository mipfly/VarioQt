#ifndef GLOBALDEFINES_H
#define GLOBALDEFINES_H

#if defined(VARIOQT_DESKTOP) && (defined(__arm__) || defined(__ARMEL__) || defined(__aarch64__))
#error "Desktop hardware isolation must not be enabled in an ARM build"
#endif

#define LCD_HEIGHT 400
#define LCD_WIDTH  300
#define LCD_CHAMFER_SIZE 17   // 45° corner cut on physical screen (px)
#endif // GLOBALDEFINES_H
