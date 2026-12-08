#pragma once

// 系统输入法（借用 Unity 的 TouchScreenKeyboard，无需 JNI/Activity）。
//
// 注意：ti_begin()/ti_text()/ti_state() 可以在任意线程调用；
//       ti_tick() 必须在**游戏主线程**每帧调用（input.cpp 的 hook 里）。
void ti_begin(const char* initial);
void ti_tick();
void ti_end();

int         ti_state();     // 0=空闲 1=键盘已弹出 2=已结束
const char* ti_text();      // 当前文本（只取 ASCII）
bool        ti_available(); // 这个 Unity 版本里能否找到 TouchScreenKeyboard
