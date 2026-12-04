// Compile only the existing Nayuki encoder from LVGL, without its UI runtime.
#include <assert.h>
#define LV_ASSERT_H
#define LV_ASSERT(expr) assert(expr)
#include "qrcodegen.c"
