#include "license.hpp"
// 无卡密版：占位实现。没有 secret、没有 HMAC，也不读取任何卡密。
static const char kAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
bool lic_check(const char*)        { return true; }
bool lic_activate(const char*)     { return true; }
bool lic_load_saved(const char*)   { return true; }
bool lic_ok()                      { return true; }
const char* lic_serial()           { return ""; }
const char* lic_alphabet()         { return kAlphabet; }
