// RabbitMesh: who made a Bluetooth device, from what the device itself says.
//
// Most Bluetooth devices send no name, but nearly all put a company id at the start of their
// manufacturer data. That id is assigned by the Bluetooth SIG to whoever wrote the advert's
// format, so it is a fact the device states, not a guess from its address. These are the ones
// people carry and own, copied from the SIG's list (bitbucket.org/bluetooth-SIG/public,
// assigned_numbers/company_identifiers/company_identifiers.yaml). Chip makers (Nordic,
// Espressif...) are marked: their id means "built on our chip", not the brand on the box.
// Kept apart from the radio so the host tests run it (test/btmaker_core_test.cpp).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

namespace btmaker {

struct Maker { uint16_t id; const char* name; bool chip; };

// Sorted by id (the test checks), searched by halving.
constexpr Maker MAKERS[] = {
  {0x0002, "Intel", true},          {0x0006, "Microsoft", false},      {0x0008, "Motorola", false},
  {0x0009, "Infineon", true},       {0x000A, "Qualcomm", true},        {0x000D, "TI", true},
  {0x000F, "Broadcom", true},       {0x001D, "Qualcomm", true},        {0x0025, "NXP", true},
  {0x0036, "Renesas", true},        {0x003A, "Panasonic", false},      {0x0046, "MediaTek", true},
  {0x004C, "Apple", false},         {0x0055, "Plantronics", false},    {0x0056, "Sony Ericsson", false},
  {0x0057, "Harman", false},        {0x0058, "Vizio", false},          {0x0059, "Nordic", true},
  {0x005C, "Belkin", false},        {0x005D, "Realtek", true},         {0x0067, "GN Hearing", false},
  {0x0068, "GM", false},            {0x006B, "Polar", false},          {0x0075, "Samsung", false},
  {0x0078, "Nike", false},          {0x0087, "Garmin", false},         {0x0089, "GN Hearing", false},
  {0x0094, "Airoha", true},         {0x009E, "Bose", false},           {0x009F, "Suunto", false},
  {0x00C4, "LG", false},            {0x00CC, "Beats", false},          {0x00CD, "Microchip", true},
  {0x00D0, "Dexcom", false},        {0x00D1, "Polar", false},          {0x00D2, "Renesas", true},
  {0x00D7, "Qualcomm", true},       {0x00E0, "Google", false},         {0x0103, "B&O", false},
  {0x010D, "Denso Ten", false},     {0x0111, "SteelSeries", false},    {0x011F, "Volkswagen", false},
  {0x012D, "Sony", false},          {0x0131, "Cypress", true},         {0x0150, "Pioneer", false},
  {0x0157, "Amazfit", false},       {0x0171, "Amazon", false},         {0x017C, "Mercedes", false},
  {0x018E, "Google", false},        {0x01A9, "Canon", false},          {0x01AB, "Meta", false},
  {0x01D1, "August", false},        {0x01DA, "Logitech", false},       {0x01DD, "Philips", false},
  {0x01F1, "Zebra", false},         {0x01F9, "Medtronic", false},      {0x01FC, "Wahoo", false},
  {0x020E, "Omron", false},         {0x0211, "Telink", true},          {0x022B, "Tesla", false},
  {0x0243, "Masimo", false},        {0x027D, "Huawei", false},         {0x02A6, "Bosch", false},
  {0x02B0, "Bestechnic", true},     {0x02B2, "Oura", false},           {0x02C5, "Lenovo", false},
  {0x02D5, "Omron", false},         {0x02E5, "Espressif", true},       {0x02F2, "GoPro", false},
  {0x02FF, "Silicon Labs", true},   {0x0304, "Oura", false},           {0x0381, "Sharp", false},
  {0x038F, "Xiaomi", false},        {0x0399, "Nikon", false},          {0x03BB, "Abbott", false},
  {0x03C2, "Snap", false},          {0x03C5, "Abbott", false},         {0x03E0, "Actions", true},
  {0x03FF, "Withings", false},      {0x041E, "Dell", false},           {0x0494, "Sennheiser", false},
  {0x0499, "Ruuvi", false},         {0x04AD, "Shure", false},          {0x04EC, "Motorola Sol.", false},
  {0x04F7, "Goodix", true},         {0x0553, "Nintendo", false},       {0x055D, "Valve", false},
  {0x058E, "Meta", false},          {0x05A7, "Sonos", false},          {0x05D6, "Jieli", true},
  {0x05F0, "Beken", true},          {0x0600, "iRobot", false},         {0x060F, "Philips Hue", false},
  {0x0618, "Audio-Technica", false},{0x0642, "Bluetrum", true},        {0x065A, "Marshall", false},
  {0x067C, "Tile", false},          {0x068E, "Razer", false},          {0x0723, "Ford", false},
  {0x072F, "OnePlus", false},       {0x075A, "Harman", false},         {0x0768, "Peloton", false},
  {0x079A, "Oppo", false},          {0x07A2, "Roku", false},           {0x07C9, "Skullcandy", false},
  {0x07D0, "Tuya", false},          {0x07E3, "Airoha", true},          {0x0826, "Hyundai", false},
  {0x0837, "vivo", false},          {0x0870, "Wyze", false},           {0x08C3, "Chipolo", false},
  {0x0915, "Honda", false},         {0x0941, "Rivian", false},         {0x0977, "Toyota", false},
  {0x0A10, "Subaru", false},        {0x0AEB, "Square", false},         {0x0BA6, "Nissan", false},
  {0x0BC6, "TCL", false},           {0x0BDE, "Yale", false},           {0x0CAC, "Shokz", false},
  {0x0CC2, "Anker", false},         {0x0CCB, "Nothing", false},        {0x0D10, "JVC Kenwood", false},
  {0x0E41, "Asus", false},
};
constexpr size_t COUNT = sizeof(MAKERS) / sizeof(MAKERS[0]);

inline const Maker* find(int id) {
  if (id < 0 || id > 0xFFFF) return nullptr;
  size_t lo = 0, hi = COUNT;
  while (lo < hi) {
    const size_t mid = (lo + hi) / 2;
    if (MAKERS[mid].id == id) return &MAKERS[mid];
    if (MAKERS[mid].id < id) lo = mid + 1; else hi = mid;
  }
  return nullptr;
}

// What to show for a Bluetooth device in a list: its own name if it sent one, else who made it
// as its company id says ("Apple", "Nordic chip"), else the id itself when it's one this list
// doesn't carry ("maker id 0x1234"), else "no name or maker sent". Never a guess.
// brief, for a narrow row: "Apple", "Nordic chip", "maker 1234", "no name".
inline void describe(char* out, size_t cap, const char* name, int mfgr, bool brief = false) {
  if (name && name[0]) { snprintf(out, cap, "%s", name); return; }
  const Maker* m = find(mfgr);
  if (m) snprintf(out, cap, m->chip ? (brief ? "%s chip" : "%s chip, no name") : (brief ? "%s" : "%s, no name"), m->name);
  else if (mfgr >= 0 && mfgr <= 0xFFFF) snprintf(out, cap, brief ? "maker %04x" : "maker id %04x, no name", mfgr);
  else snprintf(out, cap, brief ? "no name" : "no name or maker sent");
}

}  // namespace btmaker
