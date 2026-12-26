/* 启动稳定延时与忙等延时。 */

#include "common/types.h"
#include "system/system.h"

/* 长延时（6000×1000 空循环，用于等待电源稳定） */

void delay_startup_settle(void) {
  volatile uint32_t i;
  volatile uint32_t j;

  for (i = 0; i < 6000; i++) {
    for (j = 0; j < 1000; j++) {
      /* 原固件空转延时；volatile 防止 -Os 删除。 */
    }
  }
}

/* 简单延时（loops×50 空循环） */
void delay_busy_loops(int loops) {
  int remaining_loops = loops * 50;

  while (remaining_loops != 0) {
    /* 空编译屏障：保留原固件的软件延时循环，同时避免volatile栈读写改变时序。 */
    __asm volatile("" ::: "memory");
    remaining_loops--;
  }
}
