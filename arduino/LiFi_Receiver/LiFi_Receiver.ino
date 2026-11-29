/*
  LiFi_Receiver.ino  -  Li-Fi receiver for the Android "Li-Fi Messenger" app
  Phone flashlight --light--> LDR module (D0 -> pin 8) --> Arduino UNO --> 16x2 LCD

  Hardware (verified against docs/Circuit_diagram.jpg):
    16x2 LCD : RS=2, E=3, D4=4, D5=5, D6=6, D7=7, RW=GND, V0=2.2k->GND, A=5V, K=GND
    LDR mod  : VCC=5V, GND=GND, D0=8 (INPUT_PULLUP; active LOW when illuminated)

  LIGHT PROTOCOL (torch ON = 1, torch OFF = 0, idle = OFF)
    Every byte is sent as a frame:  START(1) + 8 data bits (MSB first) + STOP(0)
    Packet = 00 00 00 | 02 | LEN | payload[LEN] | CRC8 | 03
      00 00 00 : training bytes. Each is one short pulse; consecutive pulses are
                 exactly 10 bit-times apart, so the receiver measures the bit time
                 itself (speed set in the app needs NO change here).
      02  (STX): start of message         03 (ETX): end of message
      LEN      : number of payload bytes (1..100, plain 8-bit ASCII characters)
      CRC8     : polynomial 0x07 (init 0x00) over LEN + payload (error detection)
*/
#include <LiquidCrystal.h>

LiquidCrystal lcd(2, 3, 4, 5, 6, 7);
const uint8_t LDR_PIN = 8;
#ifndef LIGHT_IS_LOW
#define LIGHT_IS_LOW true        // LDR module D0 goes LOW when light hits it. Use false for modules that go HIGH.
#endif

const uint8_t MAX_MSG = 100;
const uint8_t STX = 0x02, ETX = 0x03;
const uint8_t DEBOUNCE_MS = 4;   // light flickers shorter than this are ignored

uint16_t bitMs = 150;            // learned from the training bytes of every packet

enum RxState { P_STX, P_LEN, P_DATA, P_CRC, P_ETX };
RxState ps = P_STX;
uint8_t rxBuf[MAX_MSG + 1];
uint8_t rxLen, rxIdx, rxCrc, rxCrcGot, rcur, rbit, same, nEdges, scrollPos;
bool lvl, cand, inByte, locked, resync, msgShown, errShown;
unsigned long lastTick, lowSince, nextSample, lastByteAt, scrollAt, errUntil, e1, e2;

void lcdLine(uint8_t row, const char* s);
void rxFail(const char* why);
void gotByte(uint8_t b);

uint8_t crc8(uint8_t crc, uint8_t d) {
  crc ^= d;
  for (uint8_t i = 0; i < 8; i++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
  return crc;
}

bool readLight() { return (digitalRead(LDR_PIN) == LOW) == LIGHT_IS_LOW; }

// ---------------- LCD ----------------
void lcdLine(uint8_t row, const char* s) {        // write exactly 16 chars, no flicker
  lcd.setCursor(0, row);
  uint8_t i = 0;
  while (i < 16 && s[i]) lcd.write(s[i++]);
  while (i++ < 16) lcd.write(' ');
}

void idleScreen() {                                // also helps aim the phone at the LDR
  lcdLine(0, "LiFi Receiver");
  lcdLine(1, lvl ? "Sensor: LIGHT" : "Sensor: dark");
}

void showMessage() {
  char h[17];
  snprintf(h, 17, "RX OK %u chars", (unsigned)rxLen);
  lcdLine(0, h);
  scrollPos = 0; scrollAt = millis() + 1500UL;
  char w[17];
  for (uint8_t i = 0; i < 16; i++) w[i] = i < rxLen ? (char)rxBuf[i] : ' ';
  w[16] = 0;
  lcdLine(1, w);
  msgShown = true;
}

void lcdPoll() {                                   // messages > 16 chars scroll automatically
  if (!msgShown || rxLen <= 16 || nEdges > 0 || locked || inByte || (long)(millis() - scrollAt) < 0) return;
  scrollPos++;
  if (scrollPos > rxLen) scrollPos = 0;
  char w[17];
  for (uint8_t i = 0; i < 16; i++) { uint8_t k = scrollPos + i; w[i] = k < rxLen ? (char)rxBuf[k] : ' '; }
  w[16] = 0;
  lcdLine(1, w);
  scrollAt = millis() + (scrollPos == 0 ? 1500UL : 350UL);
}

// ---------------- receiver ----------------
void unlock() { locked = false; nEdges = 0; bitMs = 150; }

void onRise(unsigned long now) {                   // light turned ON
  if (inByte) return;
  unsigned long resyncWait = 11UL * bitMs;
  if (resyncWait > 1500UL) resyncWait = 1500UL;
  if (resync && now - lowSince < resyncWait) return;       // after an error: wait for real idle
  resync = false;
  if (!locked) {                                           // auto bit-time from training pulses
    if (nEdges >= 1 && now - e2 > 4500UL) nEdges = 0;
    if (nEdges >= 2) {
      unsigned long d1 = e2 - e1, d2 = now - e2;
      unsigned long hi = d1 > d2 ? d1 : d2, lo = d1 > d2 ? d2 : d1;
      if (d1 >= 280 && d1 <= 4200 && d2 >= 280 && d2 <= 4200 && hi - lo <= hi / 12) {
        bitMs = (uint16_t)((d1 + d2 + 10UL) / 20UL);       // rounded: 10 bit-times between pulses
        locked = true; nEdges = 0; lastByteAt = now;
        Serial.print(F("Bit time: ")); Serial.print(bitMs); Serial.println(F(" ms"));
      }
    }
    if (!locked) { e1 = e2; e2 = now; if (nEdges < 2) nEdges++; return; }
  }
  inByte = true; rbit = 0; rcur = 0;
  nextSample = now + (bitMs * 6UL) / 10;           // sample each bit at 60% of its time
}

void rxFail(const char* why) {
  ps = P_STX; unlock(); resync = true; msgShown = false;
  errShown = true; errUntil = millis() + 3000UL;   // hold error on LCD for 3 seconds
  Serial.print(F("RX error: ")); Serial.println(why);
  lcdLine(0, "RX ERROR"); lcdLine(1, why);
}

void rxDone() {
  for (uint8_t i = 0; i < rxLen; i++) if (rxBuf[i] < 32 || rxBuf[i] > 126) rxBuf[i] = '?';
  rxBuf[rxLen] = '\0';
  Serial.print(F("Received message: ")); Serial.write(rxBuf, rxLen); Serial.println();
  showMessage();
}

void gotByte(uint8_t b) {
  lastByteAt = millis();
  char s[17];
  switch (ps) {
    case P_STX:
      if (b == STX) {
        ps = P_LEN; msgShown = false; errShown = false;
        lcdLine(0, "Receiving..."); lcdLine(1, "header ok");
      }
      break;                                               // training bytes (0x00) are ignored
    case P_LEN:
      if (b == 0 || b > MAX_MSG) { rxFail("LEN"); break; }
      rxLen = b; rxIdx = 0; rxCrc = crc8(0, b); ps = P_DATA;
      break;
    case P_DATA:
      rxBuf[rxIdx++] = b; rxCrc = crc8(rxCrc, b);
      snprintf(s, 17, "%u/%u chars", (unsigned)rxIdx, (unsigned)rxLen);
      lcdLine(1, s);
      if (rxIdx == rxLen) ps = P_CRC;
      break;
    case P_CRC:
      rxCrcGot = b; ps = P_ETX;
      break;
    case P_ETX:
      ps = P_STX; unlock();
      if (b != ETX) rxFail("ETX");
      else if (rxCrcGot != rxCrc) rxFail("CRC");
      else rxDone();
      break;
  }
}

void rxPoll() {
  unsigned long now = millis();
  if (errShown && (long)(now - errUntil) >= 0) {
    errShown = false;
    if (!msgShown && !locked && !inByte && ps == P_STX) idleScreen();
  }
  if (now != lastTick) {                           // 1 ms sampling tick + debounce
    lastTick = now;
    bool raw = readLight();
    if (raw == cand) { if (same < 255) same++; } else { cand = raw; same = 1; }
    if (same >= DEBOUNCE_MS && cand != lvl) {
      lvl = cand;
      if (lvl) onRise(now); else lowSince = now;
      if (!msgShown && !errShown && !locked && !inByte && ps == P_STX) idleScreen();
    }
  }
  if (inByte && (long)(now - nextSample) >= 0) {
    nextSample += bitMs;
    uint8_t k = rbit++;
    if (k == 0) { if (!lvl) inByte = false; }              // START must be light, else it was a glitch
    else if (k <= 8) rcur = (rcur << 1) | (lvl ? 1 : 0);   // data bits, MSB first
    else {                                                 // STOP must be dark
      inByte = false;
      if (lvl) { if (ps != P_STX) rxFail("FRAME"); else { resync = true; unlock(); } }
      else gotByte(rcur);
    }
  }
  if (locked && !inByte && now - lastByteAt > 30UL * bitMs) {   // sender went silent
    if (ps != P_STX) rxFail("TIMEOUT"); else unlock();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LDR_PIN, INPUT_PULLUP);
  lcd.begin(16, 2);
  lcdLine(0, "LiFi Project"); lcdLine(1, "Phone -> Arduino");
  delay(2000);
  cand = lvl = readLight(); lowSince = millis();
  if (lvl) { lcdLine(0, "Too much light!"); lcdLine(1, "Turn LDR pot/shade"); delay(2500); }
  idleScreen();
  Serial.println(F("LiFi receiver ready"));
}

void loop() {
  rxPoll();
  lcdPoll();
}
