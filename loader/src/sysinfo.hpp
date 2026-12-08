#pragma once

// 运行环境信息（信息页用）。
// si_refresh() 必须在**游戏主线程**调用：内部会调 il2cpp 取 Unity 版本。
void si_refresh();

const char* si_package();
const char* si_unity_version();
const char* si_game_version();
const char* si_android_version();
const char* si_abi();
const char* si_device();

// 屏幕密度（1.0 = mdpi），读 ro.sf.lcd_density，取不到时按 2.75 估算。
float si_density();
