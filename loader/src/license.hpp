#pragma once
// 无卡密版：不做任何校验，始终视为已激活（不含任何密钥材料）。
bool lic_check(const char* text);
bool lic_activate(const char* text);
bool lic_load_saved(const char* text);
bool lic_ok();
const char* lic_serial();
const char* lic_alphabet();
